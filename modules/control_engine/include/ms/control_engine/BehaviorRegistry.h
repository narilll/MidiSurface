#pragma once

#include "ms/control_engine/ControlBehavior.h"

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ms::control_engine {

// Behaviour per control type id. Filled once at start-up by controls::registerBuiltinControls, then
// read-only. Thread: main.
class BehaviorRegistry {
public:
    // A second add for the same type replaces the first.
    void add(std::string type, std::unique_ptr<ControlBehavior> behavior) {
        for (auto& [t, b] : behaviors_) {
            if (t == type) {
                b = std::move(behavior);
                return;
            }
        }
        behaviors_.emplace_back(std::move(type), std::move(behavior));
    }
    // nullptr when the type has no behaviour (display-only types).
    [[nodiscard]] const ControlBehavior* find(std::string_view type) const {
        for (const auto& [t, b] : behaviors_) {
            if (t == type) {
                return b.get();
            }
        }
        return nullptr;
    }

private:
    std::vector<std::pair<std::string, std::unique_ptr<ControlBehavior>>> behaviors_;
};

}  // namespace ms::control_engine
