# Fixture trees that configure (and sometimes build) tiny projects with the module helper.
# Each test is a script run (run_fixture.cmake) so the parent build stays unaffected.
function(ms_fixture_test name mode fixture expect)
    add_test(NAME cmake.${name}
        COMMAND ${CMAKE_COMMAND}
            -DMS_REPO=${PROJECT_SOURCE_DIR} -DNAME=${name} -DFIXTURE=${fixture} -DMODE=${mode}
            -DGENERATOR=${CMAKE_GENERATOR} -DMAKE=${CMAKE_MAKE_PROGRAM} -DCXX=${CMAKE_CXX_COMPILER}
            -DWORK=${CMAKE_CURRENT_BINARY_DIR}/work "-DEXPECT=${expect}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run_fixture.cmake)
endfunction()

ms_fixture_test(module_not_in_matrix configure_fails module_not_in_matrix "has no row in the dependency matrix")
ms_fixture_test(objcxx_in_pure_module configure_fails objcxx_in_pure_module "only for platform_apple")
ms_fixture_test(third_party_in_pure_module configure_fails third_party_in_pure_module
                "not in its matrix row")
ms_fixture_test(warning_is_error build_fails warning_is_error "\\[-Werror[,=]|C2220")
ms_fixture_test(manifest_written manifest manifest_written "")
ms_fixture_test(test_prefix test_prefix test_prefix "")
ms_fixture_test(no_tests_without_build_testing no_tests test_prefix "")
ms_fixture_test(link_outside_matrix configure_fails link_outside_matrix "not in its matrix row")
ms_fixture_test(unlisted_module_folder configure_fails unlisted_module_folder "modules/bogus")
ms_fixture_test(third_party_target_missing configure_fails third_party_target_missing "does not exist")
ms_fixture_test(third_party_is_private build_ok third_party_is_private "")
if(APPLE)
    ms_fixture_test(objcxx_platform_apple build_ok objcxx_platform_apple "")
endif()
ms_fixture_test(apple_frameworks_refused configure_fails apple_frameworks_refused "not in its matrix row")
if(APPLE)
    ms_fixture_test(apple_frameworks_allowed build_ok apple_frameworks_allowed "")
    ms_fixture_test(juce_in_adapter build_ok juce_in_adapter "")
endif()
