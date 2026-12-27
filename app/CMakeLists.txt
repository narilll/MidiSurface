# Composition root and the GUI application target (ARCHITECTURE.md §5.19, §15.0).
# JUCE comes once, from the static library ms_juce (§6.3); this folder compiles none of its modules.

# The one place of the bundle identifier. FINAL once released: AltStore identifies the app by it
# (owner decision 2026-12-27). Overridable for a personal device build (the ios-device preset passes
# $env{MS_BUNDLE_ID}; empty means the default).
set(MS_BUNDLE_ID "io.github.narilll.midisurface" CACHE STRING "Bundle identifier of the MidiSurface app")
if(MS_BUNDLE_ID STREQUAL "")
    set(MS_BUNDLE_ID "io.github.narilll.midisurface" CACHE STRING "Bundle identifier of the MidiSurface app" FORCE)
endif()
set(MS_APP_VERSION "0.1.0")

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
# App Group shared with the AUv3 plugin (iOS only, design auv3-design.md §1): the id derives from the bundle id.
set(MS_APP_GROUP_ARGS "")
if(IOS)
    set(MS_APP_GROUP_ID "group.${MS_BUNDLE_ID}")
    set(MS_APP_GROUP_ARGS APP_GROUPS_ENABLED TRUE APP_GROUP_IDS "${MS_APP_GROUP_ID}")
endif()
juce_add_gui_app(MidiSurface
    ${MS_APP_GROUP_ARGS}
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

# AUv3 MIDI-processor plugin embedded in the app (design auv3-design.md §1). iOS only; the JUCE Standalone
# wrapper is not used, the gui app above stays the container. The plug-in classes are part of
# ms_app (src/plugin, so macOS tests build them); app/plugin/ holds the entry point only.
if(IOS)
    target_compile_definitions(MidiSurface PRIVATE MS_APP_GROUP_ID="${MS_APP_GROUP_ID}")
    juce_add_plugin(MidiSurfacePlugin
        FORMATS AUv3
        PRODUCT_NAME "MidiSurface" PLUGIN_NAME "MidiSurface" COMPANY_NAME "MidiSurface"
        BUNDLE_ID "${MS_BUNDLE_ID}"
        VERSION ${MS_APP_VERSION}
        PLUGIN_MANUFACTURER_CODE Msrf PLUGIN_CODE Mscr # fixed forever: AUM sessions store them
        IS_MIDI_EFFECT TRUE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT TRUE
        AU_MAIN_TYPE kAudioUnitType_MIDIProcessor
        APP_GROUPS_ENABLED TRUE APP_GROUP_IDS "${MS_APP_GROUP_ID}")
    target_sources(MidiSurfacePlugin PRIVATE plugin/PluginMain.cpp)  # createPluginFilter() only
    target_include_directories(MidiSurfacePlugin PRIVATE src)
    target_compile_definitions(MidiSurfacePlugin PRIVATE MS_APP_GROUP_ID="${MS_APP_GROUP_ID}")
    target_link_libraries(MidiSurfacePlugin PRIVATE ms_app)  # PluginRoot, PluginProcessor, PluginEditor
    add_dependencies(MidiSurface MidiSurfacePlugin_AUv3)
    set_target_properties(MidiSurface PROPERTIES XCODE_EMBED_APP_EXTENSIONS MidiSurfacePlugin_AUv3)
endif()
