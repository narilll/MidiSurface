#pragma once

#include "ms/routing/MidiPorts.h"

#include <algorithm>
#include <string>
#include <vector>

namespace ms::routing {

// Test double: the endpoint list is whatever the test sets; every change notifies the listener.
class FakeEndpointDirectory final : public EndpointDirectory {
public:
    [[nodiscard]] std::vector<EndpointInfo> list() const override { return endpoints_; }
    void setListener(EndpointListener* listener) override { listener_ = listener; }

    void add(EndpointInfo info) {
        endpoints_.push_back(std::move(info));
        notify();
    }
    void remove(const std::string& identifier) {
        std::erase_if(endpoints_,
                      [&](const EndpointInfo& e) { return e.ref.identifier == identifier; });
        notify();
    }
    [[nodiscard]] EndpointListener* listener() const { return listener_; }

private:
    void notify() {
        if (listener_ != nullptr) {
            listener_->endpointsChanged();
        }
    }

    std::vector<EndpointInfo> endpoints_;
    EndpointListener* listener_ = nullptr;
};

}  // namespace ms::routing
