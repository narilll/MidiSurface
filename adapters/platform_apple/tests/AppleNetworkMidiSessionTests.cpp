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

// MIDI_SPEC.md §12.7: browse first, then the remembered address (or the service name).
TEST_CASE("platform_apple: auto-connect steps", "[unit][platform_apple]") {
    using ms::platform_apple::AutoConnect;
    using ms::platform_apple::autoConnectStep;
    using ms::platform_apple::RememberedPeer;
    const RememberedPeer mac{"Mac", "Mac", "192.168.0.10", 5004};
    CHECK(autoConnectStep(std::nullopt, true, false, true, true) == AutoConnect::nothing);
    CHECK(autoConnectStep(mac, false, false, true, true) == AutoConnect::nothing);  // session off
    CHECK(autoConnectStep(mac, true, true, true, true) == AutoConnect::nothing);    // connected
    CHECK(autoConnectStep(mac, true, false, true, false) == AutoConnect::service);
    CHECK(autoConnectStep(mac, true, false, false, false) == AutoConnect::wait);
    CHECK(autoConnectStep(mac, true, false, false, true) == AutoConnect::address);
    CHECK(autoConnectStep(RememberedPeer{"Mac", "Mac", "", 0}, true, false, false, true) ==
          AutoConnect::name);
}
