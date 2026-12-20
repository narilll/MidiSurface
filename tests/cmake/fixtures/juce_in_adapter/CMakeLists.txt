cmake_minimum_required(VERSION 3.25)
project(fixture LANGUAGES C CXX)
include(${MS_REPO}/tests/cmake/fixture_prelude.cmake)
add_subdirectory("${MS_REPO}/external/JUCE" juce SYSTEM)
set(MS_JUCE_MODULES juce_core) # one module keeps the build short
include(${MS_REPO}/cmake/MsJuce.cmake)
ms_matrix_entry(midi_juce LAYER adapter DEPENDS "" THIRD_PARTY ms_juce)
ms_add_module(NAME midi_juce)
