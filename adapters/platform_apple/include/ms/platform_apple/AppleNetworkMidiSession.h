#pragma once

#include "ms/application/NetworkMidiSession.h"

#include <memory>

namespace ms::platform_apple {

// NetworkMidiSession over CoreMIDI's MIDINetworkSession.defaultSession (RTP-MIDI, REQ-CONN-003).
// Peers: the session's connections plus the `_apple-midi._udp` services Bonjour finds in `local.`
// while the session is enabled. `changed` is emitted on main (session and contact notifications,
// browser callbacks). Construct, use and destroy on main.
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

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ms::platform_apple
