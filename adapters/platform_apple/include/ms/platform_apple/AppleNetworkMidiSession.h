#pragma once

#include "ms/application/NetworkMidiSession.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace ms::platform_apple {

// The last peer the session was connected to (MIDI_SPEC.md §12.7), kept in the user defaults.
struct RememberedPeer {
    std::string name;     // MIDINetworkHost name
    std::string service;  // its Bonjour service name ("" when unknown: the name)
    std::string address;  // host address as last seen; "" when unknown
    std::uint32_t port = 0;
};

// What auto-connect does next (pure, MIDI_SPEC.md §12.7): nothing (no peer, session off, or
// already connected), wait for the browse, connect through the browsed service, or after the
// fallback delay through the remembered address (or the service name when no address is known).
enum class AutoConnect : std::uint8_t { nothing, wait, service, address, name };
[[nodiscard]] AutoConnect autoConnectStep(const std::optional<RememberedPeer>& peer, bool enabled,
                                          bool connected, bool browsed, bool fallbackDue);

// NetworkMidiSession over CoreMIDI's MIDINetworkSession.defaultSession (RTP-MIDI, REQ-CONN-003).
// Peers: the session's connections plus the `_apple-midi._udp` services Bonjour finds in `local.`
// while the session is enabled. `changed` is emitted on main (session and contact notifications,
// browser callbacks). Construct, use and destroy on main. Auto-connect and dead-path recovery of
// MIDI_SPEC.md §12.7 run inside; acceptsEveryone / acceptEveryone use the network driver's
// `apple.midirtp.session` property on macOS (PLATFORM_SUPPORT.md §3.2 field notes).
class AppleNetworkMidiSession final : public application::NetworkMidiSession {
public:
    AppleNetworkMidiSession();
    ~AppleNetworkMidiSession() override;
    AppleNetworkMidiSession(const AppleNetworkMidiSession&) = delete;
    AppleNetworkMidiSession& operator=(const AppleNetworkMidiSession&) = delete;
    AppleNetworkMidiSession(AppleNetworkMidiSession&&) = delete;
    AppleNetworkMidiSession& operator=(AppleNetworkMidiSession&&) = delete;

    [[nodiscard]] bool available() const override;
    void setEnabled(bool on) override;
    [[nodiscard]] application::NetworkSessionState state() const override;
    [[nodiscard]] foundation::Result<void> connect(std::string_view peer) override;
    [[nodiscard]] foundation::Result<void> disconnect(std::string_view peer) override;
    [[nodiscard]] std::optional<bool> acceptsEveryone() const override;
    [[nodiscard]] foundation::Result<void> acceptEveryone() override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ms::platform_apple
