// Ties everything together: finds the paired JogDeck, keeps the connection,
// sends the stats once a second, passes alerts and runs the actions JogDeck asks for.
import AppKit
import Foundation

final class DeckManager: ObservableObject {
    enum Status: Equatable {
        case notPaired              // no JogDeck paired yet
        case searching              // paired, not found on the network
        case connecting
        case connected
        case problem(String)
    }

    struct PairingSession: Equatable {
        var deckName: String
        var address: String
        var code: String?            // nil while waiting for JogDeck
        var confirmedHere = false
        var message: String?         // a problem to show
        var done = false
    }

    @Published private(set) var status: Status = .notPaired {
        didSet { if status != oldValue { debugLog("status \(status)") } }
    }
    @Published private(set) var decks: [FoundDeck] = []
    @Published private(set) var deviceName: String = PairingStore.pairedDeviceName ?? "JogDeck"
    @Published private(set) var address = ""
    @Published var pairing: PairingSession?

    let allow = AllowList()
    let actions = ActionRunner()
    private let browser = DeckBrowser()
    private let stats = StatsCollector()
    private let alerts = AlertWatcher()
    private var link: DeckLink?
    private var tick: Timer?
    private var retryAt = Date.distantPast
    var onPairingNeeded: (() -> Void)?

    var isPaired: Bool { PairingStore.pairedDeviceId != nil }

    func start() {
        status = isPaired ? .searching : .notPaired
        browser.onChange = { [weak self] list in self?.decksChanged(list) }
        #if DEBUG
        // Development only: JOGDECK_TEST_HOST=127.0.0.1 JOGDECK_TEST_ID=<id> connects to a mock
        // JogDeck (tools/mock_jogdeck.py) without Bonjour.
        let env = ProcessInfo.processInfo.environment
        if let host = env["JOGDECK_TEST_HOST"], let id = env["JOGDECK_TEST_ID"] {
            let deck = FoundDeck(id: id, name: "TEST JOGDECK", version: "", paired: isPaired, pairing: true,
                                 endpoint: .hostPort(host: .init(host), port: 8091))
            DispatchQueue.main.async { self.decksChanged([deck]) }
        } else {
            browser.start()
        }
        #else
        browser.start()
        #endif
        actions.focus.refreshIfOld()
        tick = Timer.scheduledTimer(withTimeInterval: 1, repeats: true) { [weak self] _ in self?.everySecond() }
        _ = stats.collect()          // first sample: the rates need two
    }

    func stop() {
        link?.cancel()
        _ = actions.keepAwake.set(false)
    }

    // MARK: finding and connecting

    private func decksChanged(_ list: [FoundDeck]) {
        decks = list
        if let id = PairingStore.pairedDeviceId, let d = list.first(where: { $0.id == id }) {
            if d.name != deviceName { deviceName = d.name }
            connectIfNeeded()
        } else if isPaired, link == nil {
            status = .searching
        }
        // First run, one JogDeck waiting for a Mac: offer to pair.
        if !isPaired, pairing == nil, list.filter({ $0.pairing }).count == 1,
           !UserDefaults.standard.bool(forKey: "offeredPairing") {
            UserDefaults.standard.set(true, forKey: "offeredPairing")
            onPairingNeeded?()
        }
        #if DEBUG
        if !isPaired, pairing == nil, ProcessInfo.processInfo.environment["JOGDECK_TEST_CONFIRM"] == "1",
           let d = list.first(where: { $0.pairing }) { pair(with: d) }
        #endif
    }

    private func connectIfNeeded() {
        guard link == nil, pairing == nil, Date() >= retryAt,
              let id = PairingStore.pairedDeviceId, let deck = decks.first(where: { $0.id == id }) else { return }
        status = .connecting
        let l = DeckLink(deck: deck, mode: .auth)
        l.onEvent = { [weak self, weak l] e in
            guard let self, let l, self.link === l else { return }
            self.authEvent(e)
        }
        link = l
        l.start()
    }

    private func authEvent(_ e: DeckLink.Event) {
        switch e {
        case let .connected(name, addr):
            status = .connected
            // The name as typed on JogDeck's settings page (TXT record) reads better than the upper-case one.
            if let d = decks.first(where: { $0.id == PairingStore.pairedDeviceId }), !d.name.isEmpty { deviceName = d.name }
            else if !name.isEmpty { deviceName = name }
            address = addr
            sendStats()
        case let .message(m):
            handle(m)
        case let .closed(reason):
            link = nil
            address = ""
            retryAt = Date().addingTimeInterval(3)
            switch reason {
            case "unpaired", "auth":
                status = .problem("This JogDeck is paired with another Mac or was reset. Pair it again.")
            case nil:
                status = .searching
            default:
                status = .problem(reason!)
            }
        default:
            break
        }
    }

