#include "ms/model/Operations.h"

#include <algorithm>
#include <cstdint>
#include <random>
#include <set>
#include <string_view>
#include <utility>

namespace ms::model {

namespace {

using foundation::IssueSeverity;
using foundation::ValidationIssue;

constexpr std::size_t kMaxAncestors = 8;  // WP-03-decisions: nesting counted in ancestors

void issue(std::vector<ValidationIssue>& out, IssueSeverity severity, std::string code,
           std::string path, std::string message) {
    out.push_back({severity, std::move(code), std::move(path), std::move(message)});
}

void error(std::vector<ValidationIssue>& out, std::string code, std::string path,
           std::string message) {
    issue(out, IssueSeverity::error, std::move(code), std::move(path), std::move(message));
}

// Pre-order walk with the JSON Pointer of each control.
template <class F>
void walk(const std::vector<Control>& controls, const std::string& base, std::size_t ancestors,
          const Control* parent, F& f) {
    for (std::size_t i = 0; i < controls.size(); ++i) {
        const std::string path = base + "/" + std::to_string(i);
        f(controls[i], path, ancestors, parent);
        walk(controls[i].children, path + "/children", ancestors + 1, &controls[i], f);
    }
}

void collect(const Control& c, std::vector<const Control*>& out) {
    out.push_back(&c);
    for (const auto& child : c.children) {
        collect(child, out);
    }
}

void collectIds(const Control& c, std::set<std::string>& out) {
    out.insert(c.id.value());
    for (const auto& child : c.children) {
        collectIds(child, out);
    }
}

const Control* findIn(const std::vector<Control>& controls, const ControlId& id) {
    for (const auto& c : controls) {
        if (c.id == id) {
            return &c;
        }
        if (const auto* found = findIn(c.children, id)) {
            return found;
        }
    }
    return nullptr;
}

bool findPath(const std::vector<Control>& controls, const ControlId& id,
              std::vector<std::size_t>& indices) {
    for (std::size_t i = 0; i < controls.size(); ++i) {
        indices.push_back(i);
        if (controls[i].id == id || findPath(controls[i].children, id, indices)) {
            return true;
        }
        indices.pop_back();
    }
    return false;
}

bool anyPlacement(const Page& page, const ControlId& id) {
    return std::any_of(page.layouts.begin(), page.layouts.end(), [&](const auto& layout) {
        return std::any_of(layout.second.placements.begin(), layout.second.placements.end(),
                           [&](const auto& p) { return p.first == id; });
    });
}

const PageLayout* layoutOf(const Page& page, const LayoutVariantId& variant) {
    for (const auto& l : page.layouts) {
        if (l.first == variant) {
            return &l.second;
        }
    }
    return nullptr;
}

void checkPlacements(const Project& project, const Page& page, const std::string& pagePath,
                     std::vector<ValidationIssue>& out) {
    std::set<std::string> layoutKeys;
    for (const auto& [variantId, layout] : page.layouts) {
        const std::string lpath = pagePath + "/layouts/" + variantId.value();
        const auto variant =
            std::find_if(project.layoutVariants.begin(), project.layoutVariants.end(),
                         [&](const LayoutVariant& v) { return v.id == variantId; });
        if (variant == project.layoutVariants.end()) {
            error(out, "E_REF_VARIANT", lpath, "layout names no layout variant");
        }
        if (!layoutKeys.insert(variantId.value()).second) {
            error(out, "E_DUPLICATE_ID", lpath, "layout variant key repeated");
        }
        std::set<std::string> seen;
        for (const auto& [controlId, p] : layout.placements) {
            const std::string ppath = lpath + "/placements/" + controlId.value();
            const Control* control = findIn(page.controls, controlId);
            if (control == nullptr) {
                error(out, "E_REF_CONTROL", ppath, "placement key is not a control of this page");
                continue;
            }
            if (!seen.insert(controlId.value()).second) {
                error(out, "E_DUPLICATE_ID", ppath, "placement repeated");
                continue;
            }
            if (p.width < 1 || p.height < 1) {
                error(out, "E_RANGE", ppath, "placement size must be positive");
                continue;
            }
            // Container: the parent of `control`, found by path.
            std::vector<std::size_t> indices;
            findPath(page.controls, controlId, indices);
            if (indices.size() == 1) {
                if (variant != project.layoutVariants.end() &&
                    (p.x < 0 || p.y < 0 || p.x + p.width > variant->canvasWidth ||
                     p.y + p.height > variant->canvasHeight)) {
                    error(out, "E_PLACEMENT_OUT_OF_BOUNDS", ppath, "placement outside the canvas");
                }
                continue;
            }
            const Control* parent = &page.controls[indices[0]];
            for (std::size_t k = 1; k + 1 < indices.size(); ++k) {
                parent = &parent->children[indices[k]];
            }
            const auto parentPlacement =
                std::find_if(layout.placements.begin(), layout.placements.end(),
                             [&](const auto& e) { return e.first == parent->id; });
            if (parentPlacement == layout.placements.end()) {
                error(out, "E_PLACEMENT_PARENT_MISSING", ppath,
                      "child placed where its container is not");
            } else if (p.x < 0 || p.y < 0 || p.x + p.width > parentPlacement->second.width ||
                       p.y + p.height > parentPlacement->second.height) {
                error(out, "E_PLACEMENT_OUT_OF_BOUNDS", ppath, "placement outside its container");
            }
        }
    }
}

}  // namespace

foundation::Result<Project> validateProject(Project draft) {
    std::vector<ValidationIssue> issues;

    std::set<std::string> seen;
    for (std::size_t i = 0; i < draft.ports.size(); ++i) {
        if (!seen.insert(draft.ports[i].id.value()).second) {
            error(issues, "E_DUPLICATE_ID", "/ports/" + std::to_string(i) + "/id",
                  "port id repeated");
        }
    }
    const bool portKnown = std::any_of(draft.ports.begin(), draft.ports.end(),
                                       [&](const auto& p) { return p.id == draft.defaults.port; });
    if (!portKnown) {
        error(issues, "E_REF_PORT", "/defaults/port", "defaults.port names no declared port");
    }
    seen.clear();
    for (std::size_t i = 0; i < draft.layoutVariants.size(); ++i) {
        if (!seen.insert(draft.layoutVariants[i].id.value()).second) {
            error(issues, "E_DUPLICATE_ID", "/layoutVariants/" + std::to_string(i) + "/id",
                  "layout variant id repeated");
        }
    }
    std::set<std::string> pageIds;
    std::set<std::string> controlIds;  // project-wide (WP-03-decisions)
    for (std::size_t p = 0; p < draft.pages.size(); ++p) {
        const Page& page = draft.pages[p];
        const std::string pagePath = "/pages/" + std::to_string(p);
        if (!pageIds.insert(page.id.value()).second) {
            error(issues, "E_DUPLICATE_ID", pagePath + "/id", "page id repeated");
        }
        auto check = [&](const Control& c, const std::string& path, std::size_t ancestors,
                         const Control*) {
            if (!controlIds.insert(c.id.value()).second) {
                error(issues, "E_DUPLICATE_ID", path + "/id", "control id repeated");
            }
            if (ancestors > kMaxAncestors) {
                error(issues, "E_NESTING_TOO_DEEP", path, "group nesting deeper than 8");
            }
            std::set<std::string> bindingIds;
            for (std::size_t b = 0; b < c.bindings.size(); ++b) {
                if (!bindingIds.insert(c.bindings[b].id.value()).second) {
                    error(issues, "E_DUPLICATE_ID", path + "/bindings/" + std::to_string(b) + "/id",
                          "binding id repeated");
                }
            }
        };
        walk(page.controls, pagePath + "/controls", 0, nullptr, check);
        checkPlacements(draft, page, pagePath, issues);
    }

    if (foundation::hasErrors(issues)) {
        foundation::Error e{foundation::ErrorCategory::validation, issues.front().code,
                            issues.front().message, issues.front().path, std::move(issues)};
        return e;
    }
    return draft;
}

std::vector<ValidationIssue> projectWarnings(const Project& project) {
    std::vector<ValidationIssue> out;
    for (std::size_t p = 0; p < project.pages.size(); ++p) {
        const Page& page = project.pages[p];
        const std::string pagePath = "/pages/" + std::to_string(p);
        for (const auto& v : project.layoutVariants) {
            if (layoutOf(page, v.id) == nullptr) {
                issue(out, IssueSeverity::warning, "W_PAGE_LAYOUT_MISSING",
                      pagePath + "/layouts/" + v.id.value(), "page has no layout for the variant");
            }
        }
        auto check = [&](const Control& c, const std::string& path, std::size_t, const Control*) {
            if (!anyPlacement(page, c.id)) {
                issue(out, IssueSeverity::warning, "W_CONTROL_UNPLACED", path,
                      "control is placed in no variant");
            }
        };
        walk(page.controls, pagePath + "/controls", 0, nullptr, check);
    }
    return out;
}

std::optional<ControlPath> findControl(const Project& project, const ControlId& id) {
    for (std::size_t p = 0; p < project.pages.size(); ++p) {
        ControlPath path{p, {}};
        if (findPath(project.pages[p].controls, id, path.indices)) {
            return path;
        }
    }
    return std::nullopt;
}

const Control* controlAt(const Project& project, const ControlPath& path) {
    if (path.page >= project.pages.size() || path.indices.empty()) {
        return nullptr;
    }
    const std::vector<Control>* level = &project.pages[path.page].controls;
    const Control* c = nullptr;
    for (const std::size_t i : path.indices) {
        if (i >= level->size()) {
            return nullptr;
        }
        c = &(*level)[i];
        level = &c->children;
    }
    return c;
}

std::vector<const Control*> controlsInDrawOrder(const Page& page) {
    std::vector<const Control*> out;
    for (const auto& c : page.controls) {
        collect(c, out);
    }
    return out;
}

std::optional<Placement> placementOf(const Page& page, const LayoutVariantId& variant,
                                     const ControlId& control) {
    if (const auto* layout = layoutOf(page, variant)) {
        for (const auto& [id, p] : layout->placements) {
            if (id == control) {
                return p;
            }
        }
    }
    return std::nullopt;
}

Page withPlacement(Page page, const LayoutVariantId& variant, const ControlId& control,
                   Placement placement) {
    auto layout = std::find_if(page.layouts.begin(), page.layouts.end(),
                               [&](const auto& l) { return l.first == variant; });
    if (layout == page.layouts.end()) {
        page.layouts.emplace_back(variant, PageLayout{});
        layout = std::prev(page.layouts.end());
    }
    auto& placements = layout->second.placements;
    const auto it = std::find_if(placements.begin(), placements.end(),
                                 [&](const auto& e) { return e.first == control; });
    if (it != placements.end()) {
        it->second = placement;
    } else {
        placements.emplace_back(control, placement);
    }
    return page;
}

Project withControl(Project project, const ControlPath& path, Control control) {
    if (path.page >= project.pages.size() || path.indices.empty()) {
        return project;
    }
    std::vector<Control>* level = &project.pages[path.page].controls;
    for (std::size_t k = 0; k < path.indices.size(); ++k) {
        if (path.indices[k] >= level->size()) {
            return project;
        }
        Control& c = (*level)[path.indices[k]];
        if (k + 1 == path.indices.size()) {
            c = std::move(control);
            return project;
        }
        level = &c.children;
    }
    return project;
}

Project withoutControl(Project project, const ControlPath& path) {
    const Control* target = controlAt(project, path);
    if (target == nullptr) {
        return project;
    }
    std::set<std::string> removed;
    collectIds(*target, removed);
    Page& page = project.pages[path.page];
    std::vector<Control>* level = &page.controls;
    for (std::size_t k = 0; k + 1 < path.indices.size(); ++k) {
        level = &(*level)[path.indices[k]].children;
    }
    level->erase(level->begin() + static_cast<std::ptrdiff_t>(path.indices.back()));
    for (auto& layout : page.layouts) {
        std::erase_if(layout.second.placements,
                      [&](const auto& e) { return removed.contains(e.first.value()); });
    }
    std::vector<ControlId> ids;
    for (const auto& id : removed) {
        ids.emplace_back(id);
    }
    return withoutPresetEntries(std::move(project), ids);
}

Project withoutPresetEntries(Project project, const std::vector<ControlId>& controls) {
    for (auto& preset : project.presets) {
        std::erase_if(preset.values, [&](const PresetEntry& e) {
            return std::find(controls.begin(), controls.end(), e.control) != controls.end();
        });
    }
    return project;
}

std::string newId(std::string_view base, const std::function<bool(std::string_view)>& taken) {
    for (std::size_t n = 1;; ++n) {
        std::string candidate = std::string{base} + "-" + std::to_string(n);
        if (!taken(candidate)) {
            return candidate;
        }
    }
}

ProjectId newProjectId() {
    static constexpr std::string_view kHex = "0123456789abcdef";
    std::random_device rd;
    std::mt19937_64 gen{(static_cast<std::uint64_t>(rd()) << 32) ^ rd()};
    std::string s(36, '-');
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            continue;
        }
        s[i] = kHex.at(gen() & 0xF);
    }
    s[14] = '4';
    s[19] = kHex.at(8 + (gen() & 0x3));
    return ProjectId{s};
}

Project newProject(std::string name) {
    Project p;
    p.id = newProjectId();
    p.meta.name = std::move(name);
    p.ports.push_back({LogicalPortId{"main"}, "Main"});
    p.defaults = {LogicalPortId{"main"}, 1};
    LayoutVariant v;
    v.id = LayoutVariantId{"default"};
    v.name = "Default";
    v.canvasWidth = 1024;
    v.canvasHeight = 768;
    v.fit = FitMode::contain;
    v.grid = {8, true};
    p.layoutVariants.push_back(std::move(v));
    Page page;
    page.id = PageId{"page-1"};
    page.name = "Page 1";
    p.pages.push_back(std::move(page));
    return p;
}

}  // namespace ms::model
