#include "ms/presentation/editor/BindingEditorModel.h"

// ponytail: contract stub, WP-10 replaces it

namespace ms::presentation {

namespace {
foundation::Error stub() {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "", "", {}};
}
}  // namespace

struct BindingEditorModel::Impl {};

BindingEditorModel::BindingEditorModel(application::AppFacade& /*facade*/,
                                       const registry::ControlTypeRegistry& /*types*/)
    : impl_(std::make_unique<Impl>()) {}

BindingEditorModel::~BindingEditorModel() = default;

void BindingEditorModel::setSelection(std::optional<model::ControlId> /*control*/) {}

std::vector<BindingEditorModel::Row> BindingEditorModel::rows() const { return {}; }

std::vector<std::string> BindingEditorModel::sources() const { return {}; }

foundation::Result<void> BindingEditorModel::add() { return stub(); }

foundation::Result<void> BindingEditorModel::update(std::size_t /*index*/, const Row& /*row*/) {
    return stub();
}

foundation::Result<void> BindingEditorModel::remove(std::size_t /*index*/) { return stub(); }

}  // namespace ms::presentation
