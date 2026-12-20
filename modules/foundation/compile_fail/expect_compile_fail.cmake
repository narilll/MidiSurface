# Usage: cmake -DBINARY_DIR= -DTARGET= -DCONFIG= -DEXPECT=<regex> -P expect_compile_fail.cmake
# Passes only when building TARGET fails and the compiler output matches EXPECT.
execute_process(COMMAND ${CMAKE_COMMAND} --build "${BINARY_DIR}" --config "${CONFIG}" --target "${TARGET}"
    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE out)
if(rc EQUAL 0)
    message(FATAL_ERROR "${TARGET} compiled but must not\n${out}")
endif()
if(NOT out MATCHES "${EXPECT}")
    message(FATAL_ERROR "${TARGET} failed for another reason than '${EXPECT}'\n${out}")
endif()
message(STATUS "${TARGET} failed to compile as expected")
