// Memory as Activity Monitor shows it: Memory Used = app memory + wired +
// compressed, the pressure level (green / yellow / red) and swap.
import Darwin

struct MemorySample {
    var pressure = 0          // 0 normal, 1 elevated, 2 critical
    var pressurePercent = -1  // 100 - kern.memorystatus_level
    var usedPercent = 0
    var usedGB = 0.0
    var totalGB = 0
    var swapGB = 0.0
}

enum MemoryMeter {
    static func sample() -> MemorySample {
        var m = MemorySample()
        let total = Double(Sysctl.int("hw.memsize") ?? 0)
        m.totalGB = Int((total / 1_073_741_824).rounded())

        var stats = vm_statistics64()
        var count = mach_msg_type_number_t(MemoryLayout<vm_statistics64>.size / MemoryLayout<integer_t>.size)
        let result = withUnsafeMutablePointer(to: &stats) {
            $0.withMemoryRebound(to: integer_t.self, capacity: Int(count)) {
                host_statistics64(mach_host_self(), HOST_VM_INFO64, $0, &count)
            }
        }
        if result == KERN_SUCCESS {
            let page = Double(vm_kernel_page_size)
            let app = Double(stats.internal_page_count) - Double(stats.purgeable_count)
            let used = (max(0, app) + Double(stats.wire_count) + Double(stats.compressor_page_count)) * page
            m.usedGB = used / 1_073_741_824
            if total > 0 { m.usedPercent = min(100, Int((used / total * 100).rounded())) }
        }

        switch Sysctl.int("kern.memorystatus_vm_pressure_level") ?? 1 {
        case 4: m.pressure = 2
        case 2: m.pressure = 1
        default: m.pressure = 0
        }
        if let level = Sysctl.int("kern.memorystatus_level") {
            m.pressurePercent = max(0, min(100, 100 - level))
        }

        var swap = xsw_usage()
        var size = MemoryLayout<xsw_usage>.size
        if sysctlbyname("vm.swapusage", &swap, &size, nil, 0) == 0 {
            m.swapGB = Double(swap.xsu_used) / 1_073_741_824
        }
        return m
    }
}
