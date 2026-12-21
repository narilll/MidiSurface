# MS_SANITIZER ("", address, thread) as compile and link options. address: a finding aborts
# (-fno-sanitize-recover=all). thread: -O1, so that the compiler emits small copies as loads and stores,
# which ThreadSanitizer reports (an 8-byte struct copy at -O0 is not). On macOS (AppleClang 21,
# LLVM 22, -O1 to -O3) a racy memcpy or memmove range was never reported; whether a struct copy
# becomes a memcpy depends on type and context, so no test may rely on either outcome:
# TESTING.md section 3.8 and section 9 rule 6. SCOPE is PUBLIC for a
# library others link (the flags must reach the final executable) and PRIVATE otherwise.
function(ms_apply_sanitizer target scope)
    if(NOT MS_SANITIZER)
        return()
    endif()
    if(NOT MS_SANITIZER STREQUAL "address" AND NOT MS_SANITIZER STREQUAL "thread")
        message(FATAL_ERROR "MS_SANITIZER must be empty, address or thread, not '${MS_SANITIZER}'")
    endif()
    if(MSVC)
        if(MS_SANITIZER STREQUAL "address")
            target_compile_options(${target} ${scope} /fsanitize=address)
        else()
            message(FATAL_ERROR "MS_SANITIZER=thread is not available with MSVC")
        endif()
        return()
    endif()
    if(MS_SANITIZER STREQUAL "address")
        set(flags -fsanitize=address,undefined -fno-sanitize-recover=all)
        set(extra "")
    else()
        set(flags -fsanitize=thread)
        set(extra -O1)
    endif()
    target_compile_options(${target} ${scope} ${flags} ${extra} -fno-omit-frame-pointer)
    target_link_options(${target} ${scope} ${flags})
endfunction()
