// Watches the readings and says when JogDeck should show an alert. Each kind
// fires once, and again only after its condition has cleared (PROTOCOL.md).
import Foundation

struct DeckAlert {
    var kind: String
    var big: String
    var sub: String
}

final class AlertWatcher {
    private var diskArmed = true
    private var memCriticalSince: Date?, memNormalSince: Date?
    private var memArmed = true
    private var batteryArmed = true
    private var cpuSince: [String: Date] = [:]       // a process at 90 % or more since
    private var cpuQuietSince: [String: Date] = [:]  // fired, and under 50 % since
    private var cpuFired = Set<String>()
    private var backupFiredAt: Date?

    func check(_ s: MacSnapshot, now: Date = Date()) -> [DeckAlert] {
        var out: [DeckAlert] = []

        // Startup disk under 10 % free; again after it rose above 12 %.
        if s.disk.totalGB > 0 {
            let pct = s.disk.freeGB / s.disk.totalGB * 100
            if diskArmed && pct < 10 {
                diskArmed = false
                out.append(DeckAlert(kind: "disk", big: "DISK NEARLY FULL",
                                     sub: "\(deckText(s.disk.name, max: 16)) · \(Int(s.disk.freeGB.rounded())) GB LEFT (\(Int(pct.rounded()))%)"))
            } else if pct > 12 { diskArmed = true }
        }

        // Memory pressure critical for 10 s; again after 60 s of normal.
        if s.memory.pressure == 2 {
            memNormalSince = nil
            if memCriticalSince == nil { memCriticalSince = now }
            if memArmed, now.timeIntervalSince(memCriticalSince!) >= 10 {
                memArmed = false
                out.append(DeckAlert(kind: "mem", big: "MEMORY CRITICAL",
                                     sub: "PRESSURE RED · SWAP \(JSONLine.number(s.memory.swapGB)) GB"))
            }
        } else {
            memCriticalSince = nil
            if s.memory.pressure == 0 {
                if memNormalSince == nil { memNormalSince = now }
                if now.timeIntervalSince(memNormalSince!) >= 60 { memArmed = true }
            } else { memNormalSince = nil }
        }

        // On battery at 15 % or less; again after charging or above 20 %.
        if let b = s.battery {
            if batteryArmed && !b.onPower && b.percent <= 15 {
                batteryArmed = false
                var sub = "\(b.percent)%"
                if b.minutesLeft > 0 { sub += String(format: " · ABOUT %d:%02d LEFT", b.minutesLeft / 60, b.minutesLeft % 60) }
                out.append(DeckAlert(kind: "bat", big: "BATTERY LOW", sub: sub))
            } else if b.charging || b.onPower || b.percent > 20 { batteryArmed = true }
        }

        // One process at 90 % or more for 5 minutes; again after under 50 % for a minute.
        var seen = Set<String>()
        for (_, p) in s.processes.all {
            let name = p.name
            seen.insert(name)
            if p.cpu >= 90 {
                cpuQuietSince[name] = nil
                if cpuSince[name] == nil { cpuSince[name] = now }
                if !cpuFired.contains(name), now.timeIntervalSince(cpuSince[name]!) >= 300 {
                    cpuFired.insert(name)
                    out.append(DeckAlert(kind: "cpu", big: "CPU AT \(min(999, Int(p.cpu.rounded())))%",
                                         sub: "\(deckText(name, max: 16)) · FOR 5 MIN"))
                }
            } else {
                cpuSince[name] = nil
                if p.cpu < 50, cpuFired.contains(name) {
                    if cpuQuietSince[name] == nil { cpuQuietSince[name] = now }
                    if now.timeIntervalSince(cpuQuietSince[name]!) >= 60 { cpuFired.remove(name); cpuQuietSince[name] = nil }
                }
            }
        }
        for name in Array(cpuSince.keys) where !seen.contains(name) { cpuSince[name] = nil }
        for name in Array(cpuFired) where !seen.contains(name) { cpuFired.remove(name) }

        // Time Machine more than 7 days behind; again a day later.
        if let bk = s.backup, bk.days > 7 {
            if backupFiredAt == nil || now.timeIntervalSince(backupFiredAt!) >= 86400 {
                backupFiredAt = now
                out.append(DeckAlert(kind: "bk", big: "NO BACKUP \(bk.days)D", sub: "LAST TIME MACHINE: \(bk.date)"))
            }
        } else { backupFiredAt = nil }

        return out
    }
}
