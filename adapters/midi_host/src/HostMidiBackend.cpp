#include "ms/midi_host/HostMidiBackend.h"

#include <algorithm>
#include <string>
#include <thread>
#include <utility>

namespace ms::midi_host {

namespace {

foundation::Error unsupported(std::string code, std::string message) {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, std::move(code), std::move(message), "", {}};
}

}  // namespace

HostMidiBackend::HostMidiBackend(const foundation::Clock& clock)
    : clock_(clock), lastPull_(clock.now().nanoseconds()) {}

foundation::Result<routing::OutputHandle> HostMidiBackend::open(const routing::EndpointRef&) {
    return unsupported("midi_host.no_endpoints", "the host bus has no system endpoints to open");
}

foundation::Result<routing::InputHandle> HostMidiBackend::open(const routing::EndpointRef&,
                                                               routing::RawMidiHandler&) {
    return unsupported("midi_host.no_endpoints", "the host bus has no system endpoints to open");
}

foundation::Result<routing::OutputHandle> HostMidiBackend::createSource(std::string_view) {
    sourceOpen_.store(true);
    return routing::OutputHandle{kSourceId};
}

foundation::Result<routing::InputHandle>
HostMidiBackend::createDestination(std::string_view, routing::RawMidiHandler& handler) {
    routing::RawMidiHandler* expected = nullptr;
    if (!handler_.compare_exchange_strong(expected, &handler)) {
        return unsupported("midi_host.destination_exists", "the host bus has one destination");
    }
    return routing::InputHandle{kDestinationId};
}

void HostMidiBackend::close(routing::InputHandle handle) noexcept {
    if (handle.id != kDestinationId) {
        return;
    }
    handler_.store(nullptr);  // seq_cst, paired with busy_ in pushIncoming
    // ponytail: spin-wait; the render callback is short, so this is at most one block.
    while (busy_.load() != 0) {
        std::this_thread::yield();
    }
}

routing::SendStatus HostMidiBackend::send(routing::OutputHandle handle,
                                          std::span<const std::uint8_t> bytes) noexcept {
    if (handle.id != kSourceId || !sourceOpen_.load()) {
        return routing::SendStatus::failed;
    }
    if (bytes.size() > kMaxPacketBytes) {
        return routing::SendStatus::failed;
    }
    const auto sincePull =
        clock_.now() - foundation::TimePoint{lastPull_.load(std::memory_order_relaxed)};
    if (sincePull > kStaleAfter) {
        return routing::SendStatus::failed;
    }
    if (bytes.empty()) {
        return routing::SendStatus::ok;
    }
    Packet p;
    p.size = static_cast<std::uint8_t>(bytes.size());
    std::copy(bytes.begin(), bytes.end(), p.bytes.begin());
    return queue_.tryPush(p) ? routing::SendStatus::ok : routing::SendStatus::failed;
}

}  // namespace ms::midi_host
