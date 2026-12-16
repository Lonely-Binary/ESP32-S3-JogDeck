// The macOS permissions some actions need, checked and asked for from the
// welcome window: Accessibility (lock, screenshot) and Automation
// (System Events for dark mode, Finder for the Trash).
import AppKit
import ApplicationServices
import Foundation

enum PermissionState { case granted, denied, unknown }

enum Permissions {
    static var accessibility: PermissionState { AXIsProcessTrusted() ? .granted : .unknown }

    static func askAccessibility() {
        let options = [kAXTrustedCheckOptionPrompt.takeUnretainedValue() as String: true] as CFDictionary
        if !AXIsProcessTrustedWithOptions(options) {
            openSettings("Privacy_Accessibility")
        }
    }

    static let systemEvents = "com.apple.systemevents"
    static let finder = "com.apple.finder"

    /// Asks macOS without showing anything.
    static func automation(_ bundleId: String) -> PermissionState {
        switch determine(bundleId, ask: false) {
        case noErr: return .granted
        case OSStatus(errAEEventNotPermitted): return .denied
        default: return .unknown
        }
    }

    /// Shows the system question (or the settings when it was refused before).
    static func askAutomation(_ bundleId: String, done: @escaping (PermissionState) -> Void) {
        if bundleId == systemEvents {
            let url = URL(fileURLWithPath: "/System/Library/CoreServices/System Events.app")
            NSWorkspace.shared.openApplication(at: url, configuration: NSWorkspace.OpenConfiguration()) { _, _ in }
        }
        DispatchQueue.global(qos: .userInitiated).asyncAfter(deadline: .now() + 0.5) {
            let r = determine(bundleId, ask: true)
            DispatchQueue.main.async {
                if r == OSStatus(errAEEventNotPermitted) { openSettings("Privacy_Automation") }
                done(r == noErr ? .granted : r == OSStatus(errAEEventNotPermitted) ? .denied : .unknown)
            }
        }
    }

    private static func determine(_ bundleId: String, ask: Bool) -> OSStatus {
        let target = NSAppleEventDescriptor(bundleIdentifier: bundleId)
        guard let desc = target.aeDesc else { return OSStatus(procNotFound) }
        return AEDeterminePermissionToAutomateTarget(desc, typeWildCard, typeWildCard, ask)
    }

    static func openSettings(_ anchor: String) {
        if let url = URL(string: "x-apple.systempreferences:com.apple.preference.security?\(anchor)") {
            NSWorkspace.shared.open(url)
        }
    }
}
