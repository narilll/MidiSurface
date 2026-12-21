# Composition root and the GUI application target (ARCHITECTURE.md §5.19, §15.0).
# JUCE comes once, from the static library ms_juce (§6.3); this folder compiles none of its modules.

# The one place of the bundle identifier. PROVISIONAL: the owner confirms it before gate G1
# (PLATFORM_SUPPORT.md §2). Overridable for a personal device build (the ios-device preset passes
# $env{MS_BUNDLE_ID}; empty means the default).
set(MS_BUNDLE_ID "org.midisurface.app" CACHE STRING "Bundle identifier of the MidiSurface app")
if(MS_BUNDLE_ID STREQUAL "")
    set(MS_BUNDLE_ID "org.midisurface.app" CACHE STRING "Bundle identifier of the MidiSurface app" FORCE)
endif()
set(MS_APP_VERSION "0.0.1")

# The bundled typefaces (ADR-20, SIL OFL 1.1; licences beside them): BinaryData target ms_fonts,
# header <MsFonts.h>, linked privately by `app` (matrix row). Generated code: no clang-tidy.
juce_add_binary_data(ms_fonts HEADER_NAME MsFonts.h NAMESPACE MsFonts SOURCES
    resources/fonts/BarlowSemiCondensed-Medium.ttf
    resources/fonts/BarlowSemiCondensed-SemiBold.ttf
    resources/fonts/JetBrainsMono-Medium.ttf
    resources/fonts/JetBrainsMono-Bold.ttf)
set_target_properties(ms_fonts PROPERTIES CXX_CLANG_TIDY "" POSITION_INDEPENDENT_CODE ON)

# The composition root as the matrix module `app` (library ms_app); the executable only adds `main`.
# JUCE comes through ms_juce (matrix row); nothing here compiles a JUCE module.
ms_add_module(NAME app)

# App icon (owner's pick, option B "Faders"): iOS masks the corners itself and wants a full-bleed
# opaque square; macOS shows the file as drawn, so it gets the rounded tile. Sources: resources/*.svg.
if(IOS)
    set(MS_APP_ICON "${CMAKE_CURRENT_SOURCE_DIR}/resources/AppIcon-ios.png")
else()
    set(MS_APP_ICON "${CMAKE_CURRENT_SOURCE_DIR}/resources/AppIcon-macos.png")
endif()
juce_add_gui_app(MidiSurface
    ICON_BIG "${MS_APP_ICON}"
    PRODUCT_NAME "MidiSurface"
    VERSION ${MS_APP_VERSION}
    BUNDLE_ID "${MS_BUNDLE_ID}"
    BACKGROUND_AUDIO_ENABLED TRUE  # JUCE publishes virtual MIDI ports on iOS only with it
    # iOS (T-046, REQ-PERF-001, REQ-LAYOUT-003): every orientation on iPad and iPhone; the status
    # bar hidden in every mode (fast track: not only in Performance).
    STATUS_BAR_HIDDEN TRUE
    IPAD_SCREEN_ORIENTATIONS UIInterfaceOrientationPortrait UIInterfaceOrientationPortraitUpsideDown
                             UIInterfaceOrientationLandscapeLeft UIInterfaceOrientationLandscapeRight
    IPHONE_SCREEN_ORIENTATIONS UIInterfaceOrientationPortrait UIInterfaceOrientationPortraitUpsideDown
                               UIInterfaceOrientationLandscapeLeft UIInterfaceOrientationLandscapeRight
    # Bluetooth LE MIDI pairing (REQ-CONN-004) and the network MIDI session (REQ-CONN-003).
    BLUETOOTH_PERMISSION_ENABLED TRUE
    BLUETOOTH_PERMISSION_TEXT "MidiSurface uses Bluetooth to connect to Bluetooth MIDI devices."
    LOCAL_NETWORK_PERMISSION_ENABLED TRUE
    LOCAL_NETWORK_PERMISSION_TEXT "MidiSurface uses the local network for network MIDI sessions."
    FILE_SHARING_ENABLED TRUE
    PLIST_TO_MERGE "<plist><dict><key>NSBonjourServices</key><array><string>_apple-midi._udp</string></array><key>LSSupportsOpeningDocumentsInPlace</key><true/></dict></plist>")
    # FILE_SHARING_ENABLED + LSSupportsOpeningDocumentsInPlace make the Files app list
    # "On My iPad > MidiSurface" (the whole Documents/MidiSurface tree, owner decision 2026-12-21).
    # No DOCUMENT_BROWSER_ENABLED: the app has no document-based UI.
target_sources(MidiSurface PRIVATE main/Main.cpp main/MidiSurfaceApplication.cpp)
target_include_directories(MidiSurface PRIVATE main)
target_compile_definitions(MidiSurface PRIVATE MS_APP_VERSION="${MS_APP_VERSION}")
target_link_libraries(MidiSurface PRIVATE ms_app)
ms_apply_warnings(MidiSurface)
ms_apply_sanitizer(MidiSurface PRIVATE)
