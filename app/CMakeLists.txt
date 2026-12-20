# Composition root and the GUI application target (ARCHITECTURE.md §5.19, §15.0).
# JUCE comes once, from the static library ms_juce (§6.3); this folder compiles none of its modules.

# The one place of the bundle identifier. PROVISIONAL: the owner confirms it before gate G1
# (PLATFORM_SUPPORT.md §2).
set(MS_BUNDLE_ID "org.midisurface.app")
set(MS_APP_VERSION "0.0.1")

# Everything of the app except `main`, so that tests_integration can link it. Not an ms_add_module
# module: the executable and this library are the composition layer and own no tests/ folder.
add_library(ms_app_root STATIC src/CompositionRoot.cpp)
target_include_directories(ms_app_root PUBLIC include PRIVATE src)
target_compile_features(ms_app_root PUBLIC cxx_std_20)
target_link_libraries(ms_app_root PUBLIC ms_juce)
ms_apply_warnings(ms_app_root)
ms_apply_sanitizer(ms_app_root PUBLIC)

juce_add_gui_app(MidiSurface
    PRODUCT_NAME "MidiSurface"
    VERSION ${MS_APP_VERSION}
    BUNDLE_ID "${MS_BUNDLE_ID}"
    # iOS: iPad in every orientation (iPhone follows later); no capabilities or usage texts yet (E-05)
    IPAD_SCREEN_ORIENTATIONS UIInterfaceOrientationPortrait UIInterfaceOrientationPortraitUpsideDown
                             UIInterfaceOrientationLandscapeLeft UIInterfaceOrientationLandscapeRight)
target_sources(MidiSurface PRIVATE src/Main.cpp src/MidiSurfaceApplication.cpp)
target_include_directories(MidiSurface PRIVATE src)
target_compile_definitions(MidiSurface PRIVATE MS_APP_VERSION="${MS_APP_VERSION}")
target_link_libraries(MidiSurface PRIVATE ms_app_root)
ms_apply_warnings(MidiSurface)
ms_apply_sanitizer(MidiSurface PRIVATE)
