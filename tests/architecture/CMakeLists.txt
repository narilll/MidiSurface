# Architecture test (ARCHITECTURE.md §6.4): reads the manifest the module helper writes.
include(Catch)

add_executable(tests_architecture ArchitectureScan.cpp ArchitectureTests.cpp)
target_link_libraries(tests_architecture PRIVATE Catch2::Catch2WithMain)
target_compile_definitions(tests_architecture PRIVATE
    MS_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
    MS_MANIFEST="${PROJECT_BINARY_DIR}/ms_module_manifest.txt"
    MS_FIXTURES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
ms_apply_warnings(tests_architecture)
# The manifest is rewritten at every configure; re-run the test after one.
catch_discover_tests(tests_architecture TEST_PREFIX "architecture." ADD_TAGS_AS_LABELS EXTRA_ARGS ${MS_CATCH_EXTRA_ARGS})
