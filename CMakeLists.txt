cmake_minimum_required(VERSION 3.25)
# Minimum OS versions (ADR-19, provisional until G2). Before project(): it fixes the compiler flags.
# CMAKE_SYSTEM_NAME comes from the iOS presets; the variable also sets the iOS minimum.
if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
        set(CMAKE_OSX_DEPLOYMENT_TARGET "16.0" CACHE STRING "Minimum iOS/iPadOS version" FORCE)
    else()
        set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS version" FORCE)
    endif()
endif()

project(MidiSurface LANGUAGES C CXX) # C: JUCE requires it

if(APPLE)
    enable_language(OBJC OBJCXX) # file scope, for platform_apple (ARCHITECTURE.md §6.3)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(MS_CORE_ONLY "Pure modules only: skip JUCE, adapters, app and tools" OFF)
set(MS_SANITIZER "" CACHE STRING "Sanitizer: empty, address (ASan + UBSan) or thread")
set_property(CACHE MS_SANITIZER PROPERTY STRINGS "" address thread)
option(MS_COVERAGE "Instrument for source-based coverage" OFF)
option(MS_CLANG_TIDY "Run clang-tidy on own sources" OFF)

set(MS_EXPECT_COMPILER_ID "" CACHE STRING "Compiler family the preset needs (CMAKE_CXX_COMPILER_ID), empty: any")
if(MS_EXPECT_COMPILER_ID AND NOT CMAKE_CXX_COMPILER_ID STREQUAL MS_EXPECT_COMPILER_ID)
    message(FATAL_ERROR "This preset expects a ${MS_EXPECT_COMPILER_ID} compiler, but the C++ compiler "
        "${CMAKE_CXX_COMPILER} is ${CMAKE_CXX_COMPILER_ID}")
endif()
set(MS_TEST_SEED "" CACHE STRING "Catch2 rng seed for every test (CI: the run number), empty: Catch2 default")
set(MS_CATCH_EXTRA_ARGS "")
if(NOT MS_TEST_SEED STREQUAL "")
    set(MS_CATCH_EXTRA_ARGS "--rng-seed ${MS_TEST_SEED}") # one string: Catch.cmake quotes the list; it appends "--order decl" itself
endif()

include(CTest) # declares BUILD_TESTING (default ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(MsModule)
include(ModuleMatrix)
include(ClangTools)

# Third-party code first, so clang-tidy can be switched on after this block.
if(NOT MS_CORE_ONLY)
    add_subdirectory(external/JUCE juce SYSTEM)
    include(MsJuce)
endif()
# nlohmann/json: header-only, linked PRIVATE by storage only (matrix row, ADR-05).
add_subdirectory(external/nlohmann_json nlohmann_json SYSTEM)
if(BUILD_TESTING)
    add_subdirectory(external/Catch2)
    list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/Catch2/extras")
endif()

# clang-tidy runs on own sources only: it is switched on after the third-party block.
ms_enable_clang_tidy()

# Own code. Modules are added in matrix order; absent folders are skipped.
ms_add_modules_from(modules domain application_logic presentation)
if(NOT MS_CORE_ONLY)
    ms_add_modules_from(adapters adapter)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/app/CMakeLists.txt")
        add_subdirectory(app)
    endif()
else()
    # midi_host is a pure adapter (no JUCE, no OS headers): core-only presets build it too.
    add_subdirectory(adapters/midi_host)
endif()
# tools/ is added here when it exists (T-007, T-008), unless MS_CORE_ONLY.
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
