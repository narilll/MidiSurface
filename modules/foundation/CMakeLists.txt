ms_add_module(NAME foundation)

if(BUILD_TESTING)
    # Compile-fail fixture: building it must fail because Result is [[nodiscard]] (T-003 AC2).
    # Outside tests/ so the helper's test glob does not pick it up; EXCLUDE_FROM_ALL so only the test builds it.
    add_library(ms_foundation_discarded_result OBJECT EXCLUDE_FROM_ALL compile_fail/discarded_result.cpp)
    target_link_libraries(ms_foundation_discarded_result PRIVATE ms_foundation)
    ms_apply_warnings(ms_foundation_discarded_result)
    add_test(NAME foundation.discarded_result
        COMMAND ${CMAKE_COMMAND}
            -DBINARY_DIR=${CMAKE_BINARY_DIR} -DTARGET=ms_foundation_discarded_result
            -DCONFIG=$<CONFIG> "-DEXPECT=nodiscard|unused-result|ignoring return value|C4834"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/expect_compile_fail.cmake)
    # the script runs a nested build of this tree: serialise it with other such tests under ctest -j
    set_tests_properties(foundation.discarded_result PROPERTIES LABELS "unit;foundation"
                         RESOURCE_LOCK ms_build_tree)

    # Compile-fail fixture: Id<A> must not be assignable from Id<B> (T-010 AC2).
    add_library(ms_foundation_id_conversion OBJECT EXCLUDE_FROM_ALL compile_fail/id_conversion.cpp)
    target_link_libraries(ms_foundation_id_conversion PRIVATE ms_foundation)
    ms_apply_warnings(ms_foundation_id_conversion)
    add_test(NAME foundation.id_conversion
        COMMAND ${CMAKE_COMMAND}
            -DBINARY_DIR=${CMAKE_BINARY_DIR} -DTARGET=ms_foundation_id_conversion
            -DCONFIG=$<CONFIG> "-DEXPECT=no viable overloaded '='|no match for .*operator=|C2679"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/expect_compile_fail.cmake)
    set_tests_properties(foundation.id_conversion PROPERTIES LABELS "unit;foundation"
                         RESOURCE_LOCK ms_build_tree)
endif()

if(BUILD_TESTING)
    # The counting allocator replaces the global operator new/delete. clang-tidy compares the
    # definitions with the standard library's declarations (readability-inconsistent-declaration-
    # parameter-name), whose parameter names are implementation-reserved; so this one file is not linted.
    set_source_files_properties(tests/doubles/CountingAllocator.cpp PROPERTIES SKIP_LINTING ON)
endif()
