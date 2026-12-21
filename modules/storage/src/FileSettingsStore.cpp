#include "ms/storage/SettingsStore.h"

#include <utility>

namespace ms::storage {

FileSettingsStore::FileSettingsStore(std::filesystem::path file) : file_(std::move(file)) {}

// ponytail: contract stub, R2-01 replaces it
LoadedSettings FileSettingsStore::load() { return {}; }

// ponytail: contract stub, R2-01 replaces it
foundation::Result<void> FileSettingsStore::save(const DeviceSettings& /*settings*/) {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "contract stub", "", {}};
}

}  // namespace ms::storage
