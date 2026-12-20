add_subdirectory(smoke)
add_subdirectory(cmake)
add_subdirectory(architecture)
if(NOT MS_CORE_ONLY) # needs Homebrew llvm@22, which the GCC and MSVC core jobs do not have
    add_subdirectory(lint)
endif()
