# Static checks of ARCHITECTURE.md §15.3 and the fixtures that prove each can fail.
set(lint_dir ${CMAKE_CURRENT_SOURCE_DIR})
set(expect_fail ${CMAKE_COMMAND} -P ${lint_dir}/expect_fail.cmake)

# Real checks over the repository.
add_test(NAME format_check
    COMMAND ${CMAKE_COMMAND} -DROOT=${PROJECT_SOURCE_DIR} -DCLANG_FORMAT=${MS_CLANG_FORMAT}
            -P ${PROJECT_SOURCE_DIR}/tools/format_check.cmake)
add_test(NAME colour_literal_check
    COMMAND ${CMAKE_COMMAND} -DROOT=${PROJECT_SOURCE_DIR} -P ${PROJECT_SOURCE_DIR}/tools/colour_literal_check.cmake)

# Fixtures: each must be rejected for its own reason (expect_fail.cmake checks the message).
function(ms_lint_fixture name expect)
    add_test(NAME lint.${name}
        COMMAND ${CMAKE_COMMAND} "-DEXPECT=${expect}" -P ${lint_dir}/expect_fail.cmake -- ${ARGN})
endfunction()

ms_lint_fixture(format_violation "format_violation.cpp:[0-9]+:[0-9]+: error: code should be clang-formatted"
    ${MS_CLANG_FORMAT} --dry-run --Werror ${lint_dir}/fixtures/format_violation.cpp)
ms_lint_fixture(global_mutable "cppcoreguidelines-avoid-non-const-global-variables"
    ${MS_CLANG_TIDY_EXECUTABLE} --quiet ${lint_dir}/fixtures/global_mutable.cpp -- -std=c++20)

foreach(kind IN ITEMS hex_string hex_int juce_ctor juce_factory named grey cast_brace cast_static)
    ms_lint_fixture(colour_literal_${kind} "(hex colour literal|literal-built juce::Colour|named juce::Colours colour)"
        ${CMAKE_COMMAND} -DROOT=${lint_dir}/fixtures/colour_${kind} -P ${PROJECT_SOURCE_DIR}/tools/colour_literal_check.cmake)
endforeach()
add_test(NAME lint.colour_clean
    COMMAND ${CMAKE_COMMAND} -DROOT=${lint_dir}/fixtures/colour_clean -P ${PROJECT_SOURCE_DIR}/tools/colour_literal_check.cmake)
