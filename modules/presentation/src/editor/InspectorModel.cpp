#include "ms/presentation/editor/InspectorModel.h"

// ponytail: contract stub, WP-10 replaces it

namespace ms::presentation {

struct InspectorModel::Impl {};

InspectorModel::InspectorModel(application::AppFacade& /*facade*/,
                               const registry::ControlTypeRegistry& /*types*/,
                               const design::ResolvedTheme& /*theme*/)
    : impl_(std::make_unique<Impl>()) {}

InspectorModel::~InspectorModel() = default;

void InspectorModel::setSelection(std::optional<model::ControlId> /*control*/) {}

std::vector<InspectorModel::Field> InspectorModel::fields() const { return {}; }

foundation::Result<void> InspectorModel::set(std::string_view /*key*/, std::string_view /*value*/) {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "", "", {}};
}

}  // namespace ms::presentation
