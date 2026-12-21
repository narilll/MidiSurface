#include "ms/editing/DocumentHistory.h"

#include "ms/model/Operations.h"

#include <utility>
#include <vector>

namespace ms::editing {

namespace {
constexpr std::size_t kMaxSteps = 200;  // spec: at least 100
}

struct DocumentHistory::Impl {
    model::Project current;
    const registry::ControlTypeRegistry* types;
    std::vector<model::Project> undo;
    std::vector<model::Project> redo;
    std::optional<CoalesceKey> lastKey;
};

DocumentHistory::DocumentHistory(model::Project root, const registry::ControlTypeRegistry& types)
    : impl_(std::make_unique<Impl>(Impl{std::move(root), &types, {}, {}, {}})) {}

DocumentHistory::~DocumentHistory() = default;
DocumentHistory::DocumentHistory(DocumentHistory&&) noexcept = default;
DocumentHistory& DocumentHistory::operator=(DocumentHistory&&) noexcept = default;

const model::Project& DocumentHistory::current() const { return impl_->current; }

foundation::Result<void> DocumentHistory::apply(const EditCommand& command,
                                                std::optional<CoalesceKey> key) {
    auto applied = command.apply(impl_->current);
    if (!applied.ok()) {
        return std::move(applied).error();
    }
    auto issues = registry::validate(applied.value(), *impl_->types);
    auto validated = model::validateProject(std::move(applied).value());
    if (!validated.ok()) {
        auto e = std::move(validated).error();
        e.issues.insert(e.issues.end(), issues.begin(), issues.end());
        return e;
    }
    if (foundation::hasErrors(issues)) {
        return foundation::Error{foundation::ErrorCategory::validation, issues.front().code,
                                 issues.front().message, issues.front().path, std::move(issues)};
    }
    const bool merge = key && impl_->lastKey == key && !impl_->undo.empty();
    if (!merge) {
        impl_->undo.push_back(std::move(impl_->current));
        if (impl_->undo.size() > kMaxSteps) {
            impl_->undo.erase(impl_->undo.begin());
        }
    }
    impl_->current = std::move(validated).value();
    impl_->redo.clear();
    impl_->lastKey = key;
    return {};
}

bool DocumentHistory::canUndo() const { return !impl_->undo.empty(); }

bool DocumentHistory::canRedo() const { return !impl_->redo.empty(); }

void DocumentHistory::undo() {
    if (!canUndo()) {
        return;
    }
    impl_->redo.push_back(std::move(impl_->current));
    impl_->current = std::move(impl_->undo.back());
    impl_->undo.pop_back();
    impl_->lastKey.reset();
}

void DocumentHistory::redo() {
    if (!canRedo()) {
        return;
    }
    impl_->undo.push_back(std::move(impl_->current));
    impl_->current = std::move(impl_->redo.back());
    impl_->redo.pop_back();
    impl_->lastKey.reset();
}

}  // namespace ms::editing
