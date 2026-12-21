#include "ms/presentation/library/LibraryModel.h"

// ponytail: contract stub, WP-09 replaces it

namespace ms::presentation {

namespace {
foundation::Error stub() {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "", "", {}};
}
}  // namespace

struct LibraryModel::Impl {
    std::vector<Item> items;
};

LibraryModel::LibraryModel(application::AppFacade& /*facade*/) : impl_(std::make_unique<Impl>()) {}

LibraryModel::~LibraryModel() = default;

void LibraryModel::refresh() {}

const std::vector<LibraryModel::Item>& LibraryModel::items() const { return impl_->items; }

std::optional<std::string> LibraryModel::lastError() const { return std::nullopt; }

foundation::Result<void> LibraryModel::open(std::size_t /*index*/, application::Mode /*target*/) {
    return stub();
}

foundation::Result<void> LibraryModel::create(std::string /*name*/) { return stub(); }

foundation::Result<void> LibraryModel::remove(std::size_t /*index*/) { return stub(); }

}  // namespace ms::presentation
