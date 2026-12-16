// Where the pairing lives: the key K in the login Keychain (one item per
// JogDeck, by its id), the Helper's own id and the paired JogDeck's id in
// UserDefaults.
import Foundation
import Security

enum PairingStore {
    private static let service = "com.lonelybinary.jogdeck.helper"
    private static let defaults = UserDefaults.standard

    /// This Helper's id (16 hex), made once.
    static var helperId: String {
        if let id = defaults.string(forKey: "helperId"), id.count == 16 { return id }
        let id = DeckCrypto.randomHex(bytes: 8)
        defaults.set(id, forKey: "helperId")
        return id
    }

    /// The JogDeck this Mac is paired with (one at a time).
    static var pairedDeviceId: String? {
        get { defaults.string(forKey: "pairedDevice") }
        set { defaults.set(newValue, forKey: "pairedDevice") }
    }

    static var pairedDeviceName: String? {
        get { defaults.string(forKey: "pairedDeviceName") }
        set { defaults.set(newValue, forKey: "pairedDeviceName") }
    }

    static func key(for deviceId: String) -> Data? {
        let query: [String: Any] = [
            kSecClass as String: kSecClassGenericPassword,
            kSecAttrService as String: service,
            kSecAttrAccount as String: deviceId,
            kSecReturnData as String: true,
            kSecMatchLimit as String: kSecMatchLimitOne,
        ]
        var result: AnyObject?
        guard SecItemCopyMatching(query as CFDictionary, &result) == errSecSuccess,
              let data = result as? Data, data.count == 32 else { return nil }
        return data
    }

    @discardableResult
    static func save(key: Data, deviceId: String, name: String) -> Bool {
        deleteKey(for: deviceId)
        let item: [String: Any] = [
            kSecClass as String: kSecClassGenericPassword,
            kSecAttrService as String: service,
            kSecAttrAccount as String: deviceId,
            kSecAttrLabel as String: "JogDeck pairing key",
            kSecAttrAccessible as String: kSecAttrAccessibleAfterFirstUnlock,
            kSecValueData as String: key,
        ]
        let ok = SecItemAdd(item as CFDictionary, nil) == errSecSuccess
        if ok {
            if let old = pairedDeviceId, old != deviceId { deleteKey(for: old) }
            pairedDeviceId = deviceId
            pairedDeviceName = name
        }
        return ok
    }

    static func deleteKey(for deviceId: String) {
        let query: [String: Any] = [
            kSecClass as String: kSecClassGenericPassword,
            kSecAttrService as String: service,
            kSecAttrAccount as String: deviceId,
        ]
        SecItemDelete(query as CFDictionary)
    }

    static func forget() {
        if let id = pairedDeviceId { deleteKey(for: id) }
        pairedDeviceId = nil
        pairedDeviceName = nil
    }
}
