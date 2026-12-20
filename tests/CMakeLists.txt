add_subdirectory(smoke)
add_subdirectory(cmake)
add_subdirectory(architecture)
if(NOT MS_CORE_ONLY) # needs Homebrew llvm@22, which the GCC and MSVC core jobs do not have
    add_subdirectory(lint)
    add_subdirectory(ci)
    add_subdirectory(integration)
endif()
if(MS_COVERAGE)
    # Runs every module's own tests under profiling, so it does not depend on the order of other tests.
    add_test(NAME coverage_gate COMMAND ${PROJECT_SOURCE_DIR}/tools/coverage_report.sh --gate ${CMAKE_BINARY_DIR})
endif()
