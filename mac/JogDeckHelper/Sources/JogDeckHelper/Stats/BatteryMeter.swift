// The battery: charge, charging and time left from IOPowerSources; cycles,
// health and temperature from the AppleSmartBattery entry in the IORegistry.
// nil on a Mac without a battery.
import Foundation
import IOKit
import IOKit.ps

struct BatterySample {
    var percent = 0
    var charging = false
    var onPower = false
    var minutesLeft = -1
    var health = -1
    var cycles = -1
    var temperature = -99
}

enum BatteryMeter {
    static func sample() -> BatterySample? {
        guard let blob = IOPSCopyPowerSourcesInfo()?.takeRetainedValue(),
              let list = IOPSCopyPowerSourcesList(blob)?.takeRetainedValue() as? [CFTypeRef] else { return nil }
        for source in list {
            guard let d = IOPSGetPowerSourceDescription(blob, source)?.takeUnretainedValue() as? [String: Any],
                  (d["Type"] as? String) == "InternalBattery" else { continue }
            var b = BatterySample()
            let current = d["Current Capacity"] as? Int ?? 0
            let max = d["Max Capacity"] as? Int ?? 100
            b.percent = max > 0 ? Int((Double(current) / Double(max) * 100).rounded()) : current
            b.charging = d["Is Charging"] as? Bool ?? false
            b.onPower = (d["Power Source State"] as? String) == "AC Power"
            let minutes = b.charging ? d["Time to Full Charge"] as? Int : d["Time to Empty"] as? Int
            if let m = minutes, m >= 0, m < 6000, b.charging || !b.onPower { b.minutesLeft = m }
            smartBattery(into: &b)
            return b
        }
        return nil
    }

    private static func smartBattery(into b: inout BatterySample) {
        let service = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("AppleSmartBattery"))
        guard service != 0 else { return }
        defer { IOObjectRelease(service) }
        var props: Unmanaged<CFMutableDictionary>?
        guard IORegistryEntryCreateCFProperties(service, &props, kCFAllocatorDefault, 0) == KERN_SUCCESS,
              let dict = props?.takeRetainedValue() as? [String: Any] else { return }
        let data = dict["BatteryData"] as? [String: Any] ?? [:]
        func number(_ key: String) -> Int? {
            (dict[key] as? NSNumber)?.intValue ?? (data[key] as? NSNumber)?.intValue
        }
        if let c = number("CycleCount") { b.cycles = c }
        let design = number("DesignCapacity") ?? 0
        // The capacity macOS calls "Maximum Capacity": the raw full charge, or the nominal one.
        let full = number("AppleRawMaxCapacity") ?? number("NominalChargeCapacity") ?? number("FullChargeCapacity") ?? 0
        if design > 0, full > 0 { b.health = Swift.min(100, Int((Double(full) / Double(design) * 100).rounded())) }
        if let t = number("Temperature"), t > 0 { b.temperature = Int((Double(t) / 100).rounded()) }
        else if let t = number("VirtualTemperature"), t > 0 { b.temperature = Int((Double(t) / 100).rounded()) }
    }
}
