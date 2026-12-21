#pragma once

#include "ms/foundation/Result.h"
#include "ms/routing/MidiPorts.h"

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace ms::platform_apple {

// The four routing ports straight over CoreMIDI, used on Apple platforms instead of
// midi_juce::JuceMidiBackend: JUCE 9 drops every endpoint of a multi-group UMP device from its
// MidiInput/MidiOutput lists, and the network session's endpoints are such a device. Lists every
// CoreMIDI source and destination; identifiers are the endpoints' kMIDIPropertyUniqueID in decimal
// (as JUCE reported them), names their display names. Threads as the ports say; construct, use and
// destroy on main.
class CoreMidiBackend final : public routing::EndpointDirectory,
                              public routing::MidiSender,
                              public routing::MidiReceiver,
                              public routing::VirtualEndpointHost {
public:
    CoreMidiBackend();
    ~CoreMidiBackend() override;
    CoreMidiBackend(const CoreMidiBackend&) = delete;
    CoreMidiBackend& operator=(const CoreMidiBackend&) = delete;
    CoreMidiBackend(CoreMidiBackend&&) = delete;
    CoreMidiBackend& operator=(CoreMidiBackend&&) = delete;

    // EndpointDirectory
    [[nodiscard]] std::vector<routing::EndpointInfo> list() const override;
    void setListener(routing::EndpointListener* listener) override;

    // MidiSender
    [[nodiscard]] foundation::Result<routing::OutputHandle>
    open(const routing::EndpointRef& endpoint) override;
    void close(routing::OutputHandle handle) noexcept override;
    [[nodiscard]] routing::SendStatus send(routing::OutputHandle handle,
                                           std::span<const std::uint8_t> bytes) noexcept override;

    // MidiReceiver
    [[nodiscard]] foundation::Result<routing::InputHandle>
    open(const routing::EndpointRef& endpoint, routing::RawMidiHandler& handler) override;
    void close(routing::InputHandle handle) noexcept override;

    // VirtualEndpointHost
    [[nodiscard]] foundation::Result<routing::OutputHandle>
    createSource(std::string_view name) override;
    [[nodiscard]] foundation::Result<routing::InputHandle>
    createDestination(std::string_view name, routing::RawMidiHandler& handler) override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ms::platform_apple
