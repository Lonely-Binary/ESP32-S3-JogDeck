// Lock screen, screenshot, display sleep, eject and empty Trash.
import AppKit
import ApplicationServices
import Foundation

enum Keystrokes {
    /// Sends a key with modifiers, as if typed (needs Accessibility).
    private static func send(key: CGKeyCode, flags: CGEventFlags) -> ActionResult {
        guard AXIsProcessTrusted() else { return .needsAccess }
        let source = CGEventSource(stateID: .hidSystemState)
        guard let down = CGEvent(keyboardEventSource: source, virtualKey: key, keyDown: true),
              let up = CGEvent(keyboardEventSource: source, virtualKey: key, keyDown: false) else { return .failed("FAILED") }
        down.flags = flags
        up.flags = flags
        down.post(tap: .cghidEventTap)
        up.post(tap: .cghidEventTap)
        return .done
    }

    /// Control-Command-Q, the system's Lock Screen shortcut.
    static func lockScreen() -> ActionResult { send(key: 12, flags: [.maskControl, .maskCommand]) }

    /// Shift-Command-3: macOS takes the screenshot and saves it where the person chose.
    static func screenshot() -> ActionResult { send(key: 20, flags: [.maskShift, .maskCommand]) }
}

enum DisplaySleep {
    static func now() -> ActionResult {
        let p = Process()
        p.executableURL = URL(fileURLWithPath: "/usr/bin/pmset")
        p.arguments = ["displaysleepnow"]
        do { try p.run() } catch { return .failed("FAILED") }
        p.waitUntilExit()
        return p.terminationStatus == 0 ? .done : .failed("FAILED")
    }
}

enum Drives {
    static func ejectAll() -> ActionResult {
        let volumes = DiskMeter.externalVolumes()
        guard !volumes.isEmpty else { return .failed("NO DRIVES") }
        var failed = 0
        for v in volumes {
            do { try NSWorkspace.shared.unmountAndEjectDevice(at: v.url) } catch { failed += 1 }
        }
        return failed == 0 ? .done : .failed(failed == volumes.count ? "DRIVE IN USE" : "SOME IN USE")
    }
}

enum Trash {
    static func empty() -> ActionResult {
        if let size = TrashMeter.sizeGB(), size == 0 { return .failed("TRASH EMPTY") }
        return AppleScripts.run("tell application \"Finder\" to empty trash")
    }
}

/// Dark mode through System Events (needs Automation permission once).
final class Appearance {
    var isDark: Bool {
        CFPreferencesAppSynchronize(kCFPreferencesAnyApplication)
        let style = CFPreferencesCopyAppValue("AppleInterfaceStyle" as CFString, kCFPreferencesAnyApplication) as? String
        return style == "Dark"
    }

    func setDark(_ dark: Bool) -> ActionResult {
        AppleScripts.run("tell application \"System Events\" to tell appearance preferences to set dark mode to \(dark)")
    }
}

enum AppleScripts {
    /// Runs one of the Helper's own fixed scripts (never text from JogDeck).
    static func run(_ source: String) -> ActionResult {
        var error: NSDictionary?
        NSAppleScript(source: source)?.executeAndReturnError(&error)
        guard let error else { return .done }
        let code = error[NSAppleScript.errorNumber] as? Int ?? 0
        return code == -1743 || code == -1744 ? .needsAccess : .failed("FAILED")
    }
}
