include(Catch)

add_executable(tests_smoke toolchain_smoke_test.cpp)
target_link_libraries(tests_smoke PRIVATE Catch2::Catch2WithMain)
catch_discover_tests(tests_smoke TEST_PREFIX "smoke." PROPERTIES LABELS unit EXTRA_ARGS ${MS_CATCH_EXTRA_ARGS})
target_compile_options(tests_smoke PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/Zc:__cplusplus>)
