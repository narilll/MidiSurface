# Integration tests (ARCHITECTURE.md §15.6). They link the composition-root library, so they need JUCE
# and are skipped with MS_CORE_ONLY (the parent adds this folder only then).
include(Catch)

add_executable(tests_integration CompositionRootTest.cpp)
target_link_libraries(tests_integration PRIVATE ms_app_root Catch2::Catch2WithMain)
ms_apply_warnings(tests_integration)
ms_apply_sanitizer(tests_integration PRIVATE)
catch_discover_tests(tests_integration TEST_PREFIX "integration." ADD_TAGS_AS_LABELS
    EXTRA_ARGS ${MS_CATCH_EXTRA_ARGS})
