// One connection to one JogDeck (PROTOCOL.md): hello, then either auth (a
// paired Mac) or pairing (numeric comparison), then signed lines both ways.
import CryptoKit
import Foundation
import Network

final class DeckLink {
    enum Mode { case auth, pair }

    enum Event {
        case connected(name: String, address: String)
        case pairCode(String)               // show this code, ask the person
        case paired(deviceId: String, name: String)
        case message([String: Any])         // a signed message from JogDeck
        case closed(reason: String?)        // nil: ordinary disconnect
    }

    let deck: FoundDeck
    let mode: Mode
    var onEvent: ((Event) -> Void)?

    private let connection: NWConnection
    private var buffer = Data()
    private var deviceNonce = ""
    private var deviceName = ""
    private var sessionKey: Data?
    private var txSeq = 0, rxSeq = 0
    private var authenticated = false
    private var finished = false
    private var timeout: DispatchWorkItem?

    // pairing
    private var pairPrivate: Curve25519.KeyAgreement.PrivateKey?
    private var pairPubHex = ""
    private var pairKey: Data?
    private var confirmedHere = false
    private var confirmedThere = false

    init(deck: FoundDeck, mode: Mode) {
        self.deck = deck
        self.mode = mode
        let tcp = NWProtocolTCP.Options()
        tcp.connectionTimeout = 8
        tcp.enableKeepalive = true
        connection = NWConnection(to: deck.endpoint, using: NWParameters(tls: nil, tcp: tcp))
    }

    var address: String {
        if case let .hostPort(host, _)? = connection.currentPath?.remoteEndpoint {
            var text = "\(host)"
            if let percent = text.firstIndex(of: "%") { text = String(text[..<percent]) }
            return text
        }
        return ""
    }

    func start() {
        connection.stateUpdateHandler = { [weak self] state in
            guard let self else { return }
            debugLog("link state \(state)")
            switch state {
            case .ready: self.receive()
            case .failed: self.close(reason: nil)          // try again in a moment
            case .waiting: self.close(reason: nil)         // refused or no route: same
            case .cancelled: self.close(reason: nil)
            default: break
            }
        }
        connection.start(queue: .main)
        // Not authenticated (or pairing) in time: give up.
        let t = DispatchWorkItem { [weak self] in
            guard let self, !self.authenticated, self.pairKey == nil else { return }
            self.close(reason: nil)
        }
        timeout = t
        DispatchQueue.main.asyncAfter(deadline: .now() + 12, execute: t)
    }

    func cancel() {
        if pairPrivate != nil && !finished { sendPlain("{\"t\":\"paircancel\"}") }
        close(reason: nil)
    }

    // MARK: sending

    private func sendPlain(_ json: String) {
        connection.send(content: Data((json + "\n").utf8), completion: .contentProcessed { _ in })
    }

    /// Sends a signed line; only after authentication.
    func send(_ json: String) {
        guard authenticated, let key = sessionKey else { return }
        txSeq += 1
        let tag = DeckCrypto.hex(DeckCrypto.hmac(key, "H|\(txSeq)|\(json)").prefix(16))
        connection.send(content: Data("\(txSeq) \(tag) \(json)\n".utf8), completion: .contentProcessed { _ in })
    }

    // MARK: receiving

    private func receive() {
        connection.receive(minimumIncompleteLength: 1, maximumLength: 8192) { [weak self] data, _, complete, error in
            guard let self, !self.finished else { return }
            if let data { self.buffer.append(data) }
            while let nl = self.buffer.firstIndex(of: 10) {
                let line = self.buffer[self.buffer.startIndex..<nl]
                self.buffer.removeSubrange(self.buffer.startIndex...nl)
                guard !self.finished else { return }
                self.handle(String(decoding: line, as: UTF8.self).trimmingCharacters(in: .whitespacesAndNewlines))
            }
            if self.buffer.count > 4096 { return self.close(reason: "Line too long") }
            if complete || error != nil { return self.close(reason: nil) }
            self.receive()
        }
    }

    private func parse(_ json: Substring) -> [String: Any]? {
        (try? JSONSerialization.jsonObject(with: Data(json.utf8))) as? [String: Any]
    }

    private func handle(_ line: String) {
        if line.isEmpty { return }
        if line.first == "{" {
            guard let msg = parse(Substring(line)) else { return }
            handlePlain(msg)
            return
        }
        // A signed line: <seq> <tag> <json>
        guard authenticated, let key = sessionKey else { return close(reason: "Unexpected line") }
        let parts = line.split(separator: " ", maxSplits: 2, omittingEmptySubsequences: false)
        guard parts.count == 3, let seq = Int(parts[0]), seq == rxSeq + 1 else { return close(reason: "Bad sequence") }
        let json = String(parts[2])
        let expected = DeckCrypto.hex(DeckCrypto.hmac(key, "D|\(seq)|\(json)").prefix(16))
        guard DeckCrypto.same(expected, String(parts[1])) else { return close(reason: "Bad signature") }
        rxSeq = seq
        guard let msg = parse(Substring(json)) else { return }
        if msg["t"] as? String == "welcome" {
            deviceName = msg["name"] as? String ?? deviceName
            timeout?.cancel()
            onEvent?(.connected(name: deviceName, address: address))
        } else {
            onEvent?(.message(msg))
        }
    }

