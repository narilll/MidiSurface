#include "ms/presentation/editor/BindingEditorModel.h"

#include "ms/editing/Commands.h"
#include "ms/model/Operations.h"
#include "ms/presentation/editor/EditorRules.h"

namespace ms::presentation {

namespace {
foundation::Error noControl() {
    return foundation::Error{
        foundation::ErrorCategory::validation, "E_REF_CONTROL", "nothing selected", "", {}};
}
}  // namespace

struct BindingEditorModel::Impl {
    application::AppFacade& facade;
    const registry::ControlTypeRegistry& types;
    std::optional<model::ControlId> selection;
    bool hosted;

    [[nodiscard]] const model::Control* control() const {
        if (!selection || facade.mode() == application::Mode::library) {
            return nullptr;
        }
        const auto& project = facade.project();
        const auto path = model::findControl(project, *selection);
        return path ? model::controlAt(project, *path) : nullptr;
    }

    // Learn is armed for the selected control.
    [[nodiscard]] bool armed() const {
        if (!selection || facade.mode() != application::Mode::edit) {
            return false;
        }
        const auto target = facade.learnTarget();
        return target && target->control == *selection;
    }

    foundation::Result<void> replace(const model::Control& c, std::vector<model::Binding> list) {
        return facade.execute(editing::SetBindingsCommand(c.id, std::move(list)));
    }
};

BindingEditorModel::BindingEditorModel(application::AppFacade& facade,
                                       const registry::ControlTypeRegistry& types, bool hosted)
    : impl_(std::make_unique<Impl>(Impl{facade, types, std::nullopt, hosted})) {}

BindingEditorModel::~BindingEditorModel() = default;

void BindingEditorModel::setSelection(std::optional<model::ControlId> control) {
    if (control == impl_->selection) {
        return;
    }
    cancelLearn();  // UX-LEARN-05: a selection change cancels
    impl_->selection = std::move(control);
}

std::vector<BindingEditorModel::Row> BindingEditorModel::rows() const {
    std::vector<Row> out;
    if (const auto* c = impl_->control()) {
        for (const auto& b : c->bindings) {
            out.push_back(editor::toRow(b));
        }
    }
    return out;
}

std::vector<std::string> BindingEditorModel::sources() const {
    std::vector<std::string> out;
    const auto* c = impl_->control();
    if (const auto* type = c != nullptr ? impl_->types.find(c->type) : nullptr) {
        for (const auto& ch : type->channels) {
            out.push_back(ch.name);
        }
    }
    return out;
}

foundation::Result<void> BindingEditorModel::add() {
    const auto* c = impl_->control();
    const auto* type = c != nullptr ? impl_->types.find(c->type) : nullptr;
    if (type == nullptr) {
        return noControl();
    }
    if (type->channels.empty()) {
        return foundation::Error{foundation::ErrorCategory::validation,
                                 "E_UNKNOWN_KEY",
                                 "type has no value channels",
                                 "bindings",
                                 {}};
    }
    auto list = c->bindings;
    list.push_back(editor::newBinding(impl_->facade.project(), *c, *type));
    return impl_->replace(*c, std::move(list));
}

foundation::Result<void> BindingEditorModel::update(std::size_t index, const Row& row) {
    const auto* c = impl_->control();
    if (c == nullptr) {
        return noControl();
    }
    if (index >= c->bindings.size()) {
        return foundation::Error{
            foundation::ErrorCategory::validation, "E_RANGE", "no such binding", "bindings", {}};
    }
    auto binding = editor::fromRow(row, c->bindings[index].id);
    if (!binding.ok()) {
        return std::move(binding).error();
    }
    auto list = c->bindings;
    list[index] = std::move(binding).value();
    return impl_->replace(*c, std::move(list));
}

foundation::Result<void> BindingEditorModel::remove(std::size_t index) {
    const auto* c = impl_->control();
    if (c == nullptr) {
        return noControl();
    }
    if (index >= c->bindings.size()) {
        return foundation::Error{
            foundation::ErrorCategory::validation, "E_RANGE", "no such binding", "bindings", {}};
    }
    auto list = c->bindings;
    list.erase(list.begin() + static_cast<std::ptrdiff_t>(index));
    return impl_->replace(*c, std::move(list));
}

// --- R2-06 ---

foundation::Result<void> BindingEditorModel::learn(std::optional<std::size_t> row) {
    const auto* c = impl_->control();
    if (c == nullptr) {
        return noControl();
    }
    if (row && *row >= c->bindings.size()) {
        return foundation::Error{
            foundation::ErrorCategory::validation, "E_RANGE", "no such binding", "bindings", {}};
    }
    return impl_->facade.armLearn({c->id, row});
}

void BindingEditorModel::cancelLearn() {
    if (impl_->armed()) {
        impl_->facade.cancelLearn();
    }
}

BindingEditorModel::LearnView BindingEditorModel::learnView() const {
    const auto& m = *impl_;
    const auto target = m.facade.learnTarget();
    if (!m.armed() || !target) {
        return {};
    }
    LearnView view{true, target->binding, m.facade.learnMessage()};
    if (view.text.empty()) {
        // UX-LEARN-02
        view.text = m.hosted || m.facade.inputStatus() == routing::PortStatus::connected
                        ? "Waiting for MIDI\u2026"
                        : "No MIDI input connected";
    }
    return view;
}

}  // namespace ms::presentation
