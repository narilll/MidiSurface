#include "ms/presentation/editor/InspectorModel.h"

#include "ms/presentation/editor/EditorRules.h"

namespace ms::presentation {

struct InspectorModel::Impl {
    application::AppFacade& facade;
    const registry::ControlTypeRegistry& types;
    const design::ResolvedTheme& theme;
    std::optional<model::ControlId> selection;

    [[nodiscard]] bool open() const { return facade.mode() != application::Mode::library; }
};

InspectorModel::InspectorModel(application::AppFacade& facade,
                               const registry::ControlTypeRegistry& types,
                               const design::ResolvedTheme& theme)
    : impl_(std::make_unique<Impl>(Impl{facade, types, theme, std::nullopt})) {}

InspectorModel::~InspectorModel() = default;

void InspectorModel::setSelection(std::optional<model::ControlId> control) {
    impl_->selection = std::move(control);
}

std::vector<InspectorModel::Field> InspectorModel::fields() const {
    const auto& m = *impl_;
    if (!m.selection || !m.open()) {
        return {};
    }
    return editor::inspectorFields(m.facade.project(), *m.selection, m.types, m.theme);
}

foundation::Result<void> InspectorModel::set(std::string_view key, std::string_view value) {
    auto& m = *impl_;
    if (!m.selection || !m.open()) {
        return foundation::Error{
            foundation::ErrorCategory::validation, "E_REF_CONTROL", "nothing selected", "", {}};
    }
    auto command = editor::inspectorCommand(m.facade.project(), *m.selection, m.types, key, value);
    if (!command.ok()) {
        return std::move(command).error();
    }
    return m.facade.execute(*command.value());
}

// --- R2-06 ---

// ponytail: contract stub, R2-06 replaces it
void InspectorModel::setSelection(const std::vector<model::ControlId>& controls) {
    setSelection(controls.size() == 1 ? std::optional{controls.front()} : std::nullopt);
}

// ponytail: contract stub, R2-06 replaces it
std::string InspectorModel::title() const { return {}; }

}  // namespace ms::presentation
