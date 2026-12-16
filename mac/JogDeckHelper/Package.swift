// swift-tools-version:5.9
// JogDeck Helper: the Mac companion for JogDeck (menu-bar app). Build the
// signed app with ./build.sh; `swift build` alone makes a bare executable.
import PackageDescription

let package = Package(
    name: "JogDeckHelper",
    platforms: [.macOS(.v13)],
    targets: [
        .executableTarget(
            name: "JogDeckHelper",
            path: "Sources/JogDeckHelper",
            linkerSettings: [
                .linkedFramework("IOKit"),
                .linkedFramework("CoreAudio"),
                .linkedFramework("CoreWLAN"),
                .linkedFramework("ServiceManagement"),
                .linkedFramework("Network"),
            ]
        )
    ]
)
