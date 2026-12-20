# Fixture trees that configure (and sometimes build) tiny projects with the module helper.
# Each test is a script run (run_fixture.cmake) so the parent build stays unaffected.
function(ms_fixture_test name mode fixture expect)
    add_test(NAME cmake.${name}
        COMMAND ${CMAKE_COMMAND}
            -DMS_REPO=${PROJECT_SOURCE_DIR} -DNAME=${name} -DFIXTURE=${fixture} -DMODE=${mode}
            -DGENERATOR=${CMAKE_GENERATOR} -DCXX=${CMAKE_CXX_COMPILER}
            -DWORK=${CMAKE_CURRENT_BINARY_DIR}/work "-DEXPECT=${expect}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run_fixture.cmake)
endfunction()

ms_fixture_test(module_not_in_matrix configure_fails module_not_in_matrix "has no row in the dependency matrix")
ms_fixture_test(objcxx_in_pure_module configure_fails objcxx_in_pure_module "cannot use OBJCXX")
ms_fixture_test(third_party_in_pure_module configure_fails third_party_in_pure_module
                "is not a third-party library")
ms_fixture_test(warning_is_error build_fails warning_is_error "Wconversion")
ms_fixture_test(manifest_written manifest manifest_written "")
ms_fixture_test(test_prefix test_prefix test_prefix "")
ms_fixture_test(no_tests_without_build_testing no_tests test_prefix "")
