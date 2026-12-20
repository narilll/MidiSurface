cmake_minimum_required(VERSION 3.25)
project(fixture LANGUAGES CXX)
include(${MS_REPO}/tests/cmake/fixture_prelude.cmake)
# FIXTURE_CASE: 0 well covered, 1 untested lines, 2 untested branch side, 3 built without coverage flags
# (no data), 6 only assert failure sides untested, 7 the same plus an untested if next to them, 4 untested branch side inside a coverage-exclude region, 5 the same with a marker without reason
set(FIXTURE_CASE 0 CACHE STRING "which coverage situation to build")
add_compile_definitions(FIXTURE_CASE=${FIXTURE_CASE})
ms_matrix_entry(fixture LAYER domain DEPENDS "")
if(FIXTURE_CASE EQUAL 3)
    set(MS_COVERAGE OFF) # shadows the cache entry the helper reads
endif()
if(FIXTURE_CASE EQUAL 4)
    add_subdirectory(excluded)
elseif(FIXTURE_CASE EQUAL 5)
    add_subdirectory(bad_marker)
else()
    add_subdirectory(module)
endif()
