#include "ms/presentation/library/LibraryModel.h"

#include <utility>

namespace ms::presentation {

namespace {

foundation::Error noSuchItem() {
    return foundation::Error{foundation::ErrorCategory::validation,
                             "presentation.library.no_such_item",
                             "no library item at that index",
                             "",
                             {}};
}

// "2026-12-21T10:30:00Z" -> "2026-12-21 10:30"; anything shorter is shown as is.
std::string displayTime(const std::optional<std::string>& iso) {
    if (!iso) {
        return {};
    }
    std::string text = iso->substr(0, 16);
    if (text.size() > 10 && text[10] == 'T') {
        text[10] = ' ';
    }
    return text;
}

}  // namespace

struct LibraryModel::Impl {
    explicit Impl(application::AppFacade& f) : facade(f) {}

    application::AppFacade& facade;
    std::vector<Item> items;
    std::optional<std::string> error;

    void refresh() {
        auto list = facade.listProjects();
        if (!list.ok()) {
            error = list.error().message;
            return;
        }
        items.clear();
        for (const auto& p : list.value()) {
            items.push_back({p.id, p.name, displayTime(p.modifiedAt)});
        }
    }

    // Records the error of a failed operation, clears it after a success.
    foundation::Result<void> track(foundation::Result<void> result) {
        if (result.ok()) {
            error.reset();
        } else {
            error = result.error().message;
        }
        return result;
    }
};

LibraryModel::LibraryModel(application::AppFacade& facade) : impl_(std::make_unique<Impl>(facade)) {
    impl_->refresh();
}

LibraryModel::~LibraryModel() = default;

void LibraryModel::refresh() {
    impl_->error.reset();
    impl_->refresh();
}

const std::vector<LibraryModel::Item>& LibraryModel::items() const { return impl_->items; }

std::optional<std::string> LibraryModel::lastError() const { return impl_->error; }

foundation::Result<void> LibraryModel::open(std::size_t index, application::Mode target) {
    if (index >= impl_->items.size()) {
        return impl_->track(noSuchItem());
    }
    return impl_->track(impl_->facade.openProject(impl_->items[index].id, target));
}

foundation::Result<void> LibraryModel::create(std::string name) {
    auto created = impl_->facade.createProject(std::move(name));
    if (!created.ok()) {
        return impl_->track(created.error());
    }
    impl_->error.reset();
    impl_->refresh();
    return {};
}

foundation::Result<void> LibraryModel::remove(std::size_t index) {
    if (index >= impl_->items.size()) {
        return impl_->track(noSuchItem());
    }
    auto removed = impl_->track(impl_->facade.deleteProject(impl_->items[index].id));
    if (removed.ok()) {
        impl_->refresh();
    }
    return removed;
}

// --- R2-07 ---

// ponytail: contract stub, R2-07 replaces it
foundation::Result<model::ProjectId> LibraryModel::createUntitled() {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "contract stub", "", {}};
}

// ponytail: contract stub, R2-07 replaces it
foundation::Result<void> LibraryModel::rename(std::size_t /*index*/, std::string_view /*name*/) {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "contract stub", "", {}};
}

// ponytail: contract stub, R2-07 replaces it
foundation::Result<model::ProjectId> LibraryModel::duplicate(std::size_t /*index*/) {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "contract stub", "", {}};
}

// ponytail: contract stub, R2-07 replaces it
foundation::Result<application::ImportResult>
LibraryModel::importBytes(std::string_view /*bytes*/, application::ImportMode /*mode*/) {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "contract stub", "", {}};
}

// ponytail: contract stub, R2-07 replaces it
foundation::Result<std::string> LibraryModel::exportBytes(std::size_t /*index*/) {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "contract stub", "", {}};
}

// ponytail: contract stub, R2-07 replaces it
std::string LibraryModel::exportFileName(std::size_t /*index*/) const { return {}; }

// ponytail: contract stub, R2-07 replaces it
std::optional<std::size_t> LibraryModel::indexOf(const model::ProjectId& /*id*/) const {
    return std::nullopt;
}

// ponytail: contract stub, R2-07 replaces it
std::vector<std::string> LibraryModel::issueLines(const foundation::Error& /*error*/) { return {}; }

}  // namespace ms::presentation
