ms_add_module(NAME foundation)

if(BUILD_TESTING)
    # Compile-fail fixture: building it must fail because Result is [[nodiscard]] (T-003 AC2).
    # Outside tests/ so the helper's test glob does not pick it up; EXCLUDE_FROM_ALL so only the test builds it.
    add_library(ms_foundation_discarded_result OBJECT EXCLUDE_FROM_ALL compile_fail/discarded_result.cpp)
    target_link_libraries(ms_foundation_discarded_result PRIVATE ms_foundation)
    ms_apply_warnings(ms_foundation_discarded_result)
    add_test(NAME discarded_result
        COMMAND ${CMAKE_COMMAND}
            -DBINARY_DIR=${CMAKE_BINARY_DIR} -DTARGET=ms_foundation_discarded_result
            -DCONFIG=$<CONFIG> "-DEXPECT=nodiscard|unused-result|ignoring return value|C4834"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/expect_compile_fail.cmake)
    set_tests_properties(discarded_result PROPERTIES LABELS "unit;foundation")
endif()
