#pragma once

#include "ms/foundation/Clock.h"
#include "ms/foundation/Result.h"
#include "ms/foundation/SpscQueue.h"
#include "ms/foundation/TimePoint.h"
#include "ms/routing/MidiPorts.h"

#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace ms::midi_host {

// One queued outgoing message; no SysEx bindings exist and an NRPN is at most 12 bytes.
struct Packet {
    std::uint8_t size = 0;
    std::array<std::uint8_t, 16> bytes{};
};

// The four routing ports over the AUv3 host MIDI bus (design §2). The source is the host MIDI out,
// the destination's handler is fed from the host MIDI in. `send` runs on main and queues; the
// render thread calls pushIncoming and pullOutgoing once per block.
class HostMidiBackend final : public routing::EndpointDirectory,
                              public routing::MidiSender,
                              public routing::MidiReceiver,
                              public routing::VirtualEndpointHost {
public:
    static constexpr std::size_t kMaxPacketBytes = 16;  // == Packet::bytes
    static constexpr std::size_t kQueueCapacity = 1024;
    static constexpr std::chrono::milliseconds kStaleAfter{100};

    // `clock` outlives the backend; it times the stale-pull guard.
    explicit HostMidiBackend(const foundation::Clock& clock);
    ~HostMidiBackend() override = default;
    HostMidiBackend(const HostMidiBackend&) = delete;
    HostMidiBackend& operator=(const HostMidiBackend&) = delete;
    HostMidiBackend(HostMidiBackend&&) = delete;
    HostMidiBackend& operator=(HostMidiBackend&&) = delete;

    // EndpointDirectory: the plugin has no system endpoints.
    [[nodiscard]] std::vector<routing::EndpointInfo> list() const override { return {}; }
    void setListener(routing::EndpointListener* /*listener*/) override {}

    // MidiSender
    [[nodiscard]] foundation::Result<routing::OutputHandle>
    open(const routing::EndpointRef& endpoint) override;
    void close(routing::OutputHandle /*handle*/) noexcept override {}
    // Failed: more than 16 bytes, queue full, or the host has not pulled for 100 ms.
    [[nodiscard]] routing::SendStatus send(routing::OutputHandle handle,
                                           std::span<const std::uint8_t> bytes) noexcept override;

    // MidiReceiver: nothing to open; close waits until no callback runs.
    [[nodiscard]] foundation::Result<routing::InputHandle>
    open(const routing::EndpointRef& endpoint, routing::RawMidiHandler& handler) override;
    void close(routing::InputHandle handle) noexcept override;

    // VirtualEndpointHost
    [[nodiscard]] foundation::Result<routing::OutputHandle>
    createSource(std::string_view name) override;
    [[nodiscard]] foundation::Result<routing::InputHandle>
    createDestination(std::string_view name, routing::RawMidiHandler& handler) override;

    // Render side: noexcept, no allocation, no lock.
    // Hands `bytes` to the destination's handler, if one is open.
    void pushIncoming(std::span<const std::uint8_t> bytes, foundation::TimePoint when) noexcept {
        busy_.fetch_add(1);
        if (routing::RawMidiHandler* h = handler_.load(); h != nullptr) {
            h->bytesReceived(bytes, when);
        }
        busy_.fetch_sub(1);
    }

    // Calls emit(std::span<const std::uint8_t>) for at most `max` queued packets, oldest first.
    template <class Emit>
    void pullOutgoing(Emit&& emit, std::size_t max) noexcept {
        lastPull_.store(clock_.now().nanoseconds(), std::memory_order_relaxed);
        for (std::size_t i = 0; i < max; ++i) {
            const auto p = queue_.tryPop();
            if (!p) {
                return;
            }
            emit(std::span<const std::uint8_t>{p->bytes.data(), p->size});
        }
    }

private:
    static constexpr std::uint32_t kSourceId = 1;
    static constexpr std::uint32_t kDestinationId = 1;

    const foundation::Clock& clock_;
    foundation::SpscQueue<Packet, kQueueCapacity> queue_;
    std::atomic<std::int64_t> lastPull_;
    std::atomic<bool> sourceOpen_{false};
    std::atomic<routing::RawMidiHandler*> handler_{nullptr};
    std::atomic<int> busy_{0};
};

}  // namespace ms::midi_host
