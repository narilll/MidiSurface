#pragma once

#include "ms/application/KeepAwake.h"
#include "ms/control_engine/BehaviorRegistry.h"
#include "ms/control_engine/Engine.h"
#include "ms/control_engine/InputEvents.h"
#include "ms/editing/EditCommand.h"
#include "ms/foundation/Clock.h"
#include "ms/foundation/Result.h"
#include "ms/foundation/Signal.h"
#include "ms/mapping/CompiledSurface.h"
#include "ms/model/Project.h"
#include "ms/registry/ControlTypeRegistry.h"
#include "ms/routing/MidiPorts.h"
#include "ms/routing/Router.h"
#include "ms/storage/ProjectRepository.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace ms::application {

// Fast track: an enum instead of a variant of state objects.
enum class Mode : std::uint8_t { library, edit, performance };

struct Notice {
    enum class Severity : std::uint8_t { info, warning, error };
    Severity severity = Severity::info;
    std::string text;  // English, shown as is
    friend bool operator==(const Notice&, const Notice&) = default;
};

// The one entry point of the presentation layer (WP-08): modes, library, session with undo
// history, engine, connections, autosave. Every operation: Thread: main.
class AppFacade {
public:
    // Everything referenced outlives the facade.
    struct Deps {
        storage::ProjectRepository& projects;
        routing::Router& router;
        const registry::ControlTypeRegistry& types;
        const control_engine::BehaviorRegistry& behaviors;
        const foundation::Clock& clock;
        KeepAwake& keepAwake;
    };

    explicit AppFacade(Deps deps);
    ~AppFacade();
    AppFacade(const AppFacade&) = delete;
    AppFacade& operator=(const AppFacade&) = delete;
    AppFacade(AppFacade&&) = delete;
    AppFacade& operator=(AppFacade&&) = delete;

    [[nodiscard]] Mode mode() const;

    // Library. listProjects seeds the "Demo" project when the library is empty.
    [[nodiscard]] foundation::Result<std::vector<storage::ProjectSummary>> listProjects();
    [[nodiscard]] foundation::Result<model::ProjectId> createProject(std::string name);
    // target: Mode::edit or Mode::performance. Validates, compiles, publishes to the engine.
    [[nodiscard]] foundation::Result<void> openProject(const model::ProjectId& id, Mode target);
    [[nodiscard]] foundation::Result<void> openProjectFromMemory(model::Project project,
                                                                 Mode target);
    [[nodiscard]] foundation::Result<void> deleteProject(const model::ProjectId& id);
    // Saves when dirty, then Mode::library. A failed save keeps the project open and returns
    // the error (a notice is queued too).
    [[nodiscard]] foundation::Result<void> closeProject();

    // Precondition: mode() != Mode::library.
    [[nodiscard]] const model::Project& project() const;
    [[nodiscard]] const mapping::CompiledSurface& compiled() const;
    [[nodiscard]] std::size_t currentPage() const;
    void setCurrentPage(std::size_t page);  // cancels every pointer

    void enterEdit();
    void enterPerformance();  // saves when dirty; keep-awake on while in performance

    // Edit session: recompiles and republishes after each change; values kept by control and
    // channel.
    [[nodiscard]] foundation::Result<void> execute(const editing::EditCommand& command,
                                                   std::optional<editing::CoalesceKey> key = {});
    [[nodiscard]] bool canUndo() const;
    [[nodiscard]] bool canRedo() const;
    void undo();
    void redo();

    // Performance input; `event` is control-local.
    void pointer(const model::ControlId& control, const control_engine::PointerEvent& event);
    // Once per display frame in edit and performance: drains inbound MIDI into the engine, pulls
    // the engine frame, autosaves 2 s after the first unsaved edit.
    void frame();
    [[nodiscard]] control_engine::ControlLive live(const model::ControlId& control) const;

    // Connections, as Router (routing/Router.h).
    [[nodiscard]] std::vector<routing::EndpointInfo> endpoints() const;
    [[nodiscard]] foundation::Result<void> selectInput(std::optional<routing::EndpointRef> e);
    [[nodiscard]] foundation::Result<void> selectOutput(std::optional<routing::EndpointRef> e);
    [[nodiscard]] std::optional<routing::EndpointRef> selectedInput() const;
    [[nodiscard]] std::optional<routing::EndpointRef> selectedOutput() const;
    [[nodiscard]] routing::PortStatus inputStatus() const;
    [[nodiscard]] routing::PortStatus outputStatus() const;

    // false and a notice on failure; retries while failing add no further notice.
    [[nodiscard]] bool saveNow();
    void suspend();  // saves; app goes to the background
    void resume();
    // The oldest notice not yet taken.
    [[nodiscard]] std::optional<Notice> takeNotice();

    foundation::Signal<> changed;  // mode, project, page, history or connections changed

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ms::application
