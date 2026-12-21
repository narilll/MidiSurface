#pragma once

#include "ms/storage/ProjectRepository.h"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace ms::application {

// Test double: the library in a vector, in save order. failSave, failList and failLoad make every
// such call fail; loadWarnings is what every load reports next to the project.
class InMemoryProjectRepository final : public storage::ProjectRepository {
public:
    [[nodiscard]] foundation::Result<std::vector<storage::ProjectSummary>> list() override {
        if (failList) {
            return foundation::Error{
                foundation::ErrorCategory::io, "fake.list_failed", "no library", "", {}};
        }
        std::vector<storage::ProjectSummary> out;
        out.reserve(projects.size());
        for (const auto& p : projects) {
            out.push_back({p.id, p.meta.name, p.meta.modifiedAt});
        }
        return out;
    }
    [[nodiscard]] foundation::Result<storage::LoadedProject> load(model::ProjectId id) override {
        if (failLoad) {
            return foundation::Error{
                foundation::ErrorCategory::io, "fake.load_failed", "unreadable", "", {}};
        }
        for (const auto& p : projects) {
            if (p.id == id) {
                return storage::LoadedProject{p, loadWarnings};
            }
        }
        return foundation::Error{foundation::ErrorCategory::io, "fake.not_found", "", "", {}};
    }
    [[nodiscard]] foundation::Result<void> save(const model::Project& project) override {
        if (failSave) {
            return foundation::Error{
                foundation::ErrorCategory::io, "fake.save_failed", "disk full", "", {}};
        }
        ++saves;
        auto it = std::find_if(projects.begin(), projects.end(),
                               [&](const model::Project& p) { return p.id == project.id; });
        if (it != projects.end()) {
            *it = project;
        } else {
            projects.push_back(project);
        }
        return {};
    }
    [[nodiscard]] foundation::Result<void> remove(model::ProjectId id) override {
        std::erase_if(projects, [&](const model::Project& p) { return p.id == id; });
        return {};
    }

    std::vector<model::Project> projects;
    std::size_t saves = 0;
    bool failSave = false;
    bool failList = false;
    bool failLoad = false;
    std::vector<foundation::ValidationIssue> loadWarnings;
};

}  // namespace ms::application
