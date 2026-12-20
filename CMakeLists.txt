cmake_minimum_required(VERSION 3.25)
project(MidiSurface LANGUAGES C CXX) # C: JUCE requires it

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(MS_CORE_ONLY "Pure modules only: skip JUCE, adapters, app and tools" OFF)
set(MS_SANITIZER "" CACHE STRING "Sanitizer: empty, address (ASan + UBSan) or thread")
set_property(CACHE MS_SANITIZER PROPERTY STRINGS "" address thread)
option(MS_COVERAGE "Instrument for source-based coverage" OFF)
option(MS_CLANG_TIDY "Run clang-tidy on own sources (wired by T-005)" OFF)

include(CTest) # declares BUILD_TESTING (default ON)

# Third-party code first, so T-005 can switch clang-tidy on after this block.
if(NOT MS_CORE_ONLY)
    add_subdirectory(external/JUCE)
endif()
if(BUILD_TESTING)
    add_subdirectory(external/Catch2)
    list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/Catch2/extras")
endif()

# Own code.
# tools/ is added here when it exists (T-007, T-008), unless MS_CORE_ONLY.
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
