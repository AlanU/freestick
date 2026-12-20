// swift-tools-version: 5.9
//
// FreeStick for Flutter: iOS and macOS with Swift Package Manager. Compiles
// the FreeStick sources bundled in the package's native/ folder (assembled
// by tool/prepare_package.py) through the small files in Sources/freestick.
import Foundation
import PackageDescription

// Flutter refers to this package through a symbolic link: find native/ from
// the real location.
let packageRoot = URL(fileURLWithPath: #filePath).resolvingSymlinksInPath()
    .deletingLastPathComponent()  // darwin/freestick
    .deletingLastPathComponent()  // darwin
    .deletingLastPathComponent()  // the Flutter package
let native = packageRoot.appendingPathComponent("native").path
// Header search paths outside the package must be given as flags.
let includes = [native, "\(native)/inc", "\(native)/bindings/c/include", "\(native)/bindings/c/src"]
    .flatMap { ["-I", $0] }

let package = Package(
    name: "freestick",
    platforms: [.iOS("13.0"), .macOS("10.15")],
    products: [.library(name: "freestick", targets: ["freestick"])],
    dependencies: [.package(name: "FlutterFramework", path: "../FlutterFramework")],
    targets: [
        .target(
            name: "freestick",
            dependencies: [.product(name: "FlutterFramework", package: "FlutterFramework")],
            cSettings: [.define("FREESTICK_C_KEEP"), .unsafeFlags(includes)],
            cxxSettings: [.define("FREESTICK_C_KEEP"), .unsafeFlags(includes)],
            linkerSettings: [
                .linkedFramework("Foundation"),
                .linkedFramework("GameController"),
                .linkedFramework("CoreHaptics"),
                .linkedFramework("IOKit", .when(platforms: [.macOS])),
                .linkedFramework("ForceFeedback", .when(platforms: [.macOS])),
                .linkedFramework("CoreFoundation", .when(platforms: [.macOS])),
            ]
        )
    ],
    cxxLanguageStandard: .cxx11
)
