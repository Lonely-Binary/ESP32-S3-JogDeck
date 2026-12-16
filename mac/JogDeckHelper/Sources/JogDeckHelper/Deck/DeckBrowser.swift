// Finds JogDecks running MacDeck on the local network (Bonjour _macdeck._tcp).
import Foundation
import Network

struct FoundDeck: Identifiable, Equatable {
    let id: String          // the board's id from the TXT record
    let name: String
    let version: String
    let paired: Bool
    let pairing: Bool       // accepts a new Mac now
    let endpoint: NWEndpoint

    static func == (a: FoundDeck, b: FoundDeck) -> Bool {
        a.id == b.id && a.name == b.name && a.paired == b.paired && a.pairing == b.pairing && a.endpoint == b.endpoint
    }
}

final class DeckBrowser {
    var onChange: (([FoundDeck]) -> Void)?
    private var browser: NWBrowser?
    private(set) var decks: [FoundDeck] = []

    func start() {
        guard browser == nil else { return }
        let params = NWParameters()
        params.includePeerToPeer = false
        let b = NWBrowser(for: .bonjourWithTXTRecord(type: "_macdeck._tcp", domain: "local."), using: params)
        b.browseResultsChangedHandler = { [weak self] results, _ in
            self?.update(results)
        }
        b.stateUpdateHandler = { [weak self] state in
            if case .failed = state {
                // Restart after a moment, e.g. when the network changed.
                self?.browser?.cancel()
                self?.browser = nil
                DispatchQueue.main.asyncAfter(deadline: .now() + 3) { self?.start() }
            }
        }
        b.start(queue: .main)
        browser = b
    }

    func stop() {
        browser?.cancel()
        browser = nil
    }

    private func update(_ results: Set<NWBrowser.Result>) {
        var list: [FoundDeck] = []
        for r in results {
            guard case let .bonjour(txt) = r.metadata else { continue }
            let id = txt["id"] ?? ""
            guard !id.isEmpty else { continue }
            var name = txt["name"] ?? "JogDeck"
            if case let .service(serviceName, _, _, _) = r.endpoint, name.isEmpty { name = serviceName }
            let deck = FoundDeck(id: id, name: name, version: txt["ver"] ?? "",
                                 paired: txt["paired"] == "1", pairing: txt["pairing"] == "1",
                                 endpoint: r.endpoint)
            if !list.contains(where: { $0.id == deck.id }) { list.append(deck) }
        }
        list.sort { $0.name < $1.name }
        decks = list
        onChange?(list)
    }
}
