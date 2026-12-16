// CPU use, total and per core, from the kernel's tick counters
// (host_processor_info). On Apple silicon the efficiency cores come first.
import Darwin

final class CPUMeter {
    private var previous: [(busy: UInt32, total: UInt32)] = []
    let performanceCores: Int
    let efficiencyCores: Int

    init() {
        let levels = Sysctl.int("hw.nperflevels") ?? 1
        let all = Sysctl.int("hw.logicalcpu") ?? 1
        if levels > 1 {
            efficiencyCores = Sysctl.int("hw.perflevel1.logicalcpu") ?? 0
            performanceCores = Sysctl.int("hw.perflevel0.logicalcpu") ?? (all - efficiencyCores)
        } else {
            efficiencyCores = 0
            performanceCores = all
        }
    }

    var coreCount: Int { performanceCores + efficiencyCores }

    struct Sample {
        var total = 0
        var performance: [Int] = []
        var efficiency: [Int] = []
    }

    func sample() -> Sample {
        var cpuCount: natural_t = 0
        var info: processor_info_array_t?
        var infoCount: mach_msg_type_number_t = 0
        guard host_processor_info(mach_host_self(), PROCESSOR_CPU_LOAD_INFO, &cpuCount, &info, &infoCount) == KERN_SUCCESS,
              let info else { return Sample() }
        defer {
            vm_deallocate(mach_task_self_, vm_address_t(bitPattern: info),
                          vm_size_t(Int(infoCount) * MemoryLayout<integer_t>.stride))
        }
        var now: [(busy: UInt32, total: UInt32)] = []
        let states = Int(CPU_STATE_MAX)
        for i in 0..<Int(cpuCount) {
            let user = UInt32(bitPattern: info[states * i + Int(CPU_STATE_USER)])
            let system = UInt32(bitPattern: info[states * i + Int(CPU_STATE_SYSTEM)])
            let idle = UInt32(bitPattern: info[states * i + Int(CPU_STATE_IDLE)])
            let nice = UInt32(bitPattern: info[states * i + Int(CPU_STATE_NICE)])
            let busy = user &+ system &+ nice
            now.append((busy, busy &+ idle))
        }
        var loads: [Int] = []
        var busySum: UInt64 = 0, totalSum: UInt64 = 0
        for i in 0..<now.count {
            let before = i < previous.count ? previous[i] : (busy: 0, total: 0)
            let busy = now[i].busy &- before.busy, total = now[i].total &- before.total
            busySum += UInt64(busy)
            totalSum += UInt64(total)
            loads.append(total == 0 ? 0 : min(100, Int((Double(busy) / Double(total) * 100).rounded())))
        }
        previous = now
        var s = Sample()
        s.total = totalSum == 0 ? 0 : min(100, Int((Double(busySum) / Double(totalSum) * 100).rounded()))
        let e = min(efficiencyCores, loads.count)
        s.efficiency = Array(loads.prefix(e).prefix(8))
        s.performance = Array(loads.dropFirst(e).prefix(16))
        return s
    }
}
