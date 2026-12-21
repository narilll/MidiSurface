#include "ms/routing/Router.h"

// ponytail: contract stub, WP-01 replaces it

namespace ms::routing {

struct Router::Impl {};

Router::Router(EndpointDirectory& /*directory*/, MidiSender& /*sender*/, MidiReceiver& /*receiver*/,
               VirtualEndpointHost& /*host*/)
    : impl_(std::make_unique<Impl>()) {}

Router::~Router() = default;

foundation::Result<void> Router::openVirtualPorts(std::string_view /*name*/) {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "", "", {}};
}

std::vector<EndpointInfo> Router::endpoints() const { return {}; }

foundation::Result<void> Router::selectInput(std::optional<EndpointRef> /*endpoint*/) {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "", "", {}};
}

foundation::Result<void> Router::selectOutput(std::optional<EndpointRef> /*endpoint*/) {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "", "", {}};
}

std::optional<EndpointRef> Router::selectedInput() const { return std::nullopt; }

std::optional<EndpointRef> Router::selectedOutput() const { return std::nullopt; }

PortStatus Router::inputStatus() const { return PortStatus::unmapped; }

PortStatus Router::outputStatus() const { return PortStatus::unmapped; }

void Router::send(const midi::MidiEvent& /*event*/) noexcept {}

std::size_t Router::drainInbound(const std::function<void(const midi::MidiEvent&)>& /*visit*/) {
    return 0;
}

void Router::endpointsChanged() {}

}  // namespace ms::routing
