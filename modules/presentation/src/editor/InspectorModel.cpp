#include "ms/presentation/editor/InspectorModel.h"

#include "ms/model/Operations.h"
#include "ms/presentation/editor/EditorRules.h"

namespace ms::presentation {

struct InspectorModel::Impl {
    application::AppFacade& facade;
    const registry::ControlTypeRegistry& types;
    const design::ResolvedTheme& theme;
    std::vector<model::ControlId> selection;

    [[nodiscard]] bool open() const { return facade.mode() != application::Mode::library; }
};

InspectorModel::InspectorModel(application::AppFacade& facade,
                               const registry::ControlTypeRegistry& types,
                               const design::ResolvedTheme& theme)
    : impl_(std::make_unique<Impl>(Impl{facade, types, theme, {}})) {}

InspectorModel::~InspectorModel() = default;

void InspectorModel::setSelection(std::optional<model::ControlId> control) {
    impl_->selection.clear();
    if (control) {
        impl_->selection.push_back(std::move(*control));
    }
}

void InspectorModel::setSelection(const std::vector<model::ControlId>& controls) {
    impl_->selection = controls;
}

std::string InspectorModel::title() const {
    const auto& m = *impl_;
    if (!m.open()) {
        return {};
    }
    if (m.selection.empty()) {
        return "Project";
    }
    if (m.selection.size() > 1) {
        return std::to_string(m.selection.size()) + " controls";
    }
    const auto& project = m.facade.project();
    const auto path = model::findControl(project, m.selection.front());
    const auto* control = path ? model::controlAt(project, *path) : nullptr;
    return control != nullptr ? control->name : std::string{};
}

std::vector<InspectorModel::Field> InspectorModel::fields() const {
    const auto& m = *impl_;
    if (!m.open() || m.selection.size() > 1) {
        return {};
    }
    if (m.selection.empty()) {
        return editor::projectFields(m.facade.project(), m.facade.currentPage());
    }
    return editor::inspectorFields(m.facade.project(), m.selection.front(), m.types, m.theme);
}

foundation::Result<void> InspectorModel::set(std::string_view key, std::string_view value) {
    auto& m = *impl_;
    if (!m.open() || m.selection.size() > 1) {
        return foundation::Error{foundation::ErrorCategory::validation,
                                 "E_REF_CONTROL",
                                 "no single control or project selected",
                                 "",
                                 {}};
    }
    auto command =
        m.selection.empty()
            ? editor::projectCommand(m.facade.project(), m.facade.currentPage(), key, value)
            : editor::inspectorCommand(m.facade.project(), m.selection.front(), m.types, key,
                                       value);
    if (!command.ok()) {
        return std::move(command).error();
    }
    return m.facade.execute(*command.value());
}

}  // namespace ms::presentation
