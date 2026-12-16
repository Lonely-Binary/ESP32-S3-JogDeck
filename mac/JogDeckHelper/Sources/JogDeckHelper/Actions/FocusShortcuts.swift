// Focus / Do Not Disturb. macOS has no public way to switch Focus, so the
// Helper runs two Shortcuts the person makes once in the Shortcuts app:
// "JogDeck Focus On" (Set Focus: Do Not Disturb, Turn On) and
// "JogDeck Focus Off" (Set Focus: Do Not Disturb, Turn Off).
// macOS cannot tell the Helper whether Focus is on, so it remembers what it set.
import Foundation

final class FocusShortcuts {
    static let onName = "JogDeck Focus On"
    static let offName = "JogDeck Focus Off"
    private static let tool = "/usr/bin/shortcuts"

    private(set) var installed = false
    private var checkedAt = Date.distantPast
    private var checking = false

    /// -1: the shortcuts are missing; else 1 / 0 as last set.
    var state: Int {
        refreshIfOld()
        return installed ? (UserDefaults.standard.bool(forKey: "focusOn") ? 1 : 0) : -1
    }

    func refreshIfOld() {
        guard !checking, Date().timeIntervalSince(checkedAt) > 60 else { return }
        checking = true
        DispatchQueue.global(qos: .utility).async {
            let list = Self.runTool(["list"]).output
            let names = Set(list.split(separator: "\n").map { $0.trimmingCharacters(in: .whitespaces) })
            let ok = names.contains(Self.onName) && names.contains(Self.offName)
            DispatchQueue.main.async {
                self.installed = ok
                self.checkedAt = Date()
                self.checking = false
            }
        }
    }

    func set(_ on: Bool, done: @escaping (ActionResult) -> Void) {
        DispatchQueue.global(qos: .userInitiated).async {
            let r = Self.runTool(["run", on ? Self.onName : Self.offName])
            DispatchQueue.main.async {
                if r.status == 0 {
                    UserDefaults.standard.set(on, forKey: "focusOn")
                    self.installed = true
                    done(.done)
                } else {
                    self.checkedAt = .distantPast
                    self.refreshIfOld()
                    done(.failed("SET UP FOCUS"))
                }
            }
        }
    }

    /// Runs /usr/bin/shortcuts with fixed arguments, at most 20 seconds.
    private static func runTool(_ args: [String]) -> (status: Int32, output: String) {
        let p = Process()
        p.executableURL = URL(fileURLWithPath: tool)
        p.arguments = args
        let pipe = Pipe()
        p.standardOutput = pipe
        p.standardError = FileHandle.nullDevice
        do { try p.run() } catch { return (-1, "") }
        let deadline = DispatchTime.now() + 20
        let group = DispatchGroup()
        group.enter()
        var data = Data()
        DispatchQueue.global().async {
            data = pipe.fileHandleForReading.readDataToEndOfFile()
            group.leave()
        }
        if group.wait(timeout: deadline) == .timedOut { p.terminate(); return (-1, "") }
        p.waitUntilExit()
        return (p.terminationStatus, String(decoding: data, as: UTF8.self))
    }
}
