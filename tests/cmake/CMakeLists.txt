# Fixture trees that configure (and sometimes build) tiny projects with the module helper.
# Each test is a script run (run_fixture.cmake) so the parent build stays unaffected.
function(ms_fixture_test name mode fixture expect) # optional fifth argument: MS_SANITIZER
    add_test(NAME cmake.${name}
        COMMAND ${CMAKE_COMMAND}
            -DMS_REPO=${PROJECT_SOURCE_DIR} -DNAME=${name} -DFIXTURE=${fixture} -DMODE=${mode}
            -DGENERATOR=${CMAKE_GENERATOR} -DMAKE=${CMAKE_MAKE_PROGRAM} -DCXX=${CMAKE_CXX_COMPILER}
            -DWORK=${CMAKE_CURRENT_BINARY_DIR}/work "-DEXPECT=${expect}" "-DSANITIZER=${ARGV4}"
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
    # Sanitizer builds (TESTING.md section 3.8): a finding must fail the program.
    ms_fixture_test(ubsan_overflow_fails run_fails ubsan_overflow "signed integer overflow" address)
    ms_fixture_test(tsan_struct_race_fails run_fails tsan_struct_race "ThreadSanitizer: data race" thread)
endif()

# Coverage gate (T-006): each fixture must be judged for its own reason.
function(ms_coverage_fixture name case outcome expect) # optional fifth argument: variant directory
    add_test(NAME cmake.coverage_gate_${name}
        COMMAND ${CMAKE_COMMAND}
            -DMS_REPO=${PROJECT_SOURCE_DIR} -DNAME=coverage_${name} -DFIXTURE_CASE=${case} -DOUTCOME=${outcome} "-DVARIANT=${ARGV4}"
            -DGENERATOR=${CMAKE_GENERATOR} -DMAKE=${CMAKE_MAKE_PROGRAM} -DCXX=${CMAKE_CXX_COMPILER}
            -DWORK=${CMAKE_CURRENT_BINARY_DIR}/work "-DEXPECT=${expect}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run_coverage_fixture.cmake)
endfunction()
if(APPLE)
    ms_coverage_fixture(well_covered 0 passes "fixture +domain .*PASS")
    ms_coverage_fixture(lines_below 1 fails "fixture +domain .*FAIL lines")
    ms_coverage_fixture(branches_below 2 fails "fixture +domain .*FAIL branches")
    ms_coverage_fixture(no_data 3 fails "fixture +domain .*FAIL no coverage data")
    ms_coverage_fixture(excluded_region 4 passes "fixture +domain +100.0% +n/a +PASS")
    ms_coverage_fixture(assert_sides 6 passes "fixture +domain +100.0% +100.0% +PASS")
    ms_coverage_fixture(assert_next_to_if 7 fails "fixture +domain .*FAIL branches below 80 %")
    ms_coverage_fixture(folded_sides 8 passes "fixture +domain +100.0% +100.0% +PASS")
    ms_coverage_fixture(folded_next_to_untested 9 fails "fixture +domain +100.0% +75.0% +FAIL branches below 80 %")
    ms_coverage_fixture(folded_in_one_instantiation 10 fails "fixture +domain +100.0% +75.0% +FAIL branches below 80 %")
    ms_coverage_fixture(unused_file 0 fails "fixture +domain +[0-9.]+% +[0-9.]+% +FAIL lines below 90 %" unused_file)
    ms_coverage_fixture(assert_in_comment 0 fails "fixture +domain .*FAIL branches below 80 %" comment_assert)
    ms_coverage_fixture(assert_in_string 0 fails "fixture +domain .*FAIL branches below 80 %" string_assert)
    ms_coverage_fixture(assert_digit_separator 0 fails "fixture +domain .*FAIL branches below 80 %" digit_separator)
    ms_coverage_fixture(assert_one_line 0 fails "fixture +domain .*FAIL branches below 80 %" one_line)
    ms_coverage_fixture(assert_unbalanced 0 fails "fixture\\.cpp:[0-9]+: assert\\( without its closing parenthesis" unbalanced)
    ms_coverage_fixture(adapter_only 0 fails "fixture +adapter +100.0% +50.0% +not gated.*manifest lists no pure module" adapter)
    ms_coverage_fixture(composition_untested 0 passes "fixture +domain .*PASS.*shell +composition +- +- +not gated \\(FAIL no coverage data" composition)
    ms_coverage_fixture(no_instrumented_line 0 fails "fixture +domain +- +- +FAIL no coverage data \\(no instrumented line" no_lines)
    ms_coverage_fixture(marker_without_reason 5 fails "fixture\\.cpp:[0-9]+: coverage-exclude needs a reason")
endif()
