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
    # Homebrew's clang-tidy finds the SDK's system headers itself, also for AppleClang commands.
    set(CMAKE_CXX_CLANG_TIDY "${MS_CLANG_TIDY_EXECUTABLE}" PARENT_SCOPE)
endfunction()
