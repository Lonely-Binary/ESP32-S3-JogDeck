// The cryptography of the MacDeck protocol (PROTOCOL.md): X25519 pairing,
// HMAC-SHA256 keys and the tags on signed lines.
import CryptoKit
import Foundation

enum DeckCrypto {
    static func hmac(_ key: Data, _ message: String) -> Data {
        Data(HMAC<SHA256>.authenticationCode(for: Data(message.utf8), using: SymmetricKey(data: key)))
    }

    static func hex(_ data: Data) -> String {
        data.map { String(format: "%02x", $0) }.joined()
    }

    static func data(hex: String) -> Data? {
        guard hex.count % 2 == 0 else { return nil }
        var out = Data(capacity: hex.count / 2)
        var index = hex.startIndex
        while index < hex.endIndex {
            let next = hex.index(index, offsetBy: 2)
            guard let byte = UInt8(hex[index..<next], radix: 16) else { return nil }
            out.append(byte)
            index = next
        }
        return out
    }

    static func randomHex(bytes: Int) -> String {
        var buffer = [UInt8](repeating: 0, count: bytes)
        _ = SecRandomCopyBytes(kSecRandomDefault, bytes, &buffer)
        return hex(Data(buffer))
    }

    /// Compares two strings in time that does not depend on where they differ.
    static func same(_ a: String, _ b: String) -> Bool {
        let x = Array(a.utf8), y = Array(b.utf8)
        guard x.count == y.count else { return false }
        var diff: UInt8 = 0
        for i in 0..<x.count { diff |= x[i] ^ y[i] }
        return diff == 0
    }

    /// The pairing result: the key K and the 4-digit code both sides show.
    struct Pairing {
        let key: Data
        let code: String
    }

    static func pairing(privateKey: Curve25519.KeyAgreement.PrivateKey, devicePubHex: String,
                        helperPubHex: String) -> Pairing? {
        guard let devRaw = data(hex: devicePubHex), devRaw.count == 32,
              let devKey = try? Curve25519.KeyAgreement.PublicKey(rawRepresentation: devRaw),
              let shared = try? privateKey.sharedSecretFromKeyAgreement(with: devKey) else { return nil }
        let z = shared.withUnsafeBytes { Data($0) }
        if z.allSatisfy({ $0 == 0 }) { return nil }
        let key = hmac(z, "macdeck-key|\(devicePubHex)|\(helperPubHex)")
        let c = hmac(z, "macdeck-code|\(devicePubHex)|\(helperPubHex)")
        let n = (UInt32(c[0]) << 24) | (UInt32(c[1]) << 16) | (UInt32(c[2]) << 8) | UInt32(c[3])
        return Pairing(key: key, code: String(format: "%04u", n % 10000))
    }
}
