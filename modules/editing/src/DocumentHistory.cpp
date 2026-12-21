#include "ms/editing/DocumentHistory.h"

#include <utility>

// ponytail: contract stub, WP-03 replaces it

namespace ms::editing {

struct DocumentHistory::Impl {
    model::Project current;
};

DocumentHistory::DocumentHistory(model::Project root, const registry::ControlTypeRegistry& /*t*/)
    : impl_(std::make_unique<Impl>(Impl{std::move(root)})) {}

DocumentHistory::~DocumentHistory() = default;
DocumentHistory::DocumentHistory(DocumentHistory&&) noexcept = default;
DocumentHistory& DocumentHistory::operator=(DocumentHistory&&) noexcept = default;

const model::Project& DocumentHistory::current() const { return impl_->current; }

foundation::Result<void> DocumentHistory::apply(const EditCommand& /*command*/,
                                                std::optional<CoalesceKey> /*key*/) {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "", "", {}};
}

bool DocumentHistory::canUndo() const { return false; }

bool DocumentHistory::canRedo() const { return false; }

void DocumentHistory::undo() {}

void DocumentHistory::redo() {}

}  // namespace ms::editing
