#pragma once

#include "ms/foundation/Result.h"
#include "ms/model/Project.h"
#include "ms/storage/ProjectCodec.h"

#include <optional>
#include <string>
#include <vector>

namespace ms::storage {

struct ProjectSummary {
    model::ProjectId id;
    std::string name;
    std::optional<std::string> modifiedAt;  // ISO 8601 text from meta.modifiedAt
    friend bool operator==(const ProjectSummary&, const ProjectSummary&) = default;
};

// Project library persistence (port, ARCHITECTURE.md §7.3). Fast track: Thread: main for every
// operation (DEP: no io-worker), never concurrent.
class ProjectRepository {
public:
    ProjectRepository() = default;
    ProjectRepository(const ProjectRepository&) = delete;
    ProjectRepository& operator=(const ProjectRepository&) = delete;
    ProjectRepository(ProjectRepository&&) = delete;
    ProjectRepository& operator=(ProjectRepository&&) = delete;
    virtual ~ProjectRepository() = default;

    [[nodiscard]] virtual foundation::Result<std::vector<ProjectSummary>> list() = 0;
    [[nodiscard]] virtual foundation::Result<LoadedProject> load(model::ProjectId id) = 0;
    [[nodiscard]] virtual foundation::Result<void>
    save(const model::Project& project) = 0;  // atomic
    [[nodiscard]] virtual foundation::Result<void> remove(model::ProjectId id) = 0;
};

}  // namespace ms::storage
