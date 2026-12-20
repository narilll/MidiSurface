# cmake -DROOT=<repository> -DCLANG_FORMAT=<path> -P format_check.cmake
# clang-format --dry-run --Werror over the project's own C++ and Objective-C++ sources
# (ARCHITECTURE.md §15.3). Third-party code (external/) and fixture trees, which contain
# deliberately wrong files, are not checked.
if(NOT CLANG_FORMAT)
    message(FATAL_ERROR "clang-format not found. Install it with 'brew install llvm@22'.")
endif()
set(files "")
foreach(dir IN ITEMS modules adapters app tools tests)
    file(GLOB_RECURSE found "${ROOT}/${dir}/*.cpp" "${ROOT}/${dir}/*.h" "${ROOT}/${dir}/*.hpp"
                            "${ROOT}/${dir}/*.ipp" "${ROOT}/${dir}/*.inl" "${ROOT}/${dir}/*.cc"
                            "${ROOT}/${dir}/*.cxx" "${ROOT}/${dir}/*.mm")
    list(APPEND files ${found})
endforeach()
list(FILTER files EXCLUDE REGEX "/fixtures/")
list(LENGTH files count)
if(count EQUAL 0)
    message(FATAL_ERROR "format_check found no sources under ${ROOT}")
endif()
execute_process(COMMAND "${CLANG_FORMAT}" --dry-run --Werror ${files}
                RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE out)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "format_check: ${count} files checked, not clang-formatted:\n${out}")
endif()
message(STATUS "format_check: ${count} files clang-formatted")
