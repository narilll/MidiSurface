#pragma once

#include "ms/model/Project.h"

#include <utility>
#include <vector>

namespace ms::editing {

// Copied controls (R2-03, T-123): top-level controls with their children and bindings, and the
// placements of the controls and of their children in the source variant. Thread: main.
struct Clipboard {
    std::vector<model::Control> controls;
    std::vector<std::pair<model::ControlId, model::Placement>> placements;  // controls and children
    friend bool operator==(const Clipboard&, const Clipboard&) = default;
};

// The listed top-level controls of `page`, in page order, with their placements in `variant`.
[[nodiscard]] Clipboard copyControls(const model::Project& project, const model::PageId& page,
                                     const model::LayoutVariantId& variant,
                                     const std::vector<model::ControlId>& controls);

}  // namespace ms::editing
