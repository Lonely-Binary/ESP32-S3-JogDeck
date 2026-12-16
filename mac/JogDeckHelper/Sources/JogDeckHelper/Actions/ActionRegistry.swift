// The fixed list of things JogDeck may ask this Mac to do. Nothing else can be
// run: an action is one of these cases, and only when the person allows it.
import Foundation

enum DeckAction: String, CaseIterable, Identifiable {
    case awake, mic, focus, lock, screen, snap, theme, eject, trash

    var id: String { rawValue }

    /// Its bit in the "al" field of the stats line.
    var bit: Int {
        switch self {
        case .awake: return 1
        case .mic: return 2
        case .focus: return 4
        case .lock: return 8
        case .screen: return 16
        case .snap: return 32
        case .theme: return 64
        case .eject: return 128
        case .trash: return 256
        }
    }

    var title: String {
        switch self {
        case .awake: return "Keep Mac awake"
        case .mic: return "Mute microphone"
        case .focus: return "Focus / Do Not Disturb"
        case .lock: return "Lock screen"
        case .screen: return "Turn display off"
        case .snap: return "Screenshot"
        case .theme: return "Dark mode"
        case .eject: return "Eject external drives"
        case .trash: return "Empty Trash"
        }
    }

    var allowedByDefault: Bool { self != .trash }
}

struct ActionResult {
    var ok: Bool
    var message: String

    static let done = ActionResult(ok: true, message: "")
    static func failed(_ why: String) -> ActionResult { ActionResult(ok: false, message: why) }
    static let notAllowed = failed("NOT ALLOWED")
    static let needsAccess = failed("NEEDS ACCESS")
}

/// Which actions the person allows (the switches in the menu), kept in UserDefaults.
final class AllowList: ObservableObject {
    @Published private(set) var allowed: Set<DeckAction>

    init() {
        let d = UserDefaults.standard
        var set = Set<DeckAction>()
        for a in DeckAction.allCases {
            let key = "allow." + a.rawValue
            if d.object(forKey: key) == nil ? a.allowedByDefault : d.bool(forKey: key) { set.insert(a) }
        }
        allowed = set
    }

    func isAllowed(_ a: DeckAction) -> Bool { allowed.contains(a) }

    func set(_ a: DeckAction, _ on: Bool) {
        if on { allowed.insert(a) } else { allowed.remove(a) }
        UserDefaults.standard.set(on, forKey: "allow." + a.rawValue)
    }

    var bits: Int { allowed.reduce(0) { $0 | $1.bit } }
}

/// Runs an action and answers on the main queue.
final class ActionRunner {
    let keepAwake = KeepAwake()
    let microphone = Microphone()
    let focus = FocusShortcuts()
    let appearance = Appearance()

    func run(_ action: DeckAction, on: Bool, allow: AllowList, done: @escaping (ActionResult) -> Void) {
        guard allow.isAllowed(action) else { return done(.notAllowed) }
        switch action {
        case .awake: done(keepAwake.set(on))
        case .mic: done(microphone.setMuted(on))
        case .focus: focus.set(on, done: done)
        case .lock: done(Keystrokes.lockScreen())
        case .screen: background(done) { DisplaySleep.now() }
        case .snap: done(Keystrokes.screenshot())
        case .theme: done(appearance.setDark(on))
        case .eject: background(done) { Drives.ejectAll() }
        case .trash: done(Trash.empty())
        }
    }

    private func background(_ done: @escaping (ActionResult) -> Void, _ work: @escaping () -> ActionResult) {
        DispatchQueue.global(qos: .userInitiated).async {
            let r = work()
            DispatchQueue.main.async { done(r) }
        }
    }
}
