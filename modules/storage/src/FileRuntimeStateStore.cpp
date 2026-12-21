#include "ms/storage/RuntimeStateStore.h"

#include <utility>

namespace ms::storage {

FileRuntimeStateStore::FileRuntimeStateStore(std::filesystem::path directory)
    : directory_(std::move(directory)) {}

// ponytail: contract stub, R2-01 replaces it
RuntimeState FileRuntimeStateStore::load(const model::ProjectId& /*id*/) { return {}; }

// ponytail: contract stub, R2-01 replaces it
foundation::Result<void> FileRuntimeStateStore::save(const model::ProjectId& /*id*/,
                                                     const RuntimeState& /*state*/) {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "contract stub", "", {}};
}

// ponytail: contract stub, R2-01 replaces it
void FileRuntimeStateStore::remove(const model::ProjectId& /*id*/) {}

}  // namespace ms::storage
