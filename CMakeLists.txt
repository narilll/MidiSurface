cmake_minimum_required(VERSION 3.25)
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
endif()
# tools/ is added here when it exists (T-007, T-008), unless MS_CORE_ONLY.
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
