// Puts every reading together into the "stats" line of PROTOCOL.md.
import Foundation

struct MacSnapshot {
    var cpu = CPUMeter.Sample()
    var memory = MemorySample()
    var disk = DiskSample()
    var network = NetworkSample()
    var battery: BatterySample?
    var processes = ProcessMeter.Sample()
    var backup: (days: Int, date: String)?
    var trashGB: Double?
}

final class StatsCollector {
    let cpu = CPUMeter()
    private let disk = DiskMeter()
    private let network = NetworkMeter()
    private let processes = ProcessMeter()
    private var slowAt = Date.distantPast
    private var backup: (days: Int, date: String)?
    private var trash: Double?

    func collect() -> MacSnapshot {
        var s = MacSnapshot()
        s.cpu = cpu.sample()
        s.memory = MemoryMeter.sample()
        s.disk = disk.sample()
        s.network = network.sample()
        s.battery = BatteryMeter.sample()
        s.processes = processes.sample()
        if Date().timeIntervalSince(slowAt) > 30 {      // these change slowly and cost more
            slowAt = Date()
            backup = BackupMeter.lastBackup()
            trash = TrashMeter.sizeGB()
        }
        s.backup = backup
        s.trashGB = trash
        return s
    }

    func refreshTrashSoon() { slowAt = .distantPast }

    static var macName: String {
        deckText(Host.current().localizedName ?? "MAC", max: 20)
    }

    static func statsLine(_ s: MacSnapshot, actions: ActionRunner, allowed: Int) -> String {
        var j = JSONLine()
        j.add("t", "stats")
        j.add("name", macName)
        j.add("now", Int(Date().timeIntervalSince1970))
        j.add("tz", TimeZone.current.secondsFromGMT())
        j.add("cpu", s.cpu.total)
        j.addRaw("p", "[" + s.cpu.performance.map(String.init).joined(separator: ",") + "]")
        j.addRaw("e", "[" + s.cpu.efficiency.map(String.init).joined(separator: ",") + "]")
        j.add("mp", s.memory.pressure)
        j.add("mpct", s.memory.usedPercent)
        j.add("mpp", s.memory.pressurePercent)
        j.add("mu", s.memory.usedGB)
        j.add("mt", s.memory.totalGB)
        j.add("sw", s.memory.swapGB)
        j.add("df", s.disk.freeGB)
        j.add("dt", s.disk.totalGB)
        j.add("dn", deckText(s.disk.name, max: 16))
        j.add("dr", s.disk.readMBs)
        j.add("dw", s.disk.writeMBs)
        let ext = s.disk.externals.prefix(2).map {
            "[\(JSONLine.quote(deckText($0.name, max: 16))),\(JSONLine.number($0.freeGB)),\(JSONLine.number($0.totalGB))]"
        }
        j.addRaw("x", "[" + ext.joined(separator: ",") + "]")
        j.add("nd", s.network.downMBs, decimals: 2)
        j.add("nu", s.network.upMBs, decimals: 2)
        j.add("rssi", s.network.rssi)
        j.add("nb", s.network.sinceBootGB)
        if let b = s.battery {
            var bj = JSONLine()
            bj.add("p", b.percent); bj.add("c", b.charging); bj.add("ac", b.onPower); bj.add("m", b.minutesLeft)
            bj.add("h", b.health); bj.add("cy", b.cycles); bj.add("tc", b.temperature)
            j.addRaw("b", bj.text)
        } else {
            j.addRaw("b", "null")
        }
        let tc = s.processes.topCPU.map { "[\(JSONLine.quote(deckText($0.name, max: 16))),\(Int($0.value.rounded()))]" }
        j.addRaw("tc", "[" + tc.joined(separator: ",") + "]")
        let tm = s.processes.topMemory.map { "[\(JSONLine.quote(deckText($0.name, max: 16))),\(JSONLine.number($0.value))]" }
        j.addRaw("tm", "[" + tm.joined(separator: ",") + "]")
        j.add("bk", s.backup?.days ?? -1)
        j.add("bkd", s.backup?.date ?? "")
        j.add("aw", actions.keepAwake.isOn)
        j.add("mic", actions.microphone.isMuted)
        j.add("foc", actions.focus.state)
        j.add("dark", actions.appearance.isDark)
        j.add("tr", s.trashGB ?? -1)
        j.add("nx", s.disk.externals.count)
        j.add("al", allowed)
        return j.text
    }
}
