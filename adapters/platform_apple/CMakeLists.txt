# Apple APIs JUCE does not cover (ARCHITECTURE.md §5.17). Apple hosts only; elsewhere the composition
# root uses application::UnavailableNetworkMidiSession.
if(APPLE)
    ms_add_module(NAME platform_apple OBJCXX ON)
    target_compile_options(ms_platform_apple PRIVATE $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)
    target_link_libraries(ms_platform_apple PRIVATE "-framework CoreMIDI" "-framework Foundation"
                                                    "-framework Network")
    if(IOS)
        target_link_libraries(ms_platform_apple PRIVATE "-framework UIKit")
    endif()
endif()
