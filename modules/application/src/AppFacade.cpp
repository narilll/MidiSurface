#include "ms/application/AppFacade.h"

#include "DemoProject.h"
#include "FacadeImpl.h"

#include "ms/model/Operations.h"

#include <memory>
#include <utility>

namespace ms::application {

AppFacade::AppFacade(Deps deps) : impl_(std::make_unique<Impl>(deps)) {
    impl_->routerChanged = deps.router.changed.connect([this] { changed.emit(); });
}

AppFacade::~AppFacade() = default;

Mode AppFacade::mode() const { return impl_->mode; }

foundation::Result<std::vector<storage::ProjectSummary>> AppFacade::listProjects() {
    auto listed = impl_->deps.projects.list();
    if (impl_->seeded || !listed.ok()) {
        return listed;
    }
    impl_->seeded = true;
    if (!listed.value().empty()) {
        return listed;
    }
    if (const auto saved = impl_->deps.projects.save(createDemoProject()); !saved.ok()) {
        impl_->notice(Notice::Severity::warning,
                      "Could not create the demo project: " + saved.error().message);
        return listed;
    }
    return impl_->deps.projects.list();
}

foundation::Result<model::ProjectId> AppFacade::createProject(std::string name) {
    auto project = model::newProject(std::move(name));
    if (const auto saved = impl_->deps.projects.save(project); !saved.ok()) {
        return saved.error();
    }
    changed.emit();
    return project.id;
}

foundation::Result<void> AppFacade::openProject(const model::ProjectId& id, Mode target) {
    auto loaded = impl_->deps.projects.load(id);
    if (!loaded.ok()) {
        return std::move(loaded).error();
    }
    auto value = std::move(loaded).value();
    if (!value.warnings.empty()) {
        impl_->notice(Notice::Severity::warning, "The project opened with " +
                                                     std::to_string(value.warnings.size()) +
                                                     " warning(s).");
    }
    return openProjectFromMemory(std::move(value.project), target);
}

foundation::Result<void> AppFacade::openProjectFromMemory(model::Project project, Mode target) {
    auto& d = *impl_;
    if (target == Mode::library) {
        return appError("app.open.bad_target", "open needs Mode::edit or Mode::performance");
    }
    auto valid = model::validateProject(std::move(project));
    if (!valid.ok()) {
        return std::move(valid).error();
    }
    if (auto issues = registry::validate(valid.value(), d.deps.types);
        foundation::hasErrors(issues)) {
        auto error = appError("E_VALIDATION", "the project does not match its control types");
        error.issues = std::move(issues);
        return error;
    }
    // Events queued while no project was open are stale: the new surface starts from its
    // defaults and the next live message, not from a backlog.
    static_cast<void>(
        d.deps.router.drainInbound([&](const midi::MidiEvent& event) { d.onInbound(event); }));
    auto previous = std::move(d.history);
    d.engine.cancelAllPointers();
    d.history.emplace(std::move(valid).value(), d.deps.types);
    d.publishEmpty();
    if (auto published = d.publish(); !published.ok()) {
        d.history = std::move(previous);
        if (d.history) {
            static_cast<void>(d.publish());
        }
        return published;
    }
    d.cancelLearnInternal();
    d.page = 0;
    d.dirty = false;
    d.dirtySince.reset();
    d.setMode(target);
    changed.emit();
    return {};
}

foundation::Result<void> AppFacade::deleteProject(const model::ProjectId& id) {
    if (impl_->history && impl_->history->current().id == id) {
        impl_->dirty = false;               // ponytail: deleting the open project closes it unsaved
        static_cast<void>(closeProject());  // not dirty: cannot fail
    }
    auto removed = impl_->deps.projects.remove(id);
    if (removed.ok()) {
        changed.emit();
    }
    return removed;
}

foundation::Result<void> AppFacade::closeProject() {
    auto& d = *impl_;
    if (d.mode == Mode::library) {
        return {};
    }
    d.cancelLearnInternal();
    d.engine.cancelAllPointers();
    if (auto saved = d.save(); !saved.ok()) {
        return saved;  // the project stays open with its edits; the notice tells the user
    }
    d.history.reset();
    d.publishEmpty();
    d.dirty = false;
    d.dirtySince.reset();
    d.setMode(Mode::library);
    changed.emit();
    return {};
}

const model::Project& AppFacade::project() const { return impl_->history->current(); }

const mapping::CompiledSurface& AppFacade::compiled() const { return *impl_->compiled; }

std::size_t AppFacade::currentPage() const { return impl_->page; }

void AppFacade::setCurrentPage(std::size_t page) {
    auto& d = *impl_;
    if (!d.history || page >= d.history->current().pages.size() || page == d.page) {
        return;
    }
    d.cancelLearnInternal();
    d.engine.cancelAllPointers();
    d.page = page;
    changed.emit();
}

void AppFacade::enterEdit() {
    if (impl_->mode != Mode::performance) {
        return;
    }
    impl_->engine.cancelAllPointers();
    impl_->setMode(Mode::edit);
    changed.emit();
}

void AppFacade::enterPerformance() {
    if (impl_->mode != Mode::edit) {
        return;
    }
    impl_->cancelLearnInternal();
    static_cast<void>(impl_->save());
    impl_->setMode(Mode::performance);
    changed.emit();
}

foundation::Result<void> AppFacade::execute(const editing::EditCommand& command,
                                            std::optional<editing::CoalesceKey> key) {
    auto& d = *impl_;
    if (!d.history) {
        return appError("app.no_project", "no project is open");
    }
    if (auto applied = d.history->apply(command, key); !applied.ok()) {
        return applied;
    }
    if (auto published = d.publish(); !published.ok()) {
        // ponytail: a validated document that does not compile is a bug elsewhere; undo takes the
        // whole coalesced step back, not only this command.
        d.history->undo();
        static_cast<void>(d.publish());
        return published;
    }
    d.markDirty();
    changed.emit();
    return {};
}

bool AppFacade::canUndo() const { return impl_->history && impl_->history->canUndo(); }

bool AppFacade::canRedo() const { return impl_->history && impl_->history->canRedo(); }

void AppFacade::undo() {
    if (!canUndo()) {
        return;
    }
    impl_->history->undo();
    static_cast<void>(impl_->publish());
    impl_->markDirty();
    changed.emit();
}

void AppFacade::redo() {
    if (!canRedo()) {
        return;
    }
    impl_->history->redo();
    static_cast<void>(impl_->publish());
    impl_->markDirty();
    changed.emit();
}

void AppFacade::pointer(const model::ControlId& control,
                        const control_engine::PointerEvent& event) {
    if (impl_->mode == Mode::performance) {
        impl_->engine.pointer(control, event);
    }
}

void AppFacade::frame() {
    auto& d = *impl_;
    if (!d.history) {
        // Nothing to apply to; drain so the queues do not hold stale messages.
        static_cast<void>(
            d.deps.router.drainInbound([&](const midi::MidiEvent& event) { d.onInbound(event); }));
        d.featuresFrame();
        return;
    }
    const auto port = d.history->current().defaults.port;
    static_cast<void>(d.deps.router.drainInbound([&](const midi::MidiEvent& event) {
        d.onInbound(event);
        d.engine.applyIncoming(control_engine::InboundEvent{event, port});
    }));
    static_cast<void>(d.engine.pullFrame());
    if (d.dirty && d.dirtySince && d.deps.clock.now() - *d.dirtySince >= kAutosaveDelay) {
        static_cast<void>(d.save());
    }
    d.featuresFrame();
}

control_engine::ControlLive AppFacade::live(const model::ControlId& control) const {
    return impl_->engine.live(control);
}

std::vector<routing::EndpointInfo> AppFacade::endpoints() const {
    return impl_->deps.router.endpoints();
}

foundation::Result<void> AppFacade::selectInput(std::optional<routing::EndpointRef> e) {
    auto result = impl_->deps.router.selectInput(std::move(e));
    changed.emit();
    return result;
}

foundation::Result<void> AppFacade::selectOutput(std::optional<routing::EndpointRef> e) {
    auto result = impl_->deps.router.selectOutput(std::move(e));
    changed.emit();
    return result;
}

std::optional<routing::EndpointRef> AppFacade::selectedInput() const {
    return impl_->deps.router.selectedInput();
}

std::optional<routing::EndpointRef> AppFacade::selectedOutput() const {
    return impl_->deps.router.selectedOutput();
}

routing::PortStatus AppFacade::inputStatus() const { return impl_->deps.router.inputStatus(); }

routing::PortStatus AppFacade::outputStatus() const { return impl_->deps.router.outputStatus(); }

bool AppFacade::saveNow() { return impl_->save().ok(); }

void AppFacade::suspend() {
    impl_->engine.cancelAllPointers();
    static_cast<void>(impl_->save());
    impl_->deps.keepAwake.setKeepAwake(false);
}

void AppFacade::resume() { impl_->deps.keepAwake.setKeepAwake(impl_->mode == Mode::performance); }

std::optional<Notice> AppFacade::takeNotice() {
    if (impl_->notices.empty()) {
        return std::nullopt;
    }
    auto notice = std::move(impl_->notices.front());
    impl_->notices.pop_front();
    return notice;
}

// --- R2-04 members ---

void AppFacade::wheel(const model::ControlId& control, const control_engine::WheelEvent& event) {
    if (impl_->mode == Mode::performance) {
        impl_->engine.wheel(control, event);
    }
}

// ponytail: contract stub, R2-04 replaces it
foundation::Result<void>
AppFacade::setDefaultEndpoints(std::optional<routing::EndpointRef> /*in*/,
                               std::optional<routing::EndpointRef> /*out*/) {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "contract stub", "", {}};
}

// ponytail: contract stub, R2-04 replaces it
std::optional<routing::EndpointRef> AppFacade::defaultInput() const { return std::nullopt; }

// ponytail: contract stub, R2-04 replaces it
std::optional<routing::EndpointRef> AppFacade::defaultOutput() const { return std::nullopt; }

NetworkMidiSession& AppFacade::networkSession() { return impl_->deps.network; }

// ponytail: contract stub, R2-04 replaces it
void AppFacade::setNetworkSessionEnabled(bool /*on*/) {}

bool AppFacade::saveFailing() const { return impl_->saveFailing; }

void AppFacade::setClipboard(editing::Clipboard clipboard) {
    impl_->clipboard = std::move(clipboard);
}

const editing::Clipboard* AppFacade::clipboard() const {
    return impl_->clipboard ? &*impl_->clipboard : nullptr;
}

}  // namespace ms::application
