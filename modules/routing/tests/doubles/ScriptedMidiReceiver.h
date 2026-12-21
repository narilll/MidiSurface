#pragma once

#include "ms/foundation/TimePoint.h"
#include "ms/routing/MidiPorts.h"

#include <cstdint>
#include <map>
#include <span>
#include <vector>

namespace ms::routing {

// Test double: bytes arrive when the test calls deliver(). Handles start at 1.
class ScriptedMidiReceiver final : public MidiReceiver {
public:
    [[nodiscard]] foundation::Result<InputHandle> open(const EndpointRef& endpoint,
                                                       RawMidiHandler& handler) override {
        if (failOpen) {
            return foundation::Error{foundation::ErrorCategory::io, "fake.open_failed", "", "", {}};
        }
        opened.push_back(endpoint);
        const InputHandle handle{next_++};
        handlers_.emplace(handle.id, &handler);
        return handle;
    }
    void close(InputHandle handle) noexcept override {
        closed.push_back(handle);
        handlers_.erase(handle.id);
    }

    // The handler of the open input, as the backend's MIDI thread would call it.
    void deliver(InputHandle handle, std::span<const std::uint8_t> bytes) {
        handlers_.at(handle.id)->bytesReceived(bytes, foundation::TimePoint{});
    }
    [[nodiscard]] bool isOpen(InputHandle handle) const { return handlers_.contains(handle.id); }

    std::vector<EndpointRef> opened;
    std::vector<InputHandle> closed;
    bool failOpen = false;

private:
    std::map<std::uint32_t, RawMidiHandler*> handlers_;
    std::uint32_t next_ = 1;
};

}  // namespace ms::routing
