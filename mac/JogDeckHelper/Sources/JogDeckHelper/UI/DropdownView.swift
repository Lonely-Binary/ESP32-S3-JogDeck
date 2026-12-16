// The panel under the menu-bar icon: the JogDeck and its connection, open at
// login, which actions JogDeck may run, pairing, updates and Quit.
import SwiftUI

struct DropdownView: View {
    @ObservedObject var deck: DeckManager
    @ObservedObject var allow: AllowList
    @ObservedObject var updates: UpdateChecker
    var windows: WindowManager
    @State private var openAtLogin = LoginItem.isOn

    var body: some View {
        VStack(alignment: .leading, spacing: 0) {
            HStack(spacing: 12) {
                DeckChip()
                VStack(alignment: .leading, spacing: 2) {
                    Text(deck.isPaired ? deck.deviceName : "No JogDeck yet").font(.system(size: 14, weight: .semibold))
                    HStack(spacing: 5) {
                        Circle().fill(dotColor).frame(width: 7, height: 7)
                        Text(statusText).font(.system(size: 12)).foregroundColor(Style.secondary).lineLimit(2)
                    }
                }
                Spacer(minLength: 0)
            }
            .padding(EdgeInsets(top: 6, leading: 6, bottom: 12, trailing: 6))
            Divider()

            ToggleRow(title: "Open at login", isOn: Binding(
                get: { openAtLogin },
                set: { on in LoginItem.set(on); openAtLogin = LoginItem.isOn }))
                .padding(.top, 6)

            Text("ACTIONS JOGDECK MAY RUN")
                .font(.system(size: 11, weight: .semibold)).foregroundColor(Style.secondary)
                .padding(EdgeInsets(top: 10, leading: 6, bottom: 4, trailing: 6))
            ForEach(DeckAction.allCases) { a in
                ToggleRow(title: a.title, isOn: Binding(get: { allow.isAllowed(a) }, set: { allow.set(a, $0) }))
            }
            Divider().padding(.vertical, 6)

            MenuRow(title: deck.isPaired ? "Pair a new JogDeck…" : "Pair a JogDeck…") { windows.showPairing() }
            MenuRow(title: "Permissions and Focus setup…") { windows.showWelcome() }
            if let n = updates.newer {
                MenuRow(title: "Download version \(n.version)…") { NSWorkspace.shared.open(n.url) }
            } else {
                MenuRow(title: "Check for Updates…") { updates.check(manual: true) }
            }
            Text("JogDeck Helper \(UpdateChecker.current)")
                .font(.system(size: 11)).foregroundColor(Style.secondary)
                .padding(EdgeInsets(top: 5, leading: 6, bottom: 5, trailing: 6))
            Divider().padding(.vertical, 6)
            MenuRow(title: "Quit JogDeck Helper") { NSApp.terminate(nil) }
        }
        .padding(12)
        .frame(width: 320)
        .onAppear { openAtLogin = LoginItem.isOn }
    }

    private var dotColor: Color {
        switch deck.status {
        case .connected: return Style.okGreen
        case .problem: return .orange
        default: return Color(white: 0.7)
        }
    }

    private var statusText: String {
        switch deck.status {
        case .notPaired: return deck.decks.isEmpty ? "Not paired · looking on Wi-Fi" : "Not paired · \(deck.decks.count) found"
        case .searching: return "Looking for it on Wi-Fi…"
        case .connecting: return "Connecting…"
        case .connected: return deck.address.isEmpty ? "Connected · Wi-Fi" : "Connected · Wi-Fi · \(deck.address)"
        case let .problem(text): return text
        }
    }
}

private struct ToggleRow: View {
    let title: String
    @Binding var isOn: Bool

    var body: some View {
        HStack {
            Text(title).font(.system(size: 13))
            Spacer()
            Toggle("", isOn: $isOn).labelsHidden().toggleStyle(.switch).controlSize(.small).tint(Style.toggleGreen)
        }
        .padding(.horizontal, 6)
        .padding(.vertical, 3)
    }
}

private struct MenuRow: View {
    let title: String
    let action: () -> Void
    @State private var hover = false

    var body: some View {
        Button(action: action) {
            Text(title).font(.system(size: 13))
                .foregroundColor(hover ? .white : .primary)
                .frame(maxWidth: .infinity, alignment: .leading)
                .padding(.horizontal, 6).padding(.vertical, 5)
                .background(RoundedRectangle(cornerRadius: 6).fill(hover ? Color.accentColor : .clear))
                .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .onHover { hover = $0 }
    }
}
