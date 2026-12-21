# Composition root and the GUI application target (ARCHITECTURE.md §5.19, §15.0).
# JUCE comes once, from the static library ms_juce (§6.3); this folder compiles none of its modules.

# The one place of the bundle identifier. PROVISIONAL: the owner confirms it before gate G1
# (PLATFORM_SUPPORT.md §2).
set(MS_BUNDLE_ID "org.midisurface.app")
set(MS_APP_VERSION "0.0.1")

# The composition root as the matrix module `app` (library ms_app); the executable only adds `main`.
# JUCE comes through ms_juce (matrix row); nothing here compiles a JUCE module.
ms_add_module(NAME app)

juce_add_gui_app(MidiSurface
    PRODUCT_NAME "MidiSurface"
    VERSION ${MS_APP_VERSION}
    BUNDLE_ID "${MS_BUNDLE_ID}"
    BACKGROUND_AUDIO_ENABLED TRUE  # JUCE publishes virtual MIDI ports on iOS only with it
    # iOS: iPad in every orientation (iPhone follows later); no capabilities or usage texts yet (E-05)
    IPAD_SCREEN_ORIENTATIONS UIInterfaceOrientationPortrait UIInterfaceOrientationPortraitUpsideDown
                             UIInterfaceOrientationLandscapeLeft UIInterfaceOrientationLandscapeRight)
target_sources(MidiSurface PRIVATE main/Main.cpp main/MidiSurfaceApplication.cpp)
target_include_directories(MidiSurface PRIVATE main)
target_compile_definitions(MidiSurface PRIVATE MS_APP_VERSION="${MS_APP_VERSION}")
target_link_libraries(MidiSurface PRIVATE ms_app)
ms_apply_warnings(MidiSurface)
ms_apply_sanitizer(MidiSurface PRIVATE)
