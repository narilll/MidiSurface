# Local check of the CI workflow files (T-007): they cannot run here, so tools/check_workflows.rb
# parses them and checks presets, paths and the job list of ARCHITECTURE.md §15.7.
find_program(MS_RUBY ruby)
if(MS_RUBY)
    set(ci_dir ${CMAKE_CURRENT_SOURCE_DIR})
    add_test(NAME ci.workflows
        COMMAND ${MS_RUBY} ${PROJECT_SOURCE_DIR}/tools/check_workflows.rb ${PROJECT_SOURCE_DIR}
                ${PROJECT_SOURCE_DIR}/.github/workflows)
    add_test(NAME ci.workflows_bad_preset
        COMMAND ${CMAKE_COMMAND} "-DEXPECT=preset 'core-linux-clang' does not exist" -P
                ${PROJECT_SOURCE_DIR}/tests/lint/expect_fail.cmake --
                ${MS_RUBY} ${PROJECT_SOURCE_DIR}/tools/check_workflows.rb ${PROJECT_SOURCE_DIR}
                ${ci_dir}/fixtures/bad_preset)
else()
    message(STATUS "ruby not found: ci.workflows tests not registered")
endif()
