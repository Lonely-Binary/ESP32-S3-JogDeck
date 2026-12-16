// Keep awake: a power assertion that stops idle sleep (system and display),
// released when switched off or when the Helper quits.
import IOKit.pwr_mgt

final class KeepAwake {
    private var assertion: IOPMAssertionID = 0
    private(set) var isOn = false

    func set(_ on: Bool) -> ActionResult {
        if on == isOn { return .done }
        if on {
            let r = IOPMAssertionCreateWithName(kIOPMAssertionTypePreventUserIdleDisplaySleep as CFString,
                                                IOPMAssertionLevel(kIOPMAssertionLevelOn),
                                                "JogDeck: keep this Mac awake" as CFString, &assertion)
            guard r == kIOReturnSuccess else { return .failed("FAILED") }
            isOn = true
        } else {
            IOPMAssertionRelease(assertion)
            assertion = 0
            isOn = false
        }
        return .done
    }
}
