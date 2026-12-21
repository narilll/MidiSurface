#include "ms/editing/Clipboard.h"

#include "ms/editing/Commands.h"
#include "ms/model/Operations.h"

#include <algorithm>
#include <set>
#include <utility>

namespace ms::editing {

namespace {

void collectPlacements(const model::Page& page, const model::LayoutVariantId& variant,
                       const model::Control& c,
                       std::vector<std::pair<model::ControlId, model::Placement>>& out) {
    if (const auto pl = model::placementOf(page, variant, c.id)) {
        out.emplace_back(c.id, *pl);
    }
    for (const auto& child : c.children) {
        collectPlacements(page, variant, child, out);
    }
}

void collectIds(const model::Control& c, std::set<std::string>& ids) {
    ids.insert(c.id.value());
    for (const auto& child : c.children) {
        collectIds(child, ids);
    }
}

// Gives `c` and its children fresh ids; `renamed` maps old to new.
void remap(model::Control& c, std::set<std::string>& taken,
           std::vector<std::pair<model::ControlId, model::ControlId>>& renamed) {
    const auto old = c.id;
    // base: the type id, as newControl does
    c.id = model::ControlId{
        model::newId(c.type, [&](std::string_view s) { return taken.contains(std::string{s}); })};
    taken.insert(c.id.value());
    renamed.emplace_back(old, c.id);
    for (auto& child : c.children) {
        remap(child, taken, renamed);
    }
}

}  // namespace

Clipboard copyControls(const model::Project& project, const model::PageId& page,
                       const model::LayoutVariantId& variant,
                       const std::vector<model::ControlId>& controls) {
    Clipboard out;
    const auto pg = std::find_if(project.pages.begin(), project.pages.end(),
                                 [&](const auto& p) { return p.id == page; });
    if (pg == project.pages.end()) {
        return out;
    }
    for (const auto& c : pg->controls) {  // page order
        if (std::find(controls.begin(), controls.end(), c.id) != controls.end()) {
            out.controls.push_back(c);
            collectPlacements(*pg, variant, c, out.placements);
        }
    }
    return out;
}

PasteControlsCommand::PasteControlsCommand(Clipboard clipboard, model::PageId page,
                                           model::LayoutVariantId variant, std::int32_t offset)
    : clipboard_(std::move(clipboard)), page_(std::move(page)), variant_(std::move(variant)),
      offset_(offset) {}

foundation::Result<model::Project>
PasteControlsCommand::apply(const model::Project& project) const {
    const auto fail = [](std::string code, std::string msg) {
        return foundation::Error{
            foundation::ErrorCategory::validation, std::move(code), std::move(msg), "", {}};
    };
    model::Project out = project;
    const auto page = std::find_if(out.pages.begin(), out.pages.end(),
                                   [&](const auto& p) { return p.id == page_; });
    if (page == out.pages.end()) {
        return fail("edit.unknown_page", "no page '" + page_.value() + "'");
    }
    const auto variant = std::find_if(out.layoutVariants.begin(), out.layoutVariants.end(),
                                      [&](const auto& v) { return v.id == variant_; });
    if (variant == out.layoutVariants.end()) {
        return fail("edit.unknown_variant", "no layout variant '" + variant_.value() + "'");
    }
    const auto placementIn = [&](const model::ControlId& id) -> const model::Placement* {
        for (const auto& [cid, pl] : clipboard_.placements) {
            if (cid == id) {
                return &pl;
            }
        }
        return nullptr;
    };

    // Shift of the whole pasted set: offset, pulled back so the bounding box stays in the canvas.
    std::int32_t minX = 0;
    std::int32_t minY = 0;
    std::int32_t maxX = 0;
    std::int32_t maxY = 0;
    bool first = true;
    for (const auto& c : clipboard_.controls) {
        if (const auto* pl = placementIn(c.id)) {
            minX = first ? pl->x : std::min(minX, pl->x);
            minY = first ? pl->y : std::min(minY, pl->y);
            maxX = first ? pl->x + pl->width : std::max(maxX, pl->x + pl->width);
            maxY = first ? pl->y + pl->height : std::max(maxY, pl->y + pl->height);
            first = false;
        }
    }
    std::int32_t dx = offset_;
    std::int32_t dy = offset_;
    if (!first) {
        dx = std::min(dx, variant->canvasWidth - maxX);  // pull back from right/bottom edge
        dy = std::min(dy, variant->canvasHeight - maxY);
        dx = std::max(dx, -minX);  // then keep the left/top edge in
        dy = std::max(dy, -minY);
    }

    std::set<std::string> taken;
    for (const auto& pg : out.pages) {
        for (const auto& c : pg.controls) {
            collectIds(c, taken);
        }
    }
    for (const auto& original : clipboard_.controls) {
        model::Control c = original;
        std::vector<std::pair<model::ControlId, model::ControlId>> renamed;
        remap(c, taken, renamed);
        for (const auto& [oldId, newId] : renamed) {
            if (const auto* pl = placementIn(oldId)) {
                model::Placement placed = *pl;
                if (oldId == original.id) {  // children stay relative to their container
                    placed.x += dx;
                    placed.y += dy;
                }
                *page = model::withPlacement(std::move(*page), variant_, newId, placed);
            }
        }
        page->controls.push_back(std::move(c));
    }
    return out;
}

}  // namespace ms::editing
