#include "ms/layout/Layout.h"

#include <algorithm>
#include <cmath>
#include <ranges>

namespace ms::layout {

namespace {

const model::PageLayout* findLayout(const model::Page& page, const model::LayoutVariantId& id) {
    for (const auto& [vid, layout] : page.layouts) {
        if (vid == id) {
            return &layout;
        }
    }
    return nullptr;
}

const model::Placement* findPlacement(const model::PageLayout& layout, const model::ControlId& id) {
    for (const auto& [cid, placement] : layout.placements) {
        if (cid == id) {
            return &placement;
        }
    }
    return nullptr;
}

// Pre-order walk; a control without a placement is omitted with its subtree.
void walk(const std::vector<model::Control>& controls, const model::PageLayout& layout,
          foundation::Point origin, const ResolvedLayout& frame, std::size_t depth,
          std::vector<ResolvedControl>& out) {
    for (const auto& control : controls) {
        const auto* p = findPlacement(layout, control.id);
        if (p == nullptr) {
            continue;
        }
        const foundation::Point abs{origin.x + static_cast<float>(p->x),
                                    origin.y + static_cast<float>(p->y)};
        out.push_back({control.id,
                       {frame.canvasRect.x + (abs.x * frame.scaleX),
                        frame.canvasRect.y + (abs.y * frame.scaleY),
                        static_cast<float>(p->width) * frame.scaleX,
                        static_cast<float>(p->height) * frame.scaleY},
                       depth});
        walk(control.children, layout, abs, frame, depth + 1, out);
    }
}

}  // namespace

ResolvedLayout resolvePage(const model::Project& project, std::size_t page,
                           const model::LayoutVariantId& variant, foundation::Size viewport) {
    if (page >= project.pages.size()) {
        return {};
    }
    const model::LayoutVariant* v = nullptr;
    for (const auto& candidate : project.layoutVariants) {
        if (candidate.id == variant) {
            v = &candidate;
        }
    }
    if (v == nullptr || v->canvasWidth <= 0 || v->canvasHeight <= 0) {
        return {};
    }
    const auto cw = static_cast<float>(v->canvasWidth);
    const auto ch = static_cast<float>(v->canvasHeight);
    ResolvedLayout result;
    if (v->fit == model::FitMode::stretch) {
        result.scaleX = viewport.width / cw;
        result.scaleY = viewport.height / ch;
        result.canvasRect = {0, 0, viewport.width, viewport.height};
    } else {
        const float s = std::min(viewport.width / cw, viewport.height / ch);
        result.scaleX = s;
        result.scaleY = s;
        result.canvasRect = {(viewport.width - (cw * s)) / 2, (viewport.height - (ch * s)) / 2,
                             cw * s, ch * s};
    }
    const auto& pg = project.pages[page];
    if (const auto* layout = findLayout(pg, variant)) {
        walk(pg.controls, *layout, {0, 0}, result, 0, result.controls);
    }
    return result;
}

std::optional<model::ControlId> hitTest(const ResolvedLayout& layout,
                                        foundation::Point viewportPoint) {
    for (const auto& control : std::views::reverse(layout.controls)) {
        if (control.frame.contains(viewportPoint)) {
            return control.id;
        }
    }
    return std::nullopt;
}

foundation::Point toCanvas(const ResolvedLayout& layout, foundation::Point viewportPoint) {
    if (layout.scaleX == 0 || layout.scaleY == 0) {
        return {};
    }
    return {(viewportPoint.x - layout.canvasRect.x) / layout.scaleX,
            (viewportPoint.y - layout.canvasRect.y) / layout.scaleY};
}

std::int32_t snapToGrid(std::int32_t value, std::int32_t grid) {
    if (grid <= 0) {
        return value;
    }
    // Nearest multiple, ties away from zero for positives (floor division keeps negatives sane).
    const auto q = static_cast<std::int32_t>(
        std::floor((static_cast<double>(value) / static_cast<double>(grid)) + 0.5));
    return q * grid;
}

}  // namespace ms::layout