    private func handlePlain(_ msg: [String: Any]) {
        debugLog("plain from JogDeck: \(msg["t"] ?? "?")")
        switch msg["t"] as? String {
        case "hello":
            deviceNonce = msg["nonce"] as? String ?? ""
            deviceName = msg["name"] as? String ?? deck.name
            if let id = msg["id"] as? String, id != deck.id { return close(reason: "A different JogDeck answered") }
            guard deviceNonce.count == 32 else { return close(reason: "Bad hello") }
            if mode == .auth { sendAuth() } else { sendPair(accepting: (msg["pairing"] as? Int ?? 0) == 1) }
        case "pairkey":
            guard let priv = pairPrivate, let devPub = msg["pub"] as? String,
                  let p = DeckCrypto.pairing(privateKey: priv, devicePubHex: devPub, helperPubHex: pairPubHex)
            else { return close(reason: "Pairing failed") }
            pairKey = p.key
            timeout?.cancel()
            onEvent?(.pairCode(p.code))
            // Pairing gives up after 120 s.
            DispatchQueue.main.asyncAfter(deadline: .now() + 120) { [weak self] in
                guard let self, !self.finished else { return }
                self.cancel()
            }
        case "pairok":
            guard let key = pairKey, let mac = msg["mac"] as? String else { return }
            let expected = DeckCrypto.hex(DeckCrypto.hmac(key, "confirm-D|\(deviceNonce)"))
            guard DeckCrypto.same(expected, mac) else { return close(reason: "Pairing check failed") }
            confirmedThere = true
            finishPairingIfReady()
        case "paired":
            close(reason: nil)
        case "paircancel":
            close(reason: "Pairing was cancelled on JogDeck")
        case "error":
            switch msg["e"] as? String {
            case "auth": close(reason: "auth")
            case "unpaired": close(reason: "unpaired")
            case "locked": close(reason: "locked")
            default: close(reason: "JogDeck refused")
            }
        default:
            break
        }
    }

    private func sendAuth() {
        guard let key = PairingStore.key(for: deck.id) else { return close(reason: "unpaired") }
        let hid = PairingStore.helperId
        let hnonce = DeckCrypto.randomHex(bytes: 16)
        let mac = DeckCrypto.hex(DeckCrypto.hmac(key, "auth|\(deviceNonce)|\(hnonce)|\(hid)"))
        sessionKey = DeckCrypto.hmac(key, "session|\(deviceNonce)|\(hnonce)")
        authenticated = true      // JogDeck's answer is the first signed line (welcome)
        var j = JSONLine()
        j.add("t", "auth"); j.add("hid", hid); j.add("nonce", hnonce); j.add("mac", mac)
        sendPlain(j.text)
    }

    private func sendPair(accepting: Bool) {
        guard accepting else { return close(reason: "locked") }
        let priv = Curve25519.KeyAgreement.PrivateKey()
        pairPrivate = priv
        pairPubHex = DeckCrypto.hex(priv.publicKey.rawRepresentation)
        var j = JSONLine()
        j.add("t", "pair"); j.add("hid", PairingStore.helperId)
        j.add("hname", StatsCollector.macName); j.add("pub", pairPubHex)
        sendPlain(j.text)
    }

    /// The person pressed Confirm on the Mac.
    func confirmPairing() {
        guard let key = pairKey, !confirmedHere else { return }
        confirmedHere = true
        var j = JSONLine()
        j.add("t", "pairok")
        j.add("mac", DeckCrypto.hex(DeckCrypto.hmac(key, "confirm-H|\(deviceNonce)")))
        sendPlain(j.text)
        finishPairingIfReady()
    }

    private func finishPairingIfReady() {
        guard confirmedHere, confirmedThere, let key = pairKey, !finished else { return }
        PairingStore.save(key: key, deviceId: deck.id, name: deviceName)
        onEvent?(.paired(deviceId: deck.id, name: deviceName))
        // JogDeck sends "paired" and closes; close ourselves if it does not.
        DispatchQueue.main.asyncAfter(deadline: .now() + 2) { [weak self] in self?.close(reason: nil) }
    }

    private func close(reason: String?) {
        guard !finished else { return }
        debugLog("link closed: \(reason ?? "-")")
        finished = true
        timeout?.cancel()
        connection.stateUpdateHandler = nil
        connection.cancel()
        onEvent?(.closed(reason: reason))
    }
}
