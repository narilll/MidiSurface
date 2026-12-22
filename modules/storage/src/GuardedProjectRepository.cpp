#include "ms/storage/GuardedProjectRepository.h"

#include "JsonIo.h"

#include "ms/model/Operations.h"
#include "ms/storage/ExchangeSync.h"

#include <iterator>
#include <utility>

namespace ms::storage {

namespace {

constexpr int kMaxCopies = 8;  // a copy that is stale again at once, over and over, is a bug

foundation::Error guardError(std::string code, std::string message, const std::string& id) {
    return foundation::Error{
        foundation::ErrorCategory::io, std::move(code), std::move(message), id, {}};
}

}  // namespace

GuardedProjectRepository::GuardedProjectRepository(std::filesystem::path directory,
                                                   const registry::ControlTypeRegistry& types,
                                                   ExchangeLock& lock)
    : directory_(std::move(directory)), types_(types), lock_(lock), inner_(directory_, types) {}

// Saves of `id` stop following a copy, and saves that went to `id` as a copy stop too: the
// instance now has a base for this file from outside the conflict.
void GuardedProjectRepository::endRedirects(const std::string& id) {
    redirect_.erase(id);
    for (auto it = redirect_.begin(); it != redirect_.end();) {
        if (it->second == id) {
            base_.erase(it->first);  // list() may have refreshed it: a save must not trust that
            it = redirect_.erase(it);
        } else {
            ++it;
        }
    }
}

foundation::Result<std::vector<ProjectSummary>> GuardedProjectRepository::list() {
    auto listed = inner_.list();
    if (listed.ok()) {
        // What the user is shown is the base of a later remove or save (kept if one exists).
        for (const auto& summary : listed.value()) {
            // An id with a redirect saves into its copy, so its own base is never used by a save:
            // refreshing it keeps the original deletable.
            if (!base_.contains(summary.id.value()) || redirect_.contains(summary.id.value())) {
                if (const auto h = hashFile(directory_ / (summary.id.value() + ".midisurface"))) {
                    base_[summary.id.value()] = *h;
                }
            }
        }
    }
    return listed;
}

foundation::Result<LoadedProject> GuardedProjectRepository::load(model::ProjectId id) {
    // One read gives both the decoded project and its base hash, so they cannot disagree.
    const auto path = directory_ / (id.value() + ".midisurface");
    const auto text = io::readFile(path);
    if (!text) {
        return inner_.load(std::move(id));  // the repository's own error
    }
    auto loaded = ProjectCodec::decode(*text, types_);
    if (loaded.ok()) {
        base_[id.value()] = fnv1a64(*text);
        endRedirects(id.value());  // a fresh load starts a new line of edits on this file
    }
    return loaded;
}

foundation::Result<void> GuardedProjectRepository::save(const model::Project& project) {
    const ExchangeGuard guard(lock_);
    if (!guard.ok()) {
        return guard.error();
    }
    const auto redirected = redirect_.find(project.id.value());
    auto target = project;
    const bool isCopy = redirected != redirect_.end();
    if (isCopy) {
        target.id = model::ProjectId{redirected->second};
        target.meta.name += " (AUM)";
    }
    return saveChecked(target, project.id.value(), isCopy, 0);
}

foundation::Result<void> GuardedProjectRepository::saveChecked(const model::Project& project,
                                                               const std::string& origin,
                                                               bool isCopy, int depth) {
    const auto id = project.id.value();
    const auto path = directory_ / (id + ".midisurface");
    const auto read = readExchangeFile(path);
    if (read.state == FileRead::State::unreadable) {
        return guardError("storage.exchange.unreadable",
                          "The project file cannot be read, so nothing was written.", id);
    }
    const auto current =
        read.state == FileRead::State::present ? std::optional{fnv1a64(read.bytes)} : std::nullopt;
    const auto b = base_.find(id);
    if (!current || (b != base_.end() && b->second == *current)) {  // missing: the edit wins
        if (const auto saved = inner_.save(project); !saved.ok()) {
            return saved;
        }
        if (const auto h = hashFile(path)) {
            base_[id] = *h;
        }
        return {};
    }
    if (depth >= kMaxCopies) {
        return guardError("storage.exchange.copy_failed", "cannot save a copy of the project", id);
    }
    auto copy = project;
    copy.id = model::newProjectId();
    if (!isCopy) {
        copy.meta.name += " (AUM)";
    }
    redirect_[origin] = copy.id.value();
    return saveChecked(copy, origin, true, depth + 1);
}

foundation::Result<void> GuardedProjectRepository::remove(model::ProjectId id) {
    const ExchangeGuard guard(lock_);
    if (!guard.ok()) {
        return guard.error();
    }
    // Acts on file `id` only, also after a conflict: a card carries an explicit id, and the
    // conflict copy (the instance's edits) must survive deleting the original.
    const auto read = readExchangeFile(directory_ / (id.value() + ".midisurface"));
    if (read.state == FileRead::State::unreadable) {
        return guardError("storage.exchange.unreadable",
                          "The project file cannot be read, so it was kept.", id.value());
    }
    if (read.state == FileRead::State::missing) {
        base_.erase(id.value());
        redirect_.erase(id.value());
        return {};  // already gone
    }
    const auto b = base_.find(id.value());
    if (b == base_.end() || b->second != fnv1a64(read.bytes)) {
        return guardError("storage.exchange.remove_stale",
                          "The project was changed elsewhere, so it was kept.", id.value());
    }
    if (auto removed = inner_.remove(id); !removed.ok()) {
        return removed;
    }
    base_.erase(id.value());
    redirect_.erase(id.value());
    return {};
}

void GuardedProjectRepository::noteBase(const model::ProjectId& id, std::uint64_t hash) {
    base_[id.value()] = hash;
    endRedirects(id.value());
}

}  // namespace ms::storage
