# Integration tests (ARCHITECTURE.md §15.6). They link the composition-root library, so they need JUCE
# and are skipped with MS_CORE_ONLY (the parent adds this folder only then).
include(Catch)

add_executable(tests_integration CompositionRootTest.cpp FastPathTest.cpp PersistenceTest.cpp
               PluginProcessorTest.cpp)
target_link_libraries(tests_integration PRIVATE ms_app ms_foundation_doubles ms_routing_doubles
                      ms_control_engine_doubles ms_storage_doubles ms_application_doubles Catch2::Catch2WithMain)
target_include_directories(tests_integration PRIVATE ${CMAKE_SOURCE_DIR}/app/src)  # the plug-in classes are internal to ms_app
ms_apply_warnings(tests_integration)
ms_apply_sanitizer(tests_integration PRIVATE)
catch_discover_tests(tests_integration TEST_PREFIX "integration." ADD_TAGS_AS_LABELS
    EXTRA_ARGS ${MS_CATCH_EXTRA_ARGS})