    private func everySecond() {
        if link == nil, pairing == nil {
            if case .problem = status {} else { connectIfNeeded() }
            if case .problem = status, Date() >= retryAt.addingTimeInterval(27) { status = .searching; connectIfNeeded() }
        }
        if status == .connected { sendStats() }
    }

    private func sendStats() {
        guard let link, status == .connected else { return }
        let s = stats.collect()
        link.send(StatsCollector.statsLine(s, actions: actions, allowed: allow.bits))
        for a in alerts.check(s) {
            var j = JSONLine()
            j.add("t", "alert"); j.add("k", a.kind); j.add("big", deckText(a.big, max: 24)); j.add("sub", deckText(a.sub, max: 40))
            link.send(j.text)
        }
    }

    /// A signed message from JogDeck.
    private func handle(_ m: [String: Any]) {
        debugLog("from JogDeck: \(m)")
        guard m["t"] as? String == "do", let name = m["a"] as? String else { return }
        let n = m["n"] as? Int ?? 0
        let on = (m["on"] as? Int ?? 0) == 1
        guard let action = DeckAction(rawValue: name) else {
            return reply(n: n, action: name, ActionResult.failed("UNKNOWN"))
        }
        actions.run(action, on: on, allow: allow) { [weak self] r in
            self?.reply(n: n, action: action.rawValue, r)
            if action == .trash || action == .eject { self?.stats.refreshTrashSoon() }
            self?.sendStats()
        }
    }

    private func reply(n: Int, action: String, _ r: ActionResult) {
        debugLog("action \(action) ok \(r.ok) \(r.message)")
        var j = JSONLine()
        j.add("t", "done"); j.add("n", n); j.add("a", deckText(action, max: 8).lowercased())
        j.add("ok", r.ok); j.add("msg", r.message)
        link?.send(j.text)
    }

    // MARK: pairing

    private var pairLink: DeckLink?

    func pair(with deck: FoundDeck) {
        pairLink?.cancel()
        link?.cancel()
        link = nil
        pairing = PairingSession(deckName: deck.name, address: "")
        let l = DeckLink(deck: deck, mode: .pair)
        l.onEvent = { [weak self, weak l] e in
            guard let self, let l, self.pairLink === l else { return }
            self.pairEvent(e, link: l)
        }
        pairLink = l
        l.start()
    }

    private func pairEvent(_ e: DeckLink.Event, link l: DeckLink) {
        switch e {
        case let .pairCode(code):
            pairing?.code = code
            pairing?.address = l.address
            debugLog("pair code \(code)")
            #if DEBUG
            if ProcessInfo.processInfo.environment["JOGDECK_TEST_CONFIRM"] == "1" { confirmPairing() }
            #endif
        case let .paired(id, name):
            deviceName = decks.first(where: { $0.id == id })?.name ?? name
            PairingStore.pairedDeviceName = deviceName
            pairing?.done = true
            status = .searching
        case let .closed(reason):
            pairLink = nil
            if pairing?.done == true {
                pairing = nil
                retryAt = .distantPast
                connectIfNeeded()
            } else if let reason {
                pairing?.message = reason == "locked"
                    ? "This JogDeck is paired with another Mac. On JogDeck hold the wheel, then choose PAIR WITH MAC."
                    : reason
                pairing?.code = nil
            } else if pairing != nil {
                pairing?.message = "JogDeck closed the connection."
                pairing?.code = nil
            }
        default:
            break
        }
    }

    func confirmPairing() {
        pairing?.confirmedHere = true
        pairLink?.confirmPairing()
    }

    func cancelPairing() {
        pairLink?.cancel()
        pairLink = nil
        pairing = nil
        status = isPaired ? .searching : .notPaired
        retryAt = .distantPast
    }

    func forget() {
        link?.cancel()
        link = nil
        PairingStore.forget()
        status = .notPaired
    }
}

/// Prints in development builds only.
func debugLog(_ text: @autoclosure () -> String) {
    #if DEBUG
    print(text())
    fflush(stdout)
    #endif
}
