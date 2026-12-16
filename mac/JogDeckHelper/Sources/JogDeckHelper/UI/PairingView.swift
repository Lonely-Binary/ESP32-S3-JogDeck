// The pairing window: choose a JogDeck if there are several, then compare the
// 4-digit code on both screens and confirm.
import SwiftUI

struct PairingView: View {
    @ObservedObject var deck: DeckManager
    var close: () -> Void

    var body: some View {
        VStack(spacing: 0) {
            if let p = deck.pairing {
                session(p)
            } else {
                chooser
            }
        }
        .padding(EdgeInsets(top: 26, leading: 30, bottom: 24, trailing: 30))
        .frame(width: 440)
    }

    @ViewBuilder private func session(_ p: DeckManager.PairingSession) -> some View {
        Text(p.done ? "Paired" : "Pair with JogDeck?").font(.system(size: 20, weight: .bold)).padding(.top, 6)
        Text(subtitle(p))
            .font(.system(size: 13)).foregroundColor(Style.secondary).multilineTextAlignment(.center)
            .fixedSize(horizontal: false, vertical: true).padding(.top, 4)
        HStack(spacing: 10) {
            ForEach(Array((p.code ?? "····").enumerated()), id: \.offset) { _, c in
                Text(String(c))
                    .font(Style.mono(44))
                    .foregroundColor(p.code == nil ? Style.phosphor.opacity(0.25) : Style.phosphor)
                    .shadow(color: Style.phosphor.opacity(0.7), radius: 4)
                    .frame(width: 52, height: 66)
                    .background(RoundedRectangle(cornerRadius: 10).fill(Style.screen))
            }
        }
        .padding(.vertical, 18)
        Text(p.address.isEmpty ? p.deckName : "\(p.deckName) · \(p.address)")
            .font(.system(size: 13)).foregroundColor(Style.secondary)
        HStack(spacing: 10) {
            Spacer()
            if p.done {
                Button("Done") { close() }.keyboardShortcut(.defaultAction).controlSize(.large)
            } else {
                Button("Cancel") { deck.cancelPairing(); close() }.keyboardShortcut(.cancelAction).controlSize(.large)
                Button("Confirm") { deck.confirmPairing() }
                    .keyboardShortcut(.defaultAction).controlSize(.large)
                    .disabled(p.code == nil || p.confirmedHere)
            }
        }
        .padding(.top, 20)
    }

    private func subtitle(_ p: DeckManager.PairingSession) -> String {
        if let m = p.message { return m }
        if p.done { return "This Mac and \(p.deckName) are paired. JogDeck now shows this Mac." }
        if p.code == nil { return "Connecting to \(p.deckName)…" }
        if p.confirmedHere { return "Now press the wheel on JogDeck to confirm there too." }
        return "A JogDeck on your network wants to connect to this Mac.\nCheck that it shows the same code."
    }

    @ViewBuilder private var chooser: some View {
        Text("Pair a JogDeck").font(.system(size: 20, weight: .bold)).padding(.top, 6)
        Text(deck.decks.isEmpty
             ? "Looking for JogDeck on your Wi-Fi… Make sure it runs MacDeck and is on the same network as this Mac."
             : "Choose the JogDeck to pair with this Mac.")
            .font(.system(size: 13)).foregroundColor(Style.secondary).multilineTextAlignment(.center)
            .fixedSize(horizontal: false, vertical: true).padding(.top, 4)
        VStack(spacing: 0) {
            if deck.decks.isEmpty {
                ProgressView().controlSize(.small).padding(16)
            }
            ForEach(deck.decks) { d in
                HStack(spacing: 12) {
                    DeckChip(width: 40, height: 14)
                    VStack(alignment: .leading, spacing: 1) {
                        Text(d.name).font(.system(size: 13, weight: .semibold))
                        Text(d.pairing ? "Ready to pair" : d.paired ? "Paired with a Mac" : "Not ready")
                            .font(.system(size: 11)).foregroundColor(Style.secondary)
                    }
                    Spacer()
                    Button("Pair") { deck.pair(with: d) }
                }
                .padding(.vertical, 8)
                if d.id != deck.decks.last?.id { Divider() }
            }
        }
        .padding(.horizontal, 12).padding(.vertical, 4)
        .background(RoundedRectangle(cornerRadius: 8).fill(Color(nsColor: .controlBackgroundColor)))
        .padding(.top, 16)
        Text("A JogDeck already paired with another Mac: on JogDeck hold the wheel and choose PAIR WITH MAC.")
            .font(.system(size: 11)).foregroundColor(Style.secondary).multilineTextAlignment(.center)
            .fixedSize(horizontal: false, vertical: true).padding(.top, 10)
        HStack { Spacer(); Button("Close") { close() }.keyboardShortcut(.cancelAction).controlSize(.large) }
            .padding(.top, 16)
    }
}
