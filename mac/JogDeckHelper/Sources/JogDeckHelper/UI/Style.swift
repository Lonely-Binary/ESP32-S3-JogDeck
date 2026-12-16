// Colours, the bundled font and the small drawings shared by the windows.
import AppKit
import CoreText
import SwiftUI

enum Style {
    static let screen = Color(red: 0x03 / 255, green: 0x10 / 255, blue: 0x0E / 255)
    static let phosphor = Color(red: 0x4C / 255, green: 0xF5 / 255, blue: 0xCF / 255)
    static let secondary = Color(red: 0x6E / 255, green: 0x6E / 255, blue: 0x73 / 255)
    static let okGreen = Color(red: 0x28 / 255, green: 0xC8 / 255, blue: 0x40 / 255)
    static let toggleGreen = Color(red: 0x34 / 255, green: 0xC7 / 255, blue: 0x59 / 255)

    /// Registers Share Tech Mono from the app's Resources (also listed in Info.plist).
    static func registerFonts() {
        for dir in ["Fonts", nil] as [String?] {
            if let url = Bundle.main.url(forResource: "ShareTechMono-Regular", withExtension: "ttf", subdirectory: dir) {
                CTFontManagerRegisterFontsForURL(url as CFURL, .process, nil)
                return
            }
        }
    }

    static func mono(_ size: CGFloat) -> Font {
        NSFont(name: "ShareTechMono-Regular", size: size) != nil
            ? .custom("ShareTechMono-Regular", size: size) : .system(size: size, design: .monospaced)
    }
}

/// The little JogDeck drawing: a dark screen with a glowing phosphor bar.
struct DeckChip: View {
    var width: CGFloat = 64
    var height: CGFloat = 18

    var body: some View {
        RoundedRectangle(cornerRadius: height > 24 ? 6 : 4)
            .fill(Style.screen)
            .overlay(RoundedRectangle(cornerRadius: height > 24 ? 6 : 4).stroke(Color(white: 0.13), lineWidth: 2))
            .overlay(alignment: .topLeading) {
                RoundedRectangle(cornerRadius: 1)
                    .fill(Style.phosphor)
                    .frame(width: width * (height > 24 ? 0.5 : 0.47), height: 4)
                    .shadow(color: Style.phosphor, radius: 3)
                    .padding(.leading, height > 24 ? 14 : 6)
                    .padding(.top, height > 24 ? 14 : 6)
            }
            .frame(width: width, height: height)
    }
}

enum MenuIcon {
    /// The menu-bar icon: a small screen with one signal wave, drawn as a template image.
    static let image: NSImage = {
        let img = NSImage(size: NSSize(width: 18, height: 16), flipped: true) { _ in
            NSColor.black.setStroke()
            let box = NSBezierPath(roundedRect: NSRect(x: 2.0, y: 5, width: 10, height: 6), xRadius: 1, yRadius: 1)
            box.lineWidth = 1.2
            box.stroke()
            let bar = NSBezierPath()
            bar.move(to: NSPoint(x: 4, y: 8)); bar.line(to: NSPoint(x: 8.5, y: 8))
            bar.lineWidth = 1.2
            bar.stroke()
            let wave = NSBezierPath()
            wave.move(to: NSPoint(x: 13.5, y: 4.5))
            wave.curve(to: NSPoint(x: 13.5, y: 11.5), controlPoint1: NSPoint(x: 14.7, y: 5.5), controlPoint2: NSPoint(x: 14.7, y: 10.5))
            wave.lineWidth = 1.2
            wave.lineCapStyle = .round
            wave.stroke()
            return true
        }
        img.isTemplate = true
        img.accessibilityDescription = "JogDeck Helper"
        return img
    }()
}
