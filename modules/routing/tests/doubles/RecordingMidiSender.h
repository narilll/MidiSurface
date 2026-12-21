#pragma once

#include "ms/routing/MidiPorts.h"

#include <cstdint>
#include <string>
#include <vector>

namespace ms::routing {

// Test double: records what was opened, closed and sent. Handles start at 1.
class RecordingMidiSender final : public MidiSender {
public:
    struct Sent {
        OutputHandle handle;
        std::vector<std::uint8_t> bytes;
    };

    [[nodiscard]] foundation::Result<OutputHandle> open(const EndpointRef& endpoint) override {
        if (failOpen) {
            return foundation::Error{foundation::ErrorCategory::io, "fake.open_failed", "", "", {}};
        }
        opened.push_back(endpoint);
        return OutputHandle{next_++};
    }
    void close(OutputHandle handle) noexcept override { closed.push_back(handle); }
    [[nodiscard]] SendStatus send(OutputHandle handle,
                                  std::span<const std::uint8_t> bytes) noexcept override {
        sent.push_back({handle, {bytes.begin(), bytes.end()}});
        return status;
    }

    std::vector<EndpointRef> opened;
    std::vector<OutputHandle> closed;
    std::vector<Sent> sent;
    SendStatus status = SendStatus::ok;
    bool failOpen = false;

private:
    std::uint32_t next_ = 1;
};

}  // namespace ms::routing
