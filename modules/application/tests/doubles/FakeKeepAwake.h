#pragma once

#include "ms/application/KeepAwake.h"

#include <vector>

namespace ms::application {

// Test double: records every call.
class FakeKeepAwake final : public KeepAwake {
public:
    void setKeepAwake(bool value) override {
        on = value;
        calls.push_back(value);
    }

    bool on = false;
    std::vector<bool> calls;
};

}  // namespace ms::application
