// Opens the pairing and welcome windows (a menu-bar app has no main window).
import AppKit
import SwiftUI

final class WindowManager {
    private let deck: DeckManager
    private var pairingWindow: NSWindow?
    private var welcomeWindow: NSWindow?

    init(deck: DeckManager) { self.deck = deck }

    func showPairing() {
        if deck.pairing?.done == true { deck.pairing = nil }
        pairingWindow = show(pairingWindow, title: "Pair JogDeck") { [weak self] close in
            PairingView(deck: self!.deck, close: close)
        } onClose: { [weak self] in
            if self?.deck.pairing?.done != true { self?.deck.cancelPairing() } else { self?.deck.pairing = nil }
        }
    }

    func showWelcome() {
        welcomeWindow = show(welcomeWindow, title: "Welcome to JogDeck Helper") { [weak self] close in
            WelcomeView(deck: self!.deck, close: close)
        } onClose: {}
    }

    #if DEBUG
    private var reviewWindow: NSWindow?
    func showForReview<V: View>(_ view: V) {
        reviewWindow = show(nil, title: "Review", content: { _ in view.background(Color(white: 0.98)) }, onClose: {})
    }
    #endif

    private func show<V: View>(_ existing: NSWindow?, title: String, content: (@escaping () -> Void) -> V,
                               onClose: @escaping () -> Void) -> NSWindow {
        NSApp.activate(ignoringOtherApps: true)
        if let w = existing, w.isVisible {
            w.makeKeyAndOrderFront(nil)
            return w
        }
        let window = NSWindow(contentRect: .zero, styleMask: [.titled, .closable], backing: .buffered, defer: false)
        window.title = title
        window.titleVisibility = .hidden
        window.isReleasedWhenClosed = false
        let closeAction: () -> Void = { [weak window] in window?.close() }
        window.contentViewController = NSHostingController(rootView: content(closeAction))
        window.center()
        let delegate = CloseDelegate(onClose)
        window.delegate = delegate
        objc_setAssociatedObject(window, &CloseDelegate.key, delegate, .OBJC_ASSOCIATION_RETAIN)
        window.makeKeyAndOrderFront(nil)
        return window
    }
}

private final class CloseDelegate: NSObject, NSWindowDelegate {
    static var key = 0
    let onClose: () -> Void
    init(_ onClose: @escaping () -> Void) { self.onClose = onClose }
    func windowWillClose(_ notification: Notification) { onClose() }
}
