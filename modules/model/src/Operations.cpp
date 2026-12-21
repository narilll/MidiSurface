#include "ms/model/Operations.h"

// ponytail: contract stub, WP-03 replaces it

namespace ms::model {

namespace {
foundation::Error stub() {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "", "", {}};
}
}  // namespace

foundation::Result<Project> validateProject(Project /*draft*/) { return stub(); }

std::vector<foundation::ValidationIssue> projectWarnings(const Project& /*project*/) { return {}; }

std::optional<ControlPath> findControl(const Project& /*project*/, const ControlId& /*id*/) {
    return std::nullopt;
}

const Control* controlAt(const Project& /*project*/, const ControlPath& /*path*/) {
    return nullptr;
}

std::vector<const Control*> controlsInDrawOrder(const Page& /*page*/) { return {}; }

std::optional<Placement> placementOf(const Page& /*page*/, const LayoutVariantId& /*variant*/,
                                     const ControlId& /*control*/) {
    return std::nullopt;
}

Page withPlacement(Page page, const LayoutVariantId& /*variant*/, const ControlId& /*control*/,
                   Placement /*placement*/) {
    return page;
}

Project withControl(Project project, const ControlPath& /*path*/, Control /*control*/) {
    return project;
}

Project withoutControl(Project project, const ControlPath& /*path*/) { return project; }

std::string newId(std::string_view /*base*/,
                  const std::function<bool(std::string_view)>& /*taken*/) {
    return {};
}

ProjectId newProjectId() { return {}; }

Project newProject(std::string /*name*/) { return {}; }

}  // namespace ms::model
