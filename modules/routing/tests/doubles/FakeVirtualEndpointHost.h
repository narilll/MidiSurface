#pragma once

#include "ms/foundation/TimePoint.h"
#include "ms/routing/MidiPorts.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace ms::routing {

// Test double: creates one source and one destination. Its handles start at 100000, so they never
// collide with those of RecordingMidiSender and ScriptedMidiReceiver.
class FakeVirtualEndpointHost final : public VirtualEndpointHost {
public:
    [[nodiscard]] foundation::Result<OutputHandle> createSource(std::string_view name) override {
        if (fail) {
            return foundation::Error{
                foundation::ErrorCategory::io, "fake.create_failed", "", "", {}};
        }
        sourceName = std::string(name);
        return source;
    }
    [[nodiscard]] foundation::Result<InputHandle>
    createDestination(std::string_view name, RawMidiHandler& handler) override {
        if (fail) {
            return foundation::Error{
                foundation::ErrorCategory::io, "fake.create_failed", "", "", {}};
        }
        destinationName = std::string(name);
        handler_ = &handler;
        return destination;
    }

    // A client sends to the app's virtual destination.
    void deliver(std::span<const std::uint8_t> bytes) {
        handler_->bytesReceived(bytes, foundation::TimePoint{});
    }

    OutputHandle source{100000};
    InputHandle destination{100001};
    std::string sourceName;
    std::string destinationName;
    bool fail = false;

private:
    RawMidiHandler* handler_ = nullptr;
};

}  // namespace ms::routing
