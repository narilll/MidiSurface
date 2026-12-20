# cmake -DROOT=<repository> -P colour_literal_check.cmake
# DESIGN_SYSTEM.md P5, ARCHITECTURE.md §15.3: no literal colour under adapters/ui_juce/src; every
# colour comes from the resolved theme. Rejects
#   - a hexadecimal colour in a string literal ("#rgb", "#rgba", "#rrggbb", "#rrggbbaa"),
#   - a hexadecimal integer literal of 6 or 8 digits (0xRRGGBB, 0xAARRGGBB),
#   - a juce::Colour built from literals: a constructor, brace or variable form, or a factory
#     (fromRGB, fromHSV, fromString, ...), whose first argument or any later one is a number or a
#     string. Arguments that are expressions (theme.fill(i), r, g, b) pass.
# Comments are scanned too: do not write a colour literal in one.
set(dir "${ROOT}/adapters/ui_juce/src")
if(NOT IS_DIRECTORY "${dir}")
    message(STATUS "colour_literal_check: ${dir} does not exist yet, nothing to check")
    return()
endif()

file(GLOB_RECURSE files "${dir}/*.cpp" "${dir}/*.h" "${dir}/*.hpp" "${dir}/*.mm")
set(ws "[ \t\r\n]*")
set(colour "(^|[^A-Za-z0-9_])Colour(::from[A-Za-z]+|[ \t]+[A-Za-z_][A-Za-z0-9_]*)?${ws}[({]")
set(literal_arg "${colour}([^)};]*,)?${ws}[-+\"0-9.]")

set(found "")
function(report file content match kind)
    string(FIND "${content}" "${match}" pos)
    string(SUBSTRING "${content}" 0 ${pos} before)
    string(REGEX MATCHALL "\n" newlines "${before}")
    list(LENGTH newlines n)
    math(EXPR line "${n} + 1")
    file(RELATIVE_PATH rel "${ROOT}" "${file}")
    string(STRIP "${match}" shown)
    string(REGEX REPLACE "[\r\n]+" " " shown "${shown}")
    list(APPEND found "${rel}:${line}: ${kind}: ${shown}")
    set(found "${found}" PARENT_SCOPE)
endfunction()

foreach(file IN LISTS files)
    file(READ "${file}" content)
    string(REGEX MATCHALL "\"#[0-9A-Fa-f]+\"" hits "${content}")
    foreach(hit IN LISTS hits)
        string(LENGTH "${hit}" len)
        math(EXPR digits "${len} - 3")
        if(digits EQUAL 3 OR digits EQUAL 4 OR digits EQUAL 6 OR digits EQUAL 8)
            report("${file}" "${content}" "${hit}" "hex colour literal")
        endif()
    endforeach()
    string(REGEX MATCHALL "(^|[^A-Za-z0-9_])0[xX][0-9A-Fa-f]+" hits "${content}")
    foreach(hit IN LISTS hits)
        string(REGEX REPLACE "^[^0]*0[xX]" "" digits_str "${hit}")
        string(LENGTH "${digits_str}" digits)
        if(digits EQUAL 6 OR digits EQUAL 8)
            report("${file}" "${content}" "${hit}" "hex colour literal")
        endif()
    endforeach()
    string(REGEX MATCHALL "${literal_arg}" hits "${content}")
    foreach(hit IN LISTS hits)
        report("${file}" "${content}" "${hit}" "literal-built juce::Colour")
    endforeach()
endforeach()

if(found)
    string(REPLACE ";" "\n  " text "${found}")
    message(FATAL_ERROR "colour_literal_check: literal colours in adapters/ui_juce/src; use a "
                        "ResolvedTheme token (DESIGN_SYSTEM.md P5):\n  ${text}")
endif()
list(LENGTH files n)
message(STATUS "colour_literal_check: ${n} files, no literal colours")
