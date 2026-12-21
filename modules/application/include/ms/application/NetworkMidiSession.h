#pragma once

#include "ms/foundation/Result.h"
#include "ms/foundation/Signal.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ms::application {

struct NetworkPeer {
    std::string name;
    bool connected = false;
    friend bool operator==(const NetworkPeer&, const NetworkPeer&) = default;
};

struct NetworkSessionState {
    bool enabled = false;
    std::string sessionName;
    std::vector<NetworkPeer> peers;  // connected and discovered
    friend bool operator==(const NetworkSessionState&, const NetworkSessionState&) = default;
};

// The platform's network MIDI session (port, T-041). Thread: main; `changed` is emitted on main.
class NetworkMidiSession {
public:
    NetworkMidiSession() = default;
    NetworkMidiSession(const NetworkMidiSession&) = delete;
    NetworkMidiSession& operator=(const NetworkMidiSession&) = delete;
    NetworkMidiSession(NetworkMidiSession&&) = delete;
    NetworkMidiSession& operator=(NetworkMidiSession&&) = delete;
    virtual ~NetworkMidiSession() = default;

    [[nodiscard]] virtual bool available() const = 0;
    virtual void setEnabled(bool on) = 0;
    [[nodiscard]] virtual NetworkSessionState state() const = 0;
    [[nodiscard]] virtual foundation::Result<void> connect(std::string_view peer) = 0;
    [[nodiscard]] virtual foundation::Result<void> disconnect(std::string_view peer) = 0;

    // UX-CONN-11 (macOS): whether other computers may connect to this computer's session (on,
    // "who may connect" anyone); nullopt where the platform offers no such setting.
    [[nodiscard]] virtual std::optional<bool> acceptsEveryone() const { return std::nullopt; }
    // Turns the session on and lets anyone connect; only on the user's request (C-02).
    [[nodiscard]] virtual foundation::Result<void> acceptEveryone() {
        return foundation::Error{foundation::ErrorCategory::unsupported,
                                 "network.unavailable",
                                 "this platform has no such setting",
                                 "",
                                 {}};
    }

    foundation::Signal<> changed;  // enabled, peers or connections changed
};

// Platforms without a network session.
class UnavailableNetworkMidiSession final : public NetworkMidiSession {
public:
    [[nodiscard]] bool available() const override { return false; }
    void setEnabled(bool /*on*/) override {}
    [[nodiscard]] NetworkSessionState state() const override { return {}; }
    [[nodiscard]] foundation::Result<void> connect(std::string_view /*peer*/) override {
        return unavailable();
    }
    [[nodiscard]] foundation::Result<void> disconnect(std::string_view /*peer*/) override {
        return unavailable();
    }

private:
    static foundation::Error unavailable() {
        return foundation::Error{foundation::ErrorCategory::unsupported,
                                 "network.unavailable",
                                 "no network MIDI session on this platform",
                                 "",
                                 {}};
    }
};

}  // namespace ms::application
