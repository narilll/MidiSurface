# Shared setup of the fixture trees: what the root CMakeLists.txt does, minus the repository layout.
# Needs project() called and MS_REPO set. Matrix entries come from the fixture itself.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
include(CTest)
list(APPEND CMAKE_MODULE_PATH "${MS_REPO}/cmake")
if(BUILD_TESTING)
    add_subdirectory("${MS_REPO}/external/Catch2" catch2)
    list(APPEND CMAKE_MODULE_PATH "${MS_REPO}/external/Catch2/extras")
endif()
include(MsModule)
