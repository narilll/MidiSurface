#pragma once

#include "ms/foundation/Result.h"
#include "ms/model/Project.h"

#include <cstdint>
#include <string_view>

namespace ms::editing {

// Document → new document (ARCHITECTURE.md §7.4). Commands are immutable values; apply never
// changes its input. Thread: main.
class EditCommand {
public:
    EditCommand() = default;
    EditCommand(const EditCommand&) = default;
    EditCommand& operator=(const EditCommand&) = default;
    EditCommand(EditCommand&&) = default;
    EditCommand& operator=(EditCommand&&) = default;
    virtual ~EditCommand() = default;

    [[nodiscard]] virtual foundation::Result<model::Project>
    apply(const model::Project& project) const = 0;
    [[nodiscard]] virtual std::string_view name() const noexcept = 0;  // for undo menu text keys
};

// Consecutive applies with the same key merge into one undo step (one per gesture).
using CoalesceKey = std::uint64_t;

}  // namespace ms::editing
