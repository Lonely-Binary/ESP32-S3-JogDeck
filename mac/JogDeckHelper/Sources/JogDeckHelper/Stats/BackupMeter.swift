// Time Machine's last backup and the size of the Trash. Both live in places
// macOS guards (Full Disk Access): without it they are reported as unknown.
import Foundation

enum BackupMeter {
    /// Days since the last Time Machine backup and its date ("9 DEC"), or nil.
    static func lastBackup() -> (days: Int, date: String)? {
        guard let plist = NSDictionary(contentsOfFile: "/Library/Preferences/com.apple.TimeMachine.plist"),
              let destinations = plist["Destinations"] as? [[String: Any]], !destinations.isEmpty else { return nil }
        var latest: Date?
        for d in destinations {
            var dates = d["SnapshotDates"] as? [Date] ?? []
            if let r = d["ReferenceLocalSnapshotDate"] as? Date { dates.append(r) }
            if let m = dates.max(), latest == nil || m > latest! { latest = m }
        }
        guard let date = latest else { return nil }
        let days = max(0, Int(Date().timeIntervalSince(date) / 86400))
        let f = DateFormatter()
        f.locale = Locale(identifier: "en_US_POSIX")
        f.dateFormat = "d MMM"
        return (days, f.string(from: date).uppercased())
    }
}

enum TrashMeter {
    /// The Trash in GB, or nil when macOS does not let the Helper look.
    static func sizeGB() -> Double? {
        let trash = FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent(".Trash")
        guard (try? FileManager.default.contentsOfDirectory(atPath: trash.path)) != nil else { return nil }
        guard let e = FileManager.default.enumerator(at: trash, includingPropertiesForKeys: [.totalFileAllocatedSizeKey],
                                                     options: [], errorHandler: { _, _ in true }) else { return nil }
        var total: Int64 = 0
        for case let url as URL in e {
            total += Int64((try? url.resourceValues(forKeys: [.totalFileAllocatedSizeKey]))?.totalFileAllocatedSize ?? 0)
        }
        return Double(total) / 1e9
    }
}
