#pragma once

#include "ms/editing/EditCommand.h"
#include "ms/foundation/Result.h"
#include "ms/model/Project.h"
#include "ms/registry/ControlTypeRegistry.h"

#include <memory>
#include <optional>

namespace ms::editing {

// Undo/redo over immutable documents (WP-03): at least 100 steps, a new command clears redo.
// Thread: main.
class DocumentHistory {
public:
    // `types` outlives the history.
    DocumentHistory(model::Project root, const registry::ControlTypeRegistry& types);
    ~DocumentHistory();
    DocumentHistory(const DocumentHistory&) = delete;
    DocumentHistory& operator=(const DocumentHistory&) = delete;
    DocumentHistory(DocumentHistory&&) noexcept;
    DocumentHistory& operator=(DocumentHistory&&) noexcept;

    [[nodiscard]] const model::Project& current() const;
    // Applies the command, then model::validateProject and registry::validate; on any error the
    // history is unchanged and the error returned. Same `key` as the previous apply: one undo step.
    [[nodiscard]] foundation::Result<void> apply(const EditCommand& command,
                                                 std::optional<CoalesceKey> key = {});
    [[nodiscard]] bool canUndo() const;
    [[nodiscard]] bool canRedo() const;
    void undo();  // no-op when !canUndo()
    void redo();  // no-op when !canRedo()

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ms::editing
