# JUCE is built once, into the static library ms_juce, without the project's warning flags
# (ARCHITECTURE.md §6.3). The adapters name ms_juce as THIRD_PARTY in the matrix.
# Include after add_subdirectory(external/JUCE ... SYSTEM), never with MS_CORE_ONLY.
include("${CMAKE_CURRENT_LIST_DIR}/Sanitizers.cmake")

# JUCE modules the project uses. A midi_juce, ui_juce or app task that needs another adds it here.
if(NOT DEFINED MS_JUCE_MODULES)
    set(MS_JUCE_MODULES juce_core juce_events juce_audio_basics juce_audio_devices
                        juce_graphics juce_gui_basics juce_audio_utils)
endif()

file(WRITE "${CMAKE_BINARY_DIR}/ms_juce_empty.cpp" "// JUCE module sources arrive through the linked modules\n")
add_library(ms_juce STATIC EXCLUDE_FROM_ALL "${CMAKE_BINARY_DIR}/ms_juce_empty.cpp")
foreach(module IN LISTS MS_JUCE_MODULES)
    target_link_libraries(ms_juce PRIVATE juce::${module}) # JUCE: modules must be linked PRIVATE
endforeach()
# JUCE's documented pattern for a static library that links JUCE modules.
target_include_directories(ms_juce SYSTEM INTERFACE "$<TARGET_PROPERTY:ms_juce,INCLUDE_DIRECTORIES>")
target_compile_definitions(ms_juce INTERFACE "$<TARGET_PROPERTY:ms_juce,COMPILE_DEFINITIONS>")
ms_apply_sanitizer(ms_juce PUBLIC)
