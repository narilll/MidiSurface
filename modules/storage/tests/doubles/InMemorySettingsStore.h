#pragma once

#include "ms/storage/SettingsStore.h"

namespace ms::storage {

// Test double: the settings in memory. load returns `stored` with `resetOnLoad` as the reset flag;
// failSave makes every save fail.
class InMemorySettingsStore final : public SettingsStore {
public:
    DeviceSettings stored;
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
