#pragma once

#include "ms/foundation/Result.h"
#include "ms/foundation/Signal.h"
#include "ms/midi/MidiEvent.h"
#include "ms/routing/MidiPorts.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace ms::routing {

enum class PortStatus : std::uint8_t { unmapped, connected, missing };

// The "All devices" choice (MIDI_SPEC.md §12.6): every listed endpoint of the direction except
// the app's own virtual ones. `*` is never a system identifier.
[[nodiscard]] inline EndpointRef allDevices() { return {"*", "All devices"}; }
[[nodiscard]] inline bool isAllDevices(const EndpointRef& e) { return e.identifier == "*"; }

// One selected input and one selected output plus the app's own virtual source and destination
// (fast track: no PortMap of logical ports). Inbound bytes are decoded on the midi-input thread
// into an SpscQueue per open input and drained on main (WP-01). Every operation: Thread: main.
class Router final : public EndpointListener {
public:
    // Registers itself as the directory's listener. The ports outlive the Router.
    Router(EndpointDirectory& directory, MidiSender& sender, MidiReceiver& receiver,
           VirtualEndpointHost& host);
    ~Router() override;
    Router(const Router&) = delete;
    Router& operator=(const Router&) = delete;
    Router(Router&&) = delete;
    Router& operator=(Router&&) = delete;

    // Creates the virtual source and destination named `name`.
    [[nodiscard]] foundation::Result<void> openVirtualPorts(std::string_view name);
    // The virtual source and destination are open (other apps can reach the app).
    [[nodiscard]] bool virtualPortsOpen() const;
    // Every listed endpoint; the app's own virtual ones are flagged `ownVirtual`. Selecting one
    // opens nothing: the app always receives from its destination and sends to its source.
    [[nodiscard]] std::vector<EndpointInfo> endpoints() const;

    // nullopt = none. Selecting an endpoint that is not present records it as missing.
    // allDevices() opens every listed endpoint of the direction but the own ones; connected while
    // at least one is open.
    [[nodiscard]] foundation::Result<void> selectInput(std::optional<EndpointRef> endpoint);
    [[nodiscard]] foundation::Result<void> selectOutput(std::optional<EndpointRef> endpoint);
    [[nodiscard]] std::optional<EndpointRef> selectedInput() const;
    [[nodiscard]] std::optional<EndpointRef> selectedOutput() const;
    [[nodiscard]] PortStatus inputStatus() const;
    [[nodiscard]] PortStatus outputStatus() const;
    // +1 each time the selected output becomes connected, by select or by reconnect (R2-02); the
    // facade resets the engine's sent state when it changes. An input does not count: resetting
    // note states on an input change would leave held notes without their note off.
    [[nodiscard]] std::uint32_t connectionEpoch() const;

    // Encodes with Midi1Codec and sends to the selected output(s) and the virtual source.
    void send(const midi::MidiEvent& event) noexcept;
    // Messages sent while the output was connected / received while the input was connected,
    // since construction (activity indicators, UX-CONN-03).
    [[nodiscard]] std::uint64_t sentCount() const;
    [[nodiscard]] std::uint64_t receivedCount() const;
    // Calls `visit` for every event received since the last drain, in arrival order (selected
    // input, then virtual destination); SysEx, Active Sensing and Reset are dropped;
    // Clock/Start/Continue/Stop are delivered but not counted in `receivedCount`. Returns the count
    // visited.
    std::size_t drainInbound(const std::function<void(const midi::MidiEvent&)>& visit);

    // Reconciles the selections (by identifier, then by name), then emits `changed`.
    void endpointsChanged() override;

    // Observers connect to the signal itself.

    // NOLINTNEXTLINE(cppcoreguidelines-non-private-member-variables-in-classes,misc-non-private-member-variables-in-classes)
    foundation::Signal<> changed;  // endpoints or a status changed

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ms::routing
