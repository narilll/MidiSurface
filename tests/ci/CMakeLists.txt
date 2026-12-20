# Local check of the CI workflow files (T-007): they cannot run here, so tools/check_workflows.rb
# parses them and checks presets, paths, the job list of ARCHITECTURE.md §15.7 and the commands each
# job must run. tests/ci/mutate.rb damages a copy of the real ci.yml in one way per case; the checker
# must reject each for that case's own reason (CTest names ci.mutation_*).
find_program(MS_RUBY ruby)
if(MS_RUBY)
    add_test(NAME ci.workflows
        COMMAND ${MS_RUBY} ${PROJECT_SOURCE_DIR}/tools/check_workflows.rb ${PROJECT_SOURCE_DIR}
                ${PROJECT_SOURCE_DIR}/.github/workflows)
    execute_process(COMMAND ${MS_RUBY} ${CMAKE_CURRENT_SOURCE_DIR}/mutate.rb --list
        OUTPUT_VARIABLE mutation_cases OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
    string(REPLACE "\n" ";" mutation_cases "${mutation_cases}")
    foreach(case IN LISTS mutation_cases)
        add_test(NAME ci.mutation_${case}
            COMMAND ${MS_RUBY} ${CMAKE_CURRENT_SOURCE_DIR}/mutate.rb ${PROJECT_SOURCE_DIR} ${case})
    endforeach()
else()
    message(STATUS "ruby not found: ci.workflows tests not registered")
endif()
