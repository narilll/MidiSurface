#pragma once

#include "ms/application/NetworkMidiSession.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace ms::application {

// Test double: available; `current` is the state (peers settable); setEnabled is recorded and
// sets current.enabled; connect/disconnect flip a known peer (unknown: error). Each change emits
// `changed`.
class FakeNetworkMidiSession final : public NetworkMidiSession {
public:
    NetworkSessionState current{false, "MidiSurface", {}};
    std::vector<bool> enabledCalls;

    [[nodiscard]] bool available() const override { return true; }
    void setEnabled(bool on) override {
        enabledCalls.push_back(on);
        current.enabled = on;
        changed.emit();
    }
    [[nodiscard]] NetworkSessionState state() const override { return current; }
    [[nodiscard]] foundation::Result<void> connect(std::string_view peer) override {
        return setConnected(peer, true);
    }
    [[nodiscard]] foundation::Result<void> disconnect(std::string_view peer) override {
        return setConnected(peer, false);
    }

private:
    foundation::Result<void> setConnected(std::string_view peer, bool on) {
        const auto it = std::find_if(current.peers.begin(), current.peers.end(),
                                     [&](const NetworkPeer& p) { return p.name == peer; });
        if (it == current.peers.end()) {
            return foundation::Error{
                foundation::ErrorCategory::midi, "fake.unknown_peer", std::string{peer}, "", {}};
        }
        it->connected = on;
        changed.emit();
        return {};
    }
};

}  // namespace ms::application
