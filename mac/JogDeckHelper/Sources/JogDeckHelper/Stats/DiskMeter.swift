// The startup disk's free space, read and write rates of all disks (IOKit
// block storage statistics) and the external volumes.
import Foundation
import IOKit

struct VolumeInfo {
    var name: String
    var url: URL
    var freeGB: Double
    var totalGB: Double
}

struct DiskSample {
    var freeGB = 0.0
    var totalGB = 0.0
    var name = "MACINTOSH HD"
    var readMBs = 0.0
    var writeMBs = 0.0
    var externals: [VolumeInfo] = []
}

final class DiskMeter {
    private var lastRead: UInt64 = 0, lastWrite: UInt64 = 0
    private var lastTime: TimeInterval = 0

    func sample() -> DiskSample {
        var s = DiskSample()
        let root = URL(fileURLWithPath: "/")
        if let v = try? root.resourceValues(forKeys: [.volumeAvailableCapacityForImportantUsageKey,
                                                      .volumeTotalCapacityKey, .volumeNameKey]) {
            s.freeGB = Double(v.volumeAvailableCapacityForImportantUsage ?? 0) / 1e9
            s.totalGB = Double(v.volumeTotalCapacity ?? 0) / 1e9
            if let n = v.volumeName, !n.isEmpty { s.name = n }
        }
        let (read, write) = Self.blockCounters()
        let now = Date().timeIntervalSince1970
        if lastTime > 0, now > lastTime {
            let dt = now - lastTime
            s.readMBs = Double(read &- lastRead) / dt / 1e6
            s.writeMBs = Double(write &- lastWrite) / dt / 1e6
            if read < lastRead { s.readMBs = 0 }
            if write < lastWrite { s.writeMBs = 0 }
        }
        lastRead = read; lastWrite = write; lastTime = now
        s.externals = Self.externalVolumes()
        return s
    }

    /// Bytes read and written since start, summed over every block storage driver.
    static func blockCounters() -> (UInt64, UInt64) {
        var iterator: io_iterator_t = 0
        guard IOServiceGetMatchingServices(kIOMainPortDefault, IOServiceMatching("IOBlockStorageDriver"),
                                           &iterator) == KERN_SUCCESS else { return (0, 0) }
        defer { IOObjectRelease(iterator) }
        var read: UInt64 = 0, write: UInt64 = 0
        var service = IOIteratorNext(iterator)
        while service != 0 {
            if let stats = IORegistryEntryCreateCFProperty(service, "Statistics" as CFString, kCFAllocatorDefault, 0)?
                .takeRetainedValue() as? [String: Any] {
                read += (stats["Bytes (Read)"] as? NSNumber)?.uint64Value ?? 0
                write += (stats["Bytes (Write)"] as? NSNumber)?.uint64Value ?? 0
            }
            IOObjectRelease(service)
            service = IOIteratorNext(iterator)
        }
        return (read, write)
    }

    /// Local volumes under /Volumes that are not part of the internal disk.
    static func externalVolumes() -> [VolumeInfo] {
        let keys: [URLResourceKey] = [.volumeNameKey, .volumeIsInternalKey, .volumeIsEjectableKey,
                                      .volumeIsRemovableKey, .volumeIsLocalKey, .volumeIsBrowsableKey,
                                      .volumeAvailableCapacityKey, .volumeTotalCapacityKey]
        let urls = FileManager.default.mountedVolumeURLs(includingResourceValuesForKeys: keys,
                                                         options: [.skipHiddenVolumes]) ?? []
        var list: [VolumeInfo] = []
        for url in urls where url.path.hasPrefix("/Volumes/") {
            guard let v = try? url.resourceValues(forKeys: Set(keys)) else { continue }
            guard v.volumeIsLocal ?? false, v.volumeIsBrowsable ?? true else { continue }
            let external = !(v.volumeIsInternal ?? true) || (v.volumeIsEjectable ?? false) || (v.volumeIsRemovable ?? false)
            guard external else { continue }
            list.append(VolumeInfo(name: v.volumeName ?? url.lastPathComponent, url: url,
                                   freeGB: Double(v.volumeAvailableCapacity ?? 0) / 1e9,
                                   totalGB: Double(v.volumeTotalCapacity ?? 0) / 1e9))
        }
        return list
    }
}
