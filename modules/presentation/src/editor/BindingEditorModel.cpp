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

    [[nodiscard]] const model::Control* control() const {
        if (!selection || facade.mode() == application::Mode::library) {
            return nullptr;
        }
        const auto& project = facade.project();
        const auto path = model::findControl(project, *selection);
        return path ? model::controlAt(project, *path) : nullptr;
    }

    foundation::Result<void> replace(const model::Control& c, std::vector<model::Binding> list) {
        return facade.execute(editing::SetBindingsCommand(c.id, std::move(list)));
    }
};

BindingEditorModel::BindingEditorModel(application::AppFacade& facade,
                                       const registry::ControlTypeRegistry& types)
    : impl_(std::make_unique<Impl>(Impl{facade, types, std::nullopt})) {}

BindingEditorModel::~BindingEditorModel() = default;

void BindingEditorModel::setSelection(std::optional<model::ControlId> control) {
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

// ponytail: contract stub, R2-06 replaces it
foundation::Result<void> BindingEditorModel::learn(std::optional<std::size_t> /*row*/) {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "contract stub", "", {}};
}

// ponytail: contract stub, R2-06 replaces it
void BindingEditorModel::cancelLearn() {}

// ponytail: contract stub, R2-06 replaces it
BindingEditorModel::LearnView BindingEditorModel::learnView() const { return {}; }

}  // namespace ms::presentation
