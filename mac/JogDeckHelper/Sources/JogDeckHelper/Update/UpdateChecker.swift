// A simple update check: a small JSON file on the JogDeck web page says which
// version is the newest and where to download it.
import AppKit
import Foundation

final class UpdateChecker: ObservableObject {
    static let feed = URL(string: "https://lonely-binary.github.io/ESP32-S3-JogDeck/helper/latest.json")!
    static var current: String { Bundle.main.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String ?? "1.0.0" }

    @Published private(set) var newer: (version: String, url: URL)?
    private var timer: Timer?

    func start() {
        check(manual: false)
        timer = Timer.scheduledTimer(withTimeInterval: 86400, repeats: true) { [weak self] _ in self?.check(manual: false) }
    }

    func check(manual: Bool) {
        var request = URLRequest(url: Self.feed, cachePolicy: .reloadIgnoringLocalCacheData, timeoutInterval: 15)
        request.setValue("JogDeckHelper/\(Self.current)", forHTTPHeaderField: "User-Agent")
        URLSession.shared.dataTask(with: request) { data, _, _ in
            var found: (String, URL)?
            if let data, let j = try? JSONSerialization.jsonObject(with: data) as? [String: Any],
               let v = j["version"] as? String, let u = (j["url"] as? String).flatMap(URL.init(string:)),
               u.scheme == "https", Self.isNewer(v, than: Self.current) {
                found = (v, u)
            }
            DispatchQueue.main.async {
                self.newer = found.map { (version: $0.0, url: $0.1) }
                if manual { self.report(failed: data == nil) }
            }
        }.resume()
    }

    private func report(failed: Bool) {
        NSApp.activate(ignoringOtherApps: true)
        let alert = NSAlert()
        if let n = newer {
            alert.messageText = "JogDeck Helper \(n.version) is available"
            alert.informativeText = "You have \(Self.current). Download the new version, then drag it into Applications."
            alert.addButton(withTitle: "Download")
            alert.addButton(withTitle: "Later")
            if alert.runModal() == .alertFirstButtonReturn { NSWorkspace.shared.open(n.url) }
        } else {
            alert.messageText = failed ? "Could not check for updates" : "JogDeck Helper is up to date"
            alert.informativeText = failed ? "Check the internet connection and try again." : "Version \(Self.current) is the newest."
            alert.runModal()
        }
    }

    static func isNewer(_ a: String, than b: String) -> Bool {
        let x = a.split(separator: ".").map { Int($0) ?? 0 }, y = b.split(separator: ".").map { Int($0) ?? 0 }
        for i in 0..<max(x.count, y.count) {
            let p = i < x.count ? x[i] : 0, q = i < y.count ? y[i] : 0
            if p != q { return p > q }
        }
        return false
    }
}
