#include "ms/storage/FileProjectRepository.h"

#include <utility>

// ponytail: contract stub, WP-07 replaces it

namespace ms::storage {

namespace {
foundation::Error stub() {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "", "", {}};
}
}  // namespace

FileProjectRepository::FileProjectRepository(std::filesystem::path directory,
                                             const registry::ControlTypeRegistry& types)
    : directory_(std::move(directory)), types_(types) {}

foundation::Result<std::vector<ProjectSummary>> FileProjectRepository::list() { return stub(); }

foundation::Result<LoadedProject> FileProjectRepository::load(model::ProjectId /*id*/) {
    static_cast<void>(types_);  // silences -Wunused-private-field until WP-07
    return stub();
}

foundation::Result<void> FileProjectRepository::save(const model::Project& /*project*/) {
    return stub();
}

foundation::Result<void> FileProjectRepository::remove(model::ProjectId /*id*/) { return stub(); }

}  // namespace ms::storage
