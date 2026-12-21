#pragma once

#include "ms/foundation/Result.h"
#include "ms/routing/MidiPorts.h"

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace ms::midi_juce {

// The four routing ports over JUCE MIDI (juce::MidiInput, juce::MidiOutput,
// MidiDeviceListConnection, createNewDevice for virtual ports) in one object, so handles from the
// virtual host work with the sender and receiver (WP-01). Threads as the ports say; construct and
// destroy on main with the JUCE message manager running.
class JuceMidiBackend final : public routing::EndpointDirectory,
                              public routing::MidiSender,
                              public routing::MidiReceiver,
                              public routing::VirtualEndpointHost {
public:
    JuceMidiBackend();
    ~JuceMidiBackend() override;
    JuceMidiBackend(const JuceMidiBackend&) = delete;
    JuceMidiBackend& operator=(const JuceMidiBackend&) = delete;
    JuceMidiBackend(JuceMidiBackend&&) = delete;
    JuceMidiBackend& operator=(JuceMidiBackend&&) = delete;

    // EndpointDirectory
    [[nodiscard]] std::vector<routing::EndpointInfo> list() const override;
    void setListener(routing::EndpointListener* listener) override;

    // MidiSender (MidiReceiver's open/close are overloads on InputHandle)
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

}  // namespace ms::midi_juce
