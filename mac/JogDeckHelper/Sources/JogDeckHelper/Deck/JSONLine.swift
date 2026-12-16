// A tiny JSON writer for the lines sent to JogDeck: compact, with numbers
// written exactly as wanted (one decimal for GB and MB/s).
import Foundation

struct JSONLine {
    private var parts: [String] = []

    static func quote(_ s: String) -> String {
        var out = "\""
        for u in s.unicodeScalars {
            switch u {
            case "\"": out += "\\\""
            case "\\": out += "\\\\"
            case "\n", "\r", "\t": out += " "
            default:
                if u.value < 0x20 { continue }
                out.unicodeScalars.append(u)
            }
        }
        return out + "\""
    }

    static func number(_ v: Double, decimals: Int = 1) -> String {
        guard v.isFinite else { return "0" }
        return String(format: "%.\(decimals)f", v)
    }

    mutating func add(_ key: String, _ value: String) { parts.append("\(Self.quote(key)):\(Self.quote(value))") }
    mutating func add(_ key: String, _ value: Int) { parts.append("\(Self.quote(key)):\(value)") }
    mutating func add(_ key: String, _ value: Bool) { parts.append("\(Self.quote(key)):\(value ? 1 : 0)") }
    mutating func add(_ key: String, _ value: Double, decimals: Int = 1) {
        parts.append("\(Self.quote(key)):\(Self.number(value, decimals: decimals))")
    }
    mutating func addRaw(_ key: String, _ json: String) { parts.append("\(Self.quote(key)):\(json)") }

    var text: String { "{" + parts.joined(separator: ",") + "}" }
}

/// Text for JogDeck's screen: upper case ASCII, plus · and °, cut to a length.
func deckText(_ s: String, max: Int) -> String {
    var out = ""
    let folded = s.folding(options: [.diacriticInsensitive, .widthInsensitive], locale: Locale(identifier: "en_US_POSIX"))
    for u in folded.uppercased().unicodeScalars {
        if u.value >= 0x20 && u.value < 0x7F || u == "·" || u == "°" { out.unicodeScalars.append(u) }
        else if u == "’" || u == "‘" { out += "'" }
        else if u == "–" || u == "—" { out += "-" }
        if out.count >= max { break }
    }
    return out.trimmingCharacters(in: .whitespaces)
}
