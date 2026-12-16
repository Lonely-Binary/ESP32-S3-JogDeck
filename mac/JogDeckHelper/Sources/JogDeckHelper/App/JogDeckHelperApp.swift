// JogDeck Helper: a menu-bar app that sends this Mac's status to a JogDeck
// running MacDeck, and runs the few actions the person allows from its wheel.
import AppKit
import SwiftUI

final class AppDelegate: NSObject, NSApplicationDelegate {
    let deck = DeckManager()
    let updates = UpdateChecker()
    lazy var windows = WindowManager(deck: deck)

    func applicationDidFinishLaunching(_ notification: Notification) {
        Style.registerFonts()
        deck.onPairingNeeded = { [weak self] in self?.windows.showPairing() }
        deck.start()
        updates.start()
        #if DEBUG
        // Development only: JOGDECK_SHOW=dropdown | pairing opens that view in a window to look at.
        switch ProcessInfo.processInfo.environment["JOGDECK_SHOW"] {
        case "dropdown":
            windows.showForReview(DropdownView(deck: deck, allow: deck.allow, updates: updates, windows: windows))
            return
        case "pairing":
            deck.pairing = DeckManager.PairingSession(deckName: "Desk JogDeck", address: "192.168.1.42", code: "4719")
            windows.showPairing()
            return
        default: break
        }
        #endif
        let d = UserDefaults.standard
        if !d.bool(forKey: "welcomed") {
            d.set(true, forKey: "welcomed")
            if Bundle.main.bundlePath.hasPrefix("/Applications/") { LoginItem.set(true) }   // on by default once installed; a switch in the menu
            windows.showWelcome()
        }
    }

    func applicationWillTerminate(_ notification: Notification) {
        deck.stop()
    }
}

@main
struct JogDeckHelperApp: App {
    @NSApplicationDelegateAdaptor(AppDelegate.self) var app

    var body: some Scene {
        MenuBarExtra {
            DropdownView(deck: app.deck, allow: app.deck.allow, updates: app.updates, windows: app.windows)
        } label: {
            Image(nsImage: MenuIcon.image)
        }
        .menuBarExtraStyle(.window)
    }
}
