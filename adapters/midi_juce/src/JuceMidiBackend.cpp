#include "ms/midi_juce/JuceMidiBackend.h"

// ponytail: contract stub, WP-01 replaces it

namespace ms::midi_juce {

namespace {
foundation::Error stub() {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "", "", {}};
}
}  // namespace

struct JuceMidiBackend::Impl {};

JuceMidiBackend::JuceMidiBackend() : impl_(std::make_unique<Impl>()) {}

JuceMidiBackend::~JuceMidiBackend() = default;

std::vector<routing::EndpointInfo> JuceMidiBackend::list() const { return {}; }

void JuceMidiBackend::setListener(routing::EndpointListener* /*listener*/) {}

foundation::Result<routing::OutputHandle>
JuceMidiBackend::open(const routing::EndpointRef& /*endpoint*/) {
    return stub();
}

void JuceMidiBackend::close(routing::OutputHandle /*handle*/) noexcept {}

routing::SendStatus JuceMidiBackend::send(routing::OutputHandle /*handle*/,
                                          std::span<const std::uint8_t> /*bytes*/) noexcept {
    return routing::SendStatus::failed;
}

foundation::Result<routing::InputHandle>
JuceMidiBackend::open(const routing::EndpointRef& /*endpoint*/,
                      routing::RawMidiHandler& /*handler*/) {
    return stub();
}

void JuceMidiBackend::close(routing::InputHandle /*handle*/) noexcept {}

foundation::Result<routing::OutputHandle> JuceMidiBackend::createSource(std::string_view /*name*/) {
    return stub();
}

foundation::Result<routing::InputHandle>
JuceMidiBackend::createDestination(std::string_view /*name*/,
                                   routing::RawMidiHandler& /*handler*/) {
    return stub();
}

}  // namespace ms::midi_juce
