# Usage: cmake -DMS_REPO= -DNAME= -DFIXTURE_CASE= -DGENERATOR= -DMAKE= -DCXX= -DWORK= -DEXPECT=<regex>
#              -DOUTCOME=<passes|fails> [-DVARIANT=<dir under variants/>] -P run_coverage_fixture.cmake
# Builds the undercovered fixture with MS_COVERAGE=ON and runs the coverage gate on it. A "fails"
# fixture must be rejected, and for the reason in EXPECT, so it cannot fail for another one.
set(bin "${WORK}/${NAME}")
file(REMOVE_RECURSE "${bin}")

function(run rc out)
    execute_process(COMMAND ${ARGN} RESULT_VARIABLE r OUTPUT_VARIABLE o ERROR_VARIABLE o)
    set(${rc} "${r}" PARENT_SCOPE)
    set(${out} "${o}" PARENT_SCOPE)
endfunction()

run(rc out ${CMAKE_COMMAND} -S "${MS_REPO}/tests/cmake/fixtures/undercovered" -B "${bin}" -G "${GENERATOR}"
    -DCMAKE_MAKE_PROGRAM=${MAKE} -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER=${CXX} -DMS_REPO=${MS_REPO}
    -DBUILD_TESTING=ON -DMS_COVERAGE=ON -DFIXTURE_CASE=${FIXTURE_CASE} -DFIXTURE_VARIANT=${VARIANT})
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "configure failed\n${out}")
endif()
run(rc out ${CMAKE_COMMAND} --build "${bin}")
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "build failed\n${out}")
endif()

run(rc out "${MS_REPO}/tools/coverage_report.sh" --gate "${bin}")
if(OUTCOME STREQUAL "passes")
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "gate failed but must pass\n--- output ---\n${out}")
    endif()
else()
    if(rc EQUAL 0)
        message(FATAL_ERROR "gate passed but must fail\n--- output ---\n${out}")
    endif()
endif()
if(NOT out MATCHES "${EXPECT}")
    message(FATAL_ERROR "gate output does not match '${EXPECT}'\n--- output ---\n${out}")
endif()
