#pragma once

#include "ms/registry/ControlTypeRegistry.h"
#include "ms/storage/ExchangeLock.h"
#include "ms/storage/FileProjectRepository.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>

namespace ms::storage {

// The repository of a plugin instance over the exchange library E: every write is checked against
// the hash this instance last loaded or saved (its base), under the lock, so nothing is ever
// overwritten from a stale base (design auv3-design.md §4). Thread: main.
//  - save: file matches the base or is missing (deleted elsewhere: the edit wins, same id) ->
//  write.
//    Otherwise a copy "<name> (AUM)" with a new id is written and later saves of the same id go
//    to that copy, so one conflict makes one copy.
//  - remove: only when the file matches the base (load, save and noteBase record it) or the version
//  the last list() showed; otherwise it is kept and
//    an Error is returned. It acts on file `id` only, also after a conflict (the copy survives). A
//    fresh load or noteBase of an id (or of the copy itself) ends the redirect. A file that cannot
//    be read is never overwritten or removed.
class GuardedProjectRepository final : public ProjectRepository {
public:
    GuardedProjectRepository(std::filesystem::path directory,
                             const registry::ControlTypeRegistry& types, ExchangeLock& lock);

    [[nodiscard]] foundation::Result<std::vector<ProjectSummary>> list() override;
    [[nodiscard]] foundation::Result<LoadedProject> load(model::ProjectId id) override;
    [[nodiscard]] foundation::Result<void> save(const model::Project& project) override;
    [[nodiscard]] foundation::Result<void> remove(model::ProjectId id) override;

    // Declares `hash` (fnv1a64 of the file bytes) as the state this instance has of the project,
    // e.g. a project restored from a host session blob.
    void noteBase(const model::ProjectId& id, std::uint64_t hash);

    // Where saves of `id` land now: the id of its conflict copy (`id` itself without a conflict)
    // and the hash this instance has of that file (load, save, noteBase), if any. A host session
    // blob follows the copy with it, so a restore does not make another copy.
    struct Placement {
        model::ProjectId id;
        std::optional<std::uint64_t> base;
        bool isCopy = false;
        std::string copyName;  // the name the copy file got; empty when none was written yet
    };
    [[nodiscard]] Placement placementOf(const model::ProjectId& id) const;

private:
    void endRedirects(const std::string& id);
    [[nodiscard]] foundation::Result<void>
    saveChecked(const model::Project& project, const std::string& origin, bool isCopy, int depth);

    std::filesystem::path directory_;
    const registry::ControlTypeRegistry& types_;
    ExchangeLock& lock_;
    FileProjectRepository inner_;
    std::map<std::string, std::uint64_t> base_;  // from load, save, noteBase: saves trust these
    std::map<std::string, std::uint64_t>
        shown_;  // from the last list(): only a remove trusts these
    std::map<std::string, std::string> copyName_;  // copy id -> name last written to it
    std::map<std::string, std::string> redirect_;  // id of a stale project -> id of its copy
};

}  // namespace ms::storage
