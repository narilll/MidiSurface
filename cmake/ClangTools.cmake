# clang-format and clang-tidy of ARCHITECTURE.md §15.3 and §15.4. Both come from Homebrew llvm@22:
# the Xcode command-line tools ship no clang-tidy, and one source keeps formatting identical
# locally and in CI. Homebrew's keg is searched first (it is not on the PATH), then the PATH.
include_guard(GLOBAL)

set(_ms_llvm_hints /opt/homebrew/opt/llvm@22/bin /usr/local/opt/llvm@22/bin)
find_program(MS_CLANG_FORMAT NAMES clang-format HINTS ${_ms_llvm_hints})
find_program(MS_CLANG_TIDY_EXECUTABLE NAMES clang-tidy HINTS ${_ms_llvm_hints})

# ms_enable_clang_tidy(): call after the third-party directories are added, before the project's
# own, so that CMAKE_CXX_CLANG_TIDY initialises the property of own C++ targets only. Objective-C++
# sources (.mm) are OBJCXX and are not covered by CMAKE_CXX_CLANG_TIDY.
function(ms_enable_clang_tidy)
    if(NOT MS_CLANG_TIDY)
        return()
    endif()
    if(NOT MS_CLANG_TIDY_EXECUTABLE)
        message(FATAL_ERROR "MS_CLANG_TIDY=ON but clang-tidy was not found. Install it with "
                            "'brew install llvm@22' (searched /opt/homebrew/opt/llvm@22/bin, "
                            "/usr/local/opt/llvm@22/bin and the PATH).")
    endif()
    # Homebrew's clang-tidy defaults to the newest SDK it knows (MacOSX27.sdk on a macOS 27 host),
    # which the installed toolchain may lack, so every TU fails on missing system headers. Hand it
    # the SDK the compiler uses: CMAKE_OSX_SYSROOT if set, else the active toolchain's.
    set(_ms_sdk "${CMAKE_OSX_SYSROOT}")
    if(APPLE AND NOT _ms_sdk)
        execute_process(COMMAND xcrun --show-sdk-path OUTPUT_VARIABLE _ms_sdk
                        OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    endif()
    set(_ms_tidy_cmd "${MS_CLANG_TIDY_EXECUTABLE}")
    if(_ms_sdk AND IS_DIRECTORY "${_ms_sdk}")
        list(APPEND _ms_tidy_cmd "--extra-arg=-isysroot${_ms_sdk}")
    endif()
    set(CMAKE_CXX_CLANG_TIDY "${_ms_tidy_cmd}" PARENT_SCOPE)
endfunction()
