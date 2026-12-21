#pragma once

#include "ms/storage/RuntimeStateStore.h"

#include <map>
#include <string>

namespace ms::storage {

// Test double: one RuntimeState per project id in memory; an unknown id loads as empty.
class InMemoryRuntimeStateStore final : public RuntimeStateStore {
public:
    std::map<std::string, RuntimeState> states;  // project id → state
    int saves = 0;

    [[nodiscard]] RuntimeState load(const model::ProjectId& id) override {
        const auto it = states.find(id.value());
        return it == states.end() ? RuntimeState{} : it->second;
    }
    [[nodiscard]] foundation::Result<void> save(const model::ProjectId& id,
                                                const RuntimeState& state) override {
        ++saves;
        states[id.value()] = state;
        return {};
    }
    void remove(const model::ProjectId& id) override { states.erase(id.value()); }
};

}  // namespace ms::storage
