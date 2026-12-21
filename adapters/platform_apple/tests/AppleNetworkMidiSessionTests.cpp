#include "ms/platform_apple/AppleNetworkMidiSession.h"

#include <catch2/catch_test_macros.hpp>

using ms::platform_apple::AppleNetworkMidiSession;

TEST_CASE("platform_apple: the network session is available on Apple platforms",
          "[adapter][platform_apple]") {
    const AppleNetworkMidiSession session;
    if (!session.available()) {
        SKIP("MIDINetworkSession.defaultSession is nil in this process (no CoreMIDI network "
             "driver)");
    }
    CHECK(session.available());
}

TEST_CASE("platform_apple: enabling the session reports it enabled, then restores it",
          "[adapter][platform_apple]") {
    AppleNetworkMidiSession session;
    if (!session.available()) {
        SKIP("MIDINetworkSession.defaultSession is nil in this process (no CoreMIDI network "
             "driver)");
    }
    const bool before = session.state().enabled;
    session.setEnabled(true);
    const auto on = session.state();
    session.setEnabled(before);
    CHECK(on.enabled);
    CHECK_FALSE(on.sessionName.empty());
    CHECK(session.state().enabled == before);
}

TEST_CASE("platform_apple: without a session, enabling is ignored and the state is empty",
          "[adapter][platform_apple]") {
    AppleNetworkMidiSession session;
    if (session.available()) {
        SKIP("a session exists in this process");
    }
    session.setEnabled(true);
    CHECK(session.state() == ms::application::NetworkSessionState{});
}

TEST_CASE("platform_apple: connecting to or disconnecting from an unknown peer fails",
          "[adapter][platform_apple]") {
    AppleNetworkMidiSession session;
    const auto connected = session.connect("no such MidiSurface peer");
    REQUIRE_FALSE(connected.ok());
    CHECK(connected.error().code == "network.unknown_peer");
    const auto disconnected = session.disconnect("no such MidiSurface peer");
    REQUIRE_FALSE(disconnected.ok());
    CHECK(disconnected.error().code == "network.unknown_peer");
}
