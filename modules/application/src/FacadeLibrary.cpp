#include "FacadeImpl.h"

#include "ms/application/AppFacade.h"
#include "ms/editing/Commands.h"
#include "ms/model/Operations.h"
#include "ms/storage/ProjectCodec.h"

#include <algorithm>
#include <set>

namespace ms::application {

namespace {

constexpr std::size_t kMaxName = 100;

// Impl is private to AppFacade: templates let this file's helpers take it.
template <class I>
bool isOpen(const I& d, const model::ProjectId& id) {
    return d.history && d.history->current().id == id;
}

// The open project's in-memory state (it may hold unsaved edits), else the stored one.
template <class I>
foundation::Result<model::Project> currentOrLoaded(I& d, const model::ProjectId& id) {
    if (isOpen(d, id)) {
        return d.history->current();
    }
    auto loaded = d.deps.projects.load(id);
    if (!loaded.ok()) {
        return std::move(loaded).error();
    }
    return std::move(loaded).value().project;
}

}  // namespace

foundation::Result<void> AppFacade::renameProject(const model::ProjectId& id, std::string name) {
    auto& d = *impl_;
    if (isOpen(d, id)) {
        return execute(editing::RenameProjectCommand{std::move(name)});
    }
    auto loaded = d.deps.projects.load(id);
    if (!loaded.ok()) {
        return std::move(loaded).error();
    }
    auto renamed = editing::RenameProjectCommand{std::move(name)}.apply(loaded.value().project);
    if (!renamed.ok()) {
        return std::move(renamed).error();
    }
    if (auto saved = d.deps.projects.save(renamed.value()); !saved.ok()) {
        return saved;
    }
    changed.emit();
    return {};
}

foundation::Result<model::ProjectId> AppFacade::duplicateProject(const model::ProjectId& id) {
    auto& d = *impl_;
    auto current = currentOrLoaded(d, id);
    if (!current.ok()) {
        return std::move(current).error();
    }
    auto project = std::move(current).value();
    auto listed = d.deps.projects.list();
    if (!listed.ok()) {
        return std::move(listed).error();
    }
    std::set<std::string> names;
    for (const auto& s : listed.value()) {
        names.insert(s.name);
    }
    const auto base = project.meta.name;
    std::string name = base + " copy";
    for (int n = 2; names.contains(name); ++n) {
        name = base + " copy " + std::to_string(n);
    }
    if (name.size() > kMaxName) {
        return appError("E_LENGTH", "the copy's name is longer than 100 characters");
    }
    auto copy = std::move(project);
    copy.meta.name = std::move(name);
    copy.id = model::newProjectId();
    if (auto saved = d.deps.projects.save(copy); !saved.ok()) {
        return saved.error();
    }
    // The endpoint mapping is copied, the runtime state is not.
    auto loadedSettings = d.deps.settings.load();
    if (const auto it = loadedSettings.settings.projects.find(id.value());
        it != loadedSettings.settings.projects.end()) {
        auto mapping = it->second;
        loadedSettings.settings.projects[copy.id.value()] = std::move(mapping);
        if (auto saved = d.deps.settings.save(loadedSettings.settings); !saved.ok()) {
            d.notice(Notice::Severity::warning,
                     "Could not copy the connections: " + saved.error().message);
        }
    }
    changed.emit();
    return copy.id;
}

foundation::Result<ImportResult> AppFacade::importProject(std::string_view json, ImportMode mode) {
    auto& d = *impl_;
    auto decoded = storage::ProjectCodec::decode(json, d.deps.types);
    if (!decoded.ok()) {
        return std::move(decoded).error();
    }
    auto loaded = std::move(decoded).value();
    auto listed = d.deps.projects.list();
    if (!listed.ok()) {
        return std::move(listed).error();
    }
    const auto existing = std::ranges::find_if(
        listed.value(), [&](const auto& s) { return s.id == loaded.project.id; });
    if (existing != listed.value().end()) {
        switch (mode) {
        case ImportMode::refuseExisting:
            return appError("app.import.exists", existing->name);
        case ImportMode::keepBoth: {
            loaded.project.id = model::newProjectId();
            auto name = loaded.project.meta.name;
            constexpr std::string_view suffix = " (imported)";
            name = name.substr(0, kMaxName - suffix.size()) + std::string{suffix};
            loaded.project.meta.name = std::move(name);
            break;
        }
        case ImportMode::replace:
            if (isOpen(d, loaded.project.id)) {
                return appError("app.import.open", "close the project before replacing it");
            }
            break;
        }
    }
    const bool replaced = existing != listed.value().end() && mode == ImportMode::replace;
    if (auto saved = d.deps.projects.save(loaded.project); !saved.ok()) {
        return saved.error();
    }
    if (replaced) {
        d.deps.runtimeState.remove(loaded.project.id);  // the mapping stays
    }
    changed.emit();
    return ImportResult{loaded.project.id, std::move(loaded.warnings)};
}

foundation::Result<std::string> AppFacade::exportProject(const model::ProjectId& id) {
    auto& d = *impl_;
    auto current = currentOrLoaded(d, id);
    if (!current.ok()) {
        return std::move(current).error();
    }
    return storage::ProjectCodec::encode(current.value(), d.deps.types);
}

}  // namespace ms::application
