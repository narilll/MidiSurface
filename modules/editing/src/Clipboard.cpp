#include "ms/editing/Clipboard.h"

#include "ms/editing/Commands.h"

#include <utility>

namespace ms::editing {

// ponytail: contract stub, R2-03 replaces it
Clipboard copyControls(const model::Project& /*project*/, const model::PageId& /*page*/,
                       const model::LayoutVariantId& /*variant*/,
                       const std::vector<model::ControlId>& /*controls*/) {
    return {};
}

PasteControlsCommand::PasteControlsCommand(Clipboard clipboard, model::PageId page,
                                           model::LayoutVariantId variant, std::int32_t offset)
    : clipboard_(std::move(clipboard)), page_(std::move(page)), variant_(std::move(variant)),
      offset_(offset) {}

// ponytail: contract stub, R2-03 replaces it
foundation::Result<model::Project>
PasteControlsCommand::apply(const model::Project& /*project*/) const {
    static_cast<void>(offset_);
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "contract stub", "", {}};
}

}  // namespace ms::editing
