#include "FacadeImpl.h"

#include "ms/application/AppFacade.h"
#include "ms/editing/Commands.h"
#include "ms/model/Operations.h"
#include "ms/storage/ProjectCodec.h"

#include <algorithm>
#include <set>

namespace ms::application {

namespace {

constexpr std::size_t kMaxName = 100;  // characters (UTF-8 code points), as checkedName counts

bool isLead(char c) { return (static_cast<unsigned char>(c) & 0xC0U) != 0x80U; }

std::size_t codePoints(const std::string& s) {
    return static_cast<std::size_t>(std::count_if(s.begin(), s.end(), isLead));
}

// The first `n` characters of `s`: never cuts inside a UTF-8 sequence.
std::string firstChars(const std::string& s, std::size_t n) {
    std::size_t count = 0;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (isLead(s[i]) && count++ == n) {
            return s.substr(0, i);
        }
    }
    return s;
}

// Impl is private to AppFacade: templates let this file's helpers take it.
template <class I>
bool isOpen(const I& d, const model::ProjectId& id) {
    return d.history && d.doc().current().id == id;
}

// The open project's in-memory state (it may hold unsaved edits), else the stored one.
template <class I>
foundation::Result<model::Project> currentOrLoaded(I& d, const model::ProjectId& id) {
    if (isOpen(d, id)) {
        return d.doc().current();
    }
    auto loaded = d.deps.projects.load(id);
    if (!loaded.ok()) {
        return std::move(loaded).error();
    }
    return std::move(loaded).value().project;
}

}  // namespace

foundation::Result<model::Project> AppFacade::peekProject(const model::ProjectId& id) {
    return currentOrLoaded(*impl_, id);
}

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
    if (codePoints(name) > kMaxName) {
        return appError("E_LENGTH", "the copy's name is longer than 100 characters");
    }
    auto copy = std::move(project);
    copy.meta.name = std::move(name);
    if (copy.meta.author == kBuiltinAuthor) {
        copy.meta.author.clear();  // a copy is the user's own, not a built-in
    }
    copy.id = model::newProjectId();
    if (auto saved = d.deps.projects.save(copy); !saved.ok()) {
        return saved.error();
    }
    // The endpoint mapping is copied, the runtime state is not.
    if (const auto it = d.settings.projects.find(id.value()); it != d.settings.projects.end()) {
        auto mapping = it->second;
        d.settings.projects[copy.id.value()] = std::move(mapping);
        static_cast<void>(d.saveSettings());  // warns on failure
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
            name = firstChars(name, kMaxName - suffix.size()) + std::string{suffix};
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
