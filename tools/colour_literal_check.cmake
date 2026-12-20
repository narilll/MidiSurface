# cmake -DROOT=<repository> -P colour_literal_check.cmake
# DESIGN_SYSTEM.md P5, ARCHITECTURE.md §15.3: no literal colour under adapters/ui_juce/src; every
# colour comes from the resolved theme. Rejects
#   - a hexadecimal colour in a string literal ("#rgb", "#rgba", "#rrggbb", "#rrggbbaa"),
#   - a hexadecimal integer literal of 6 or 8 digits (0xRRGGBB, 0xAARRGGBB),
#   - a named JUCE colour (juce::Colours::red, ...),
#   - a juce::Colour built from literals: a constructor, brace form or factory (fromRGB,
#     greyLevel, fromString, ...) with a number or string anywhere in its arguments up to the
#     semicolon, also behind a cast or brace; digits inside [...] do not count (theme.track[0]).
#     A variable form with parentheses is checked on its first arguments only.
# Comments are scanned too: do not write a colour literal in one.
# ponytail: a text scan with known gaps: digit separators, 7-digit hex, decimal ARGB, raw and
# concatenated strings, fromString(variable), a Colour alias, a name on the line after "Colour",
# and "return {255, 0, 0};". Upgrade path: a clang-tidy matcher on juce::Colour constructors.
set(dir "${ROOT}/adapters/ui_juce/src")
if(NOT IS_DIRECTORY "${dir}")
    message(STATUS "colour_literal_check: ${dir} does not exist yet, nothing to check")
    return()
endif()

file(GLOB_RECURSE files "${dir}/*.cpp" "${dir}/*.h" "${dir}/*.hpp" "${dir}/*.ipp" "${dir}/*.inl" "${dir}/*.cc" "${dir}/*.cxx" "${dir}/*.mm")
set(ws "[ \t\r\n]*")
set(colour_calls
    "(^|[^A-Za-z0-9_])Colour(::[a-z][A-Za-z]*)?${ws}[({]"
    "(^|[^A-Za-z0-9_])Colour[ \t]+[A-Za-z_][A-Za-z0-9_]*${ws}[{]")
set(colour_var_paren "(^|[^A-Za-z0-9_])Colour[ \t]+[A-Za-z_][A-Za-z0-9_]*${ws}[(]")
set(literal_arg "${colour_var_paren}([^)};]*,)?${ws}[-+\"0-9.]")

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
    string(REGEX MATCHALL "(^|[^A-Za-z0-9_])Colours::[A-Za-z]+" hits "${content}")
    foreach(hit IN LISTS hits)
        report("${file}" "${content}" "${hit}" "named juce::Colours colour")
    endforeach()
    foreach(call IN LISTS colour_calls)
        string(REGEX MATCHALL "${call}[^;]*" hits "${content}")
        foreach(hit IN LISTS hits)
            string(REGEX REPLACE "\\[[^]]*\\]" "" args "${hit}")
            if(args MATCHES "[^A-Za-z0-9_](\\.?[0-9]|\")")
                report("${file}" "${content}" "${hit}" "literal-built juce::Colour")
            endif()
        endforeach()
    endforeach()
endforeach()

list(REMOVE_DUPLICATES found)
if(found)
    string(REPLACE ";" "\n  " text "${found}")
    message(FATAL_ERROR "colour_literal_check: literal colours in adapters/ui_juce/src; use a "
                        "ResolvedTheme token (DESIGN_SYSTEM.md P5):\n  ${text}")
endif()
list(LENGTH files n)
message(STATUS "colour_literal_check: ${n} files, no literal colours")
