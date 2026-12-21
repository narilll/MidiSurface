#pragma once

#include "ms/registry/ControlTypeRegistry.h"
#include "ms/storage/ProjectRepository.h"

#include <filesystem>

namespace ms::storage {

// Files "<projectId>.midisurface" in `directory`; save writes "<name>.tmp" then renames; list
// skips unreadable files (WP-07). Thread: main (fast track).
class FileProjectRepository final : public ProjectRepository {
public:
    // `types` outlives the repository; `directory` must exist.
    FileProjectRepository(std::filesystem::path directory,
                          const registry::ControlTypeRegistry& types);

    [[nodiscard]] foundation::Result<std::vector<ProjectSummary>> list() override;
    [[nodiscard]] foundation::Result<LoadedProject> load(model::ProjectId id) override;
    [[nodiscard]] foundation::Result<void> save(const model::Project& project) override;
    [[nodiscard]] foundation::Result<void> remove(model::ProjectId id) override;

private:
    std::filesystem::path directory_;
    const registry::ControlTypeRegistry& types_;
};

}  // namespace ms::storage
