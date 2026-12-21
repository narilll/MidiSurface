#include "ms/editing/Commands.h"

#include <utility>

// ponytail: contract stub, WP-03 replaces it

namespace ms::editing {

namespace {
foundation::Error stub() {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "", "", {}};
}
}  // namespace

AddControlCommand::AddControlCommand(model::PageId page, model::Control control,
                                     model::LayoutVariantId variant, model::Placement placement)
    : page_(std::move(page)), control_(std::move(control)), variant_(std::move(variant)),
      placement_(placement) {}
foundation::Result<model::Project> AddControlCommand::apply(const model::Project& /*p*/) const {
    return stub();
}

DeleteControlsCommand::DeleteControlsCommand(std::vector<model::ControlId> controls)
    : controls_(std::move(controls)) {}
foundation::Result<model::Project> DeleteControlsCommand::apply(const model::Project& /*p*/) const {
    return stub();
}

MoveControlsCommand::MoveControlsCommand(model::LayoutVariantId variant,
                                         std::vector<model::ControlId> controls, std::int32_t dx,
                                         std::int32_t dy)
    : variant_(std::move(variant)), controls_(std::move(controls)), dx_(dx), dy_(dy) {}
foundation::Result<model::Project> MoveControlsCommand::apply(const model::Project& /*p*/) const {
    static_cast<void>(dx_ + dy_);  // silences -Wunused-private-field until WP-03
    return stub();
}

ResizeControlCommand::ResizeControlCommand(model::LayoutVariantId variant, model::ControlId control,
                                           model::Placement placement)
    : variant_(std::move(variant)), control_(std::move(control)), placement_(placement) {}
foundation::Result<model::Project> ResizeControlCommand::apply(const model::Project& /*p*/) const {
    return stub();
}

SetPropertyCommand::SetPropertyCommand(model::ControlId control, std::string key,
                                       model::PropertyValue value)
    : control_(std::move(control)), key_(std::move(key)), value_(std::move(value)) {}
foundation::Result<model::Project> SetPropertyCommand::apply(const model::Project& /*p*/) const {
    return stub();
}

SetStyleColorCommand::SetStyleColorCommand(model::ControlId control,
                                           std::optional<std::string> paletteRef)
    : control_(std::move(control)), paletteRef_(std::move(paletteRef)) {}
foundation::Result<model::Project> SetStyleColorCommand::apply(const model::Project& /*p*/) const {
    return stub();
}

RenameControlCommand::RenameControlCommand(model::ControlId control, std::string name)
    : control_(std::move(control)), name_(std::move(name)) {}
foundation::Result<model::Project> RenameControlCommand::apply(const model::Project& /*p*/) const {
    return stub();
}

SetBindingsCommand::SetBindingsCommand(model::ControlId control,
                                       std::vector<model::Binding> bindings)
    : control_(std::move(control)), bindings_(std::move(bindings)) {}
foundation::Result<model::Project> SetBindingsCommand::apply(const model::Project& /*p*/) const {
    return stub();
}

model::Control newControl(const registry::ControlTypeDefinition& /*type*/,
                          const model::Project& /*project*/) {
    return {};
}

}  // namespace ms::editing
