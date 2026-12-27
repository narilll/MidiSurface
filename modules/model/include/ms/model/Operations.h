#pragma once

#include "ms/foundation/Error.h"
#include "ms/foundation/Result.h"
#include "ms/model/Project.h"

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ms::model {

// Checks and queries over a Project (WP-03). Pure functions; thread: any.

// The cross-reference rules of DATA_MODEL.md §11.2 for the MVP subset. On any error-severity issue:
// Error{validation, ...} with every issue (JSON Pointer paths) in Error::issues. Warnings never
// fail; projectWarnings returns them.
[[nodiscard]] foundation::Result<Project> validateProject(Project draft);
[[nodiscard]] std::vector<foundation::ValidationIssue> projectWarnings(const Project& project);

// Where a control sits: page index, then the index in the page's controls, then in each
// container's children.
struct ControlPath {
    std::size_t page = 0;
    std::vector<std::size_t> indices;
    friend bool operator==(const ControlPath&, const ControlPath&) = default;
};

[[nodiscard]] std::optional<ControlPath> findControl(const Project& project, const ControlId& id);
// nullptr when the path does not resolve.
[[nodiscard]] const Control* controlAt(const Project& project, const ControlPath& path);
// Pre-order: a container before its children.
[[nodiscard]] std::vector<const Control*> controlsInDrawOrder(const Page& page);

[[nodiscard]] std::optional<Placement> placementOf(const Page& page, const LayoutVariantId& variant,
                                                   const ControlId& control);
// Replaces or adds the placement.
[[nodiscard]] Page withPlacement(Page page, const LayoutVariantId& variant,
                                 const ControlId& control, Placement placement);
// Replaces the control at `path`.
[[nodiscard]] Project withControl(Project project, const ControlPath& path, Control control);
// Removes the control, its children and their placements.
[[nodiscard]] Project withoutControl(Project project, const ControlPath& path);

// Removes the controls' entries from every preset (DATA_MODEL §8).
[[nodiscard]] Project withoutPresetEntries(Project project, const std::vector<ControlId>& controls);

// `base` plus "-<n>", the lowest n >= 1 for which `taken` is false, e.g. "knob-3".
[[nodiscard]] std::string newId(std::string_view base,
                                const std::function<bool(std::string_view)>& taken);
[[nodiscard]] ProjectId newProjectId();  // UUID v4, lower case
// Port "main", defaults {main, 1}, variant "default" 1024x768 contain, grid 8 snap on, one page
// "page-1" named "Page 1" without controls; id from newProjectId().
[[nodiscard]] Project newProject(std::string name);

}  // namespace ms::model
