#include "ms/layout/Layout.h"

// ponytail: contract stub, WP-04 replaces it

namespace ms::layout {

ResolvedLayout resolvePage(const model::Project& /*project*/, std::size_t /*page*/,
                           const model::LayoutVariantId& /*variant*/,
                           foundation::Size /*viewport*/) {
    return {};
}

std::optional<model::ControlId> hitTest(const ResolvedLayout& /*layout*/,
                                        foundation::Point /*viewportPoint*/) {
    return std::nullopt;
}

foundation::Point toCanvas(const ResolvedLayout& /*layout*/, foundation::Point viewportPoint) {
    return viewportPoint;
}

std::int32_t snapToGrid(std::int32_t value, std::int32_t /*grid*/) { return value; }

}  // namespace ms::layout
