#
# FreeStick for Flutter: iOS and macOS with CocoaPods (freestick/Package.swift
# is the Swift Package Manager version). Compiles the FreeStick sources bundled
# in ../native (assembled by tool/prepare_package.py) through the small files
# in freestick/Sources/freestick, which that script also writes.
#
Pod::Spec.new do |s|
  s.name             = 'freestick'
  s.version          = '0.1.0'
  s.summary          = 'Game controller input for Flutter, from the FreeStick C++ library.'
  s.description      = <<-DESC
FreeStick reads game controllers through the platform's controller APIs
(GameController and IOHID on Apple platforms) and maps them to named inputs.
                       DESC
  s.homepage         = 'https://github.com/AlanU/freestick'
  s.license          = { :file => '../LICENSE' }
  s.author           = { 'Alan Uthoff' => 'https://github.com/AlanU' }
  s.source           = { :path => '.' }

  s.source_files     = 'freestick/Sources/freestick/**/*'
  s.ios.dependency 'Flutter'
  s.osx.dependency 'FlutterMacOS'
  s.ios.deployment_target = '13.0'
  s.osx.deployment_target = '10.15'
  s.ios.frameworks = 'Foundation', 'GameController', 'CoreHaptics'
  s.osx.frameworks = 'Foundation', 'GameController', 'CoreHaptics', 'IOKit', 'ForceFeedback', 'CoreFoundation'
  s.libraries = 'c++'
  s.requires_arc = true

  s.pod_target_xcconfig = {
    'DEFINES_MODULE' => 'YES',
    'EXCLUDED_ARCHS[sdk=iphonesimulator*]' => 'i386',
    'HEADER_SEARCH_PATHS' => '"${PODS_TARGET_SRCROOT}/../native" "${PODS_TARGET_SRCROOT}/../native/inc" "${PODS_TARGET_SRCROOT}/../native/bindings/c/include" "${PODS_TARGET_SRCROOT}/../native/bindings/c/src"',
    'CLANG_CXX_LANGUAGE_STANDARD' => 'c++11',
    'GCC_PREPROCESSOR_DEFINITIONS' => '$(inherited) FREESTICK_C_KEEP=1',
    # Only the C API (declared with default visibility) is exported; it is
    # kept even when the pod is linked statically (FREESTICK_C_KEEP).
    'GCC_SYMBOLS_PRIVATE_EXTERN' => 'YES',
    'CLANG_WARN_DOCUMENTATION_COMMENTS' => 'NO',
  }
  s.swift_version = '5.0'
end
