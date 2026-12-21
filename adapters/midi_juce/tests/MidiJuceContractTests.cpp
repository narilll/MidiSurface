#include "ms/midi_juce/JuceMidiBackend.h"

#include <catch2/catch_test_macros.hpp>

#include <type_traits>

using namespace ms::midi_juce;

TEST_CASE("contract: midi_juce header compiles", "[unit][midi_juce]") {
    STATIC_REQUIRE(std::is_base_of_v<ms::routing::EndpointDirectory, JuceMidiBackend>);
    STATIC_REQUIRE(std::is_base_of_v<ms::routing::VirtualEndpointHost, JuceMidiBackend>);
    STATIC_REQUIRE(!std::is_abstract_v<JuceMidiBackend>);
}
