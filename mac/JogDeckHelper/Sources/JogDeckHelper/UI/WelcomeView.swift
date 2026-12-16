// The first-run window: what the Helper does, and the permissions some
// actions need. Each one is asked for only when the person clicks it.
import Combine
import SwiftUI

struct WelcomeView: View {
    @ObservedObject var deck: DeckManager
    var close: () -> Void
    @State private var accessibility = Permissions.accessibility
    @State private var systemEvents = Permissions.automation(Permissions.systemEvents)
    @State private var finder = Permissions.automation(Permissions.finder)
    @State private var focusReady = false
    private let timer = Timer.publish(every: 2, on: .main, in: .common).autoconnect()

    var body: some View {
        VStack(spacing: 0) {
            DeckChip(width: 120, height: 32)
            Text("Welcome to JogDeck Helper").font(.system(size: 20, weight: .bold)).padding(.top, 16)
            Text("It sends this Mac's CPU, memory, disk, network and battery to your JogDeck, and runs the actions you allow from its lever.")
                .font(.system(size: 13)).foregroundColor(Style.secondary).multilineTextAlignment(.center)
                .fixedSize(horizontal: false, vertical: true).padding(.top, 4)
            VStack(spacing: 0) {
                row("Local Network", "To find and talk to JogDeck on your Wi-Fi. macOS asks once.",
                    state: nil, button: "Open Settings…") { Permissions.openSettings("Privacy_LocalNetwork") }
                Divider()
                row("Microphone control", "To mute and unmute the input device. Audio is never recorded. No permission needed.",
                    state: .granted, button: nil) {}
                Divider()
                row("Accessibility", "For lock screen and screenshots. Display off needs nothing.",
                    state: accessibility, button: "Open Settings…") { Permissions.askAccessibility() }
                Divider()
                row("Automation (System Events)", "Only to switch dark mode when you choose it on JogDeck.",
                    state: systemEvents, button: "Allow…") {
                        Permissions.askAutomation(Permissions.systemEvents) { systemEvents = $0 }
                    }
                Divider()
                row("Automation (Finder)", "Only to empty the Trash after you confirm twice on JogDeck.",
                    state: finder, button: "Allow…") {
                        Permissions.askAutomation(Permissions.finder) { finder = $0 }
                    }
                Divider()
                row("Focus", "macOS has no Focus switch for apps. In Shortcuts make \"\(FocusShortcuts.onName)\" and \"\(FocusShortcuts.offName)\" with the Set Focus action (Do Not Disturb, Turn On / Turn Off).",
                    state: focusReady ? .granted : nil, button: "Open Shortcuts…") {
                        NSWorkspace.shared.open(URL(fileURLWithPath: "/System/Applications/Shortcuts.app"))
                    }
            }
            .padding(.horizontal, 12)
            .background(RoundedRectangle(cornerRadius: 8).fill(Color.white.opacity(0.9)))
            .overlay(RoundedRectangle(cornerRadius: 8).stroke(Color.black.opacity(0.12), lineWidth: 0.5))
            .padding(.top, 16)
            HStack(spacing: 10) {
                Spacer()
                Button("Later") { close() }.controlSize(.large)
                Button("Continue") {
                    close()
                    if !deck.isPaired { deck.onPairingNeeded?() }
                }
                .keyboardShortcut(.defaultAction).controlSize(.large)
            }
            .padding(.top, 20)
        }
        .padding(EdgeInsets(top: 26, leading: 30, bottom: 24, trailing: 30))
        .frame(width: 480)
        .onReceive(timer) { _ in refresh() }
        .onAppear { refresh() }
    }

    private func refresh() {
        accessibility = Permissions.accessibility
        if systemEvents != .granted { systemEvents = Permissions.automation(Permissions.systemEvents) }
        if finder != .granted { finder = Permissions.automation(Permissions.finder) }
        deck.actions.focus.refreshIfOld()
        focusReady = deck.actions.focus.installed
    }

    @ViewBuilder
    private func row(_ title: String, _ detail: String, state: PermissionState?, button: String?,
                     action: @escaping () -> Void) -> some View {
        HStack(alignment: .center, spacing: 12) {
            VStack(alignment: .leading, spacing: 2) {
                Text(title).font(.system(size: 13, weight: .semibold))
                Text(detail).font(.system(size: 12)).foregroundColor(Style.secondary)
                    .fixedSize(horizontal: false, vertical: true)
            }
            Spacer(minLength: 8)
            if state == .granted {
                Label("Ready", systemImage: "checkmark.circle.fill").font(.system(size: 12)).foregroundColor(Style.okGreen)
            } else if let button {
                Button(button, action: action).buttonStyle(.link).font(.system(size: 12))
            }
        }
        .padding(.vertical, 9)
        .multilineTextAlignment(.leading)
    }
}
