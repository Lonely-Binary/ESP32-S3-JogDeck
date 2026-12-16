// Mute the default input device with Core Audio. Devices without a mute
// control are turned down to volume 0 instead, and the volume they had is
// put back when unmuted. Nothing is ever recorded.
import CoreAudio
import Foundation

final class Microphone {
    private let savedKey = "micSavedVolume"

    private func defaultInput() -> AudioDeviceID? {
        var id = AudioDeviceID(0)
        var size = UInt32(MemoryLayout<AudioDeviceID>.size)
        var address = AudioObjectPropertyAddress(mSelector: kAudioHardwarePropertyDefaultInputDevice,
                                                 mScope: kAudioObjectPropertyScopeGlobal,
                                                 mElement: kAudioObjectPropertyElementMain)
        guard AudioObjectGetPropertyData(AudioObjectID(kAudioObjectSystemObject), &address, 0, nil, &size, &id) == noErr,
              id != 0 else { return nil }
        return id
    }

    private func address(_ selector: AudioObjectPropertySelector, _ element: UInt32) -> AudioObjectPropertyAddress {
        AudioObjectPropertyAddress(mSelector: selector, mScope: kAudioDevicePropertyScopeInput, mElement: element)
    }

    private func settable(_ device: AudioDeviceID, _ a: AudioObjectPropertyAddress) -> Bool {
        var a = a
        guard AudioObjectHasProperty(device, &a) else { return false }
        var can: DarwinBoolean = false
        return AudioObjectIsPropertySettable(device, &a, &can) == noErr && can.boolValue
    }

    /// The volume elements of the device: the main one, or each channel.
    private func volumeElements(_ device: AudioDeviceID) -> [UInt32] {
        if settable(device, address(kAudioDevicePropertyVolumeScalar, kAudioObjectPropertyElementMain)) {
            return [kAudioObjectPropertyElementMain]
        }
        return (1...8).map { UInt32($0) }.filter { settable(device, address(kAudioDevicePropertyVolumeScalar, $0)) }
    }

    private func volume(_ device: AudioDeviceID, _ element: UInt32) -> Float32? {
        var a = address(kAudioDevicePropertyVolumeScalar, element)
        var v: Float32 = 0
        var size = UInt32(MemoryLayout<Float32>.size)
        return AudioObjectGetPropertyData(device, &a, 0, nil, &size, &v) == noErr ? v : nil
    }

    private func setVolume(_ device: AudioDeviceID, _ element: UInt32, _ v: Float32) -> Bool {
        var a = address(kAudioDevicePropertyVolumeScalar, element)
        var value = v
        return AudioObjectSetPropertyData(device, &a, 0, nil, UInt32(MemoryLayout<Float32>.size), &value) == noErr
    }

    var isMuted: Bool {
        guard let device = defaultInput() else { return false }
        var a = address(kAudioDevicePropertyMute, kAudioObjectPropertyElementMain)
        if AudioObjectHasProperty(device, &a) {
            var muted: UInt32 = 0
            var size = UInt32(MemoryLayout<UInt32>.size)
            if AudioObjectGetPropertyData(device, &a, 0, nil, &size, &muted) == noErr, muted != 0 { return true }
        }
        let elements = volumeElements(device)
        return !elements.isEmpty && elements.allSatisfy { (volume(device, $0) ?? 1) == 0 }
    }

    func setMuted(_ mute: Bool) -> ActionResult {
        guard let device = defaultInput() else { return .failed("NO MICROPHONE") }
        var a = address(kAudioDevicePropertyMute, kAudioObjectPropertyElementMain)
        if settable(device, a) {
            var value: UInt32 = mute ? 1 : 0
            if AudioObjectSetPropertyData(device, &a, 0, nil, UInt32(MemoryLayout<UInt32>.size), &value) == noErr {
                // A device turned down by an earlier fallback gets its volume back too.
                if !mute { restoreVolume(device) }
                return .done
            }
        }
        let elements = volumeElements(device)
        guard !elements.isEmpty else { return .failed("FAILED") }
        if mute {
            let current = elements.compactMap { volume(device, $0) }.max() ?? 1
            if current > 0 { UserDefaults.standard.set(Double(current), forKey: savedKey) }
            return elements.allSatisfy { setVolume(device, $0, 0) } ? .done : .failed("FAILED")
        }
        return restoreVolume(device) ? .done : .failed("FAILED")
    }

    @discardableResult
    private func restoreVolume(_ device: AudioDeviceID) -> Bool {
        let elements = volumeElements(device)
        guard !elements.isEmpty else { return true }
        let isZero = elements.allSatisfy { (volume(device, $0) ?? 1) == 0 }
        guard isZero else { return true }
        let saved = UserDefaults.standard.object(forKey: savedKey) as? Double ?? 0.75
        return elements.allSatisfy { setVolume(device, $0, Float32(saved)) }
    }
}
