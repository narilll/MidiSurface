#pragma once

#include "ms/storage/SettingsStore.h"

#include <string>
#include <vector>

namespace ms::storage {

// Test double: the settings in memory. load returns `stored` with `resetOnLoad` as the reset flag;
// failSave makes every save fail. `stored` starts as an install that has seeded its built-in
// projects already; a test of seeding resets `seededProjects`.
class InMemorySettingsStore final : public SettingsStore {
public:
    DeviceSettings stored = [] {
        DeviceSettings s;
        s.seededProjects = std::vector<std::string>{"midi-mixer", "live-set", "reason"};
        return s;
    }();
    bool resetOnLoad = false;
    bool failSave = false;
    int saves = 0;

    [[nodiscard]] LoadedSettings load() override { return {stored, resetOnLoad}; }
    [[nodiscard]] foundation::Result<void> save(const DeviceSettings& settings) override {
        if (failSave) {
            return foundation::Error{
                foundation::ErrorCategory::io, "fake.save_failed", "disk full", "", {}};
        }
        ++saves;
        stored = settings;
        return {};
    }
};

}  // namespace ms::storage
