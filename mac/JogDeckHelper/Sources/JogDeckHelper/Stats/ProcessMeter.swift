// The top three processes by CPU and by memory, as Activity Monitor counts
// them: CPU as percent of one core, memory as the physical footprint.
// Processes of other users (root) cannot be read without privileges and are left out.
import AppKit
import Darwin

struct ProcessEntry {
    var name: String
    var value: Double
}

final class ProcessMeter {
    private var lastCPU: [pid_t: UInt64] = [:]   // nanoseconds of CPU time
    private var lastTime: UInt64 = 0
    private let timebase: (numer: UInt64, denom: UInt64)
    private var names: [pid_t: String] = [:]

    init() {
        var info = mach_timebase_info_data_t()
        mach_timebase_info(&info)
        timebase = (UInt64(info.numer), UInt64(max(1, info.denom)))
    }

    struct Sample {
        var topCPU: [ProcessEntry] = []
        var topMemory: [ProcessEntry] = []
        var all: [pid_t: (name: String, cpu: Double)] = [:]
    }

    func sample() -> Sample {
        let count = proc_listallpids(nil, 0)
        guard count > 0 else { return Sample() }
        var pids = [pid_t](repeating: 0, count: Int(count) + 32)
        let got = Int(proc_listallpids(&pids, Int32(pids.count * MemoryLayout<pid_t>.size)))
        let now = DispatchTime.now().uptimeNanoseconds
        let wall = lastTime == 0 ? 0 : Double(now - lastTime)
        var cpuNow: [pid_t: UInt64] = [:]
        var byCPU: [ProcessEntry] = [], byMemory: [ProcessEntry] = []
        var s = Sample()
        for pid in pids.prefix(max(0, got)) where pid > 0 {
            var info = rusage_info_v2()
            let ok = withUnsafeMutablePointer(to: &info) { pointer in
                pointer.withMemoryRebound(to: rusage_info_t?.self, capacity: 1) {
                    proc_pid_rusage(pid, RUSAGE_INFO_V2, $0)
                }
            }
            guard ok == 0 else { continue }
            let ticks = info.ri_user_time + info.ri_system_time
            let ns = ticks * timebase.numer / timebase.denom
            cpuNow[pid] = ns
            let name = processName(pid)
            if wall > 0, let before = lastCPU[pid], ns >= before {
                let percent = Double(ns - before) / wall * 100
                byCPU.append(ProcessEntry(name: name, value: percent))
                s.all[pid] = (name, percent)
            }
            byMemory.append(ProcessEntry(name: name, value: Double(info.ri_phys_footprint) / 1_073_741_824))
        }
        lastCPU = cpuNow
        lastTime = now
        names = names.filter { cpuNow[$0.key] != nil }
        s.topCPU = Array(byCPU.sorted { $0.value > $1.value }.prefix(3))
        s.topMemory = Array(byMemory.sorted { $0.value > $1.value }.prefix(3))
        return s
    }

    private func processName(_ pid: pid_t) -> String {
        if let known = names[pid] { return known }
        var name = ""
        if let app = NSRunningApplication(processIdentifier: pid), let n = app.localizedName { name = n }
        if name.isEmpty {
            var buffer = [CChar](repeating: 0, count: 256)
            if proc_name(pid, &buffer, UInt32(buffer.count)) > 0 { name = String(cString: buffer) }
        }
        if name.isEmpty { name = "PID \(pid)" }
        names[pid] = name
        return name
    }
}
