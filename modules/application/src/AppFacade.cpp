#include "ms/application/AppFacade.h"

// ponytail: contract stub, WP-08 replaces it

namespace ms::application {

namespace {
foundation::Error stub() {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "", "", {}};
}
}  // namespace

struct AppFacade::Impl {
    model::Project project;
    mapping::CompiledSurface compiled;
};

AppFacade::AppFacade(Deps /*deps*/) : impl_(std::make_unique<Impl>()) {}

AppFacade::~AppFacade() = default;

Mode AppFacade::mode() const { return Mode::library; }

foundation::Result<std::vector<storage::ProjectSummary>> AppFacade::listProjects() {
    return stub();
}

foundation::Result<model::ProjectId> AppFacade::createProject(std::string /*name*/) {
    return stub();
}

foundation::Result<void> AppFacade::openProject(const model::ProjectId& /*id*/, Mode /*target*/) {
    return stub();
}

foundation::Result<void> AppFacade::openProjectFromMemory(model::Project /*project*/,
                                                          Mode /*target*/) {
    return stub();
}

foundation::Result<void> AppFacade::deleteProject(const model::ProjectId& /*id*/) { return stub(); }

void AppFacade::closeProject() {}

const model::Project& AppFacade::project() const { return impl_->project; }

const mapping::CompiledSurface& AppFacade::compiled() const { return impl_->compiled; }

std::size_t AppFacade::currentPage() const { return 0; }

void AppFacade::setCurrentPage(std::size_t /*page*/) {}

void AppFacade::enterEdit() {}

void AppFacade::enterPerformance() {}

foundation::Result<void> AppFacade::execute(const editing::EditCommand& /*command*/,
                                            std::optional<editing::CoalesceKey> /*key*/) {
    return stub();
}

bool AppFacade::canUndo() const { return false; }

bool AppFacade::canRedo() const { return false; }

void AppFacade::undo() {}

void AppFacade::redo() {}

void AppFacade::pointer(const model::ControlId& /*control*/,
                        const control_engine::PointerEvent& /*event*/) {}

void AppFacade::frame() {}

control_engine::ControlLive AppFacade::live(const model::ControlId& /*control*/) const {
    return {};
}

std::vector<routing::EndpointInfo> AppFacade::endpoints() const { return {}; }

foundation::Result<void> AppFacade::selectInput(std::optional<routing::EndpointRef> /*e*/) {
    return stub();
}

foundation::Result<void> AppFacade::selectOutput(std::optional<routing::EndpointRef> /*e*/) {
    return stub();
}

std::optional<routing::EndpointRef> AppFacade::selectedInput() const { return std::nullopt; }

std::optional<routing::EndpointRef> AppFacade::selectedOutput() const { return std::nullopt; }

routing::PortStatus AppFacade::inputStatus() const { return routing::PortStatus::unmapped; }

routing::PortStatus AppFacade::outputStatus() const { return routing::PortStatus::unmapped; }

bool AppFacade::saveNow() { return false; }

void AppFacade::suspend() {}

void AppFacade::resume() {}

std::optional<Notice> AppFacade::takeNotice() { return std::nullopt; }

}  // namespace ms::application
