// Network rates and totals from the 64-bit interface counters
// (sysctl NET_RT_IFLIST2), Wi-Fi signal from CoreWLAN.
import CoreWLAN
import Darwin
import Foundation

struct NetworkSample {
    var downMBs = 0.0
    var upMBs = 0.0
    var rssi = 0
    var sinceBootGB = 0.0
}

final class NetworkMeter {
    private var lastIn: UInt64 = 0, lastOut: UInt64 = 0
    private var lastTime: TimeInterval = 0

    func sample() -> NetworkSample {
        var s = NetworkSample()
        let (inBytes, outBytes) = Self.counters()
        let now = Date().timeIntervalSince1970
        if lastTime > 0, now > lastTime, inBytes >= lastIn, outBytes >= lastOut {
            let dt = now - lastTime
            s.downMBs = Double(inBytes - lastIn) / dt / 1e6
            s.upMBs = Double(outBytes - lastOut) / dt / 1e6
        }
        lastIn = inBytes; lastOut = outBytes; lastTime = now
        s.sinceBootGB = Double(inBytes + outBytes) / 1e9
        if let wifi = CWWiFiClient.shared().interface(), wifi.powerOn() {
            s.rssi = wifi.rssiValue()
        }
        return s
    }

    /// Bytes in and out over the physical interfaces (en0, en1 ...). Tunnels
    /// such as VPNs are left out, as their traffic also passes an en interface.
    static func counters() -> (UInt64, UInt64) {
        var mib: [Int32] = [CTL_NET, PF_ROUTE, 0, 0, NET_RT_IFLIST2, 0]
        var length = 0
        guard sysctl(&mib, 6, nil, &length, nil, 0) == 0, length > 0 else { return (0, 0) }
        var buffer = [UInt8](repeating: 0, count: length)
        guard sysctl(&mib, 6, &buffer, &length, nil, 0) == 0 else { return (0, 0) }
        var inBytes: UInt64 = 0, outBytes: UInt64 = 0
        buffer.withUnsafeBytes { raw in
            var offset = 0
            while offset + MemoryLayout<if_msghdr>.size <= length {
                let header = raw.loadUnaligned(fromByteOffset: offset, as: if_msghdr.self)
                if header.ifm_msglen == 0 { break }
                if Int32(header.ifm_type) == RTM_IFINFO2, offset + MemoryLayout<if_msghdr2>.size <= length {
                    let h2 = raw.loadUnaligned(fromByteOffset: offset, as: if_msghdr2.self)
                    var name = [CChar](repeating: 0, count: Int(IF_NAMESIZE) + 1)
                    if if_indextoname(UInt32(h2.ifm_index), &name) != nil, String(cString: name).hasPrefix("en") {
                        inBytes += h2.ifm_data.ifi_ibytes
                        outBytes += h2.ifm_data.ifi_obytes
                    }
                }
                offset += Int(header.ifm_msglen)
            }
        }
        return (inBytes, outBytes)
    }
}
