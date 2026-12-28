#pragma once

#include "ms/application/Haptics.h"
#include "ms/application/KeepAwake.h"
#include "ms/application/NetworkMidiSession.h"
#include "ms/control_engine/BehaviorRegistry.h"
#include "ms/control_engine/Engine.h"
#include "ms/control_engine/InputEvents.h"
#include "ms/editing/Clipboard.h"
#include "ms/editing/EditCommand.h"
#include "ms/foundation/Clock.h"
#include "ms/foundation/Error.h"
#include "ms/foundation/Result.h"
#include "ms/foundation/Signal.h"
#include "ms/foundation/TimePoint.h"
#include "ms/mapping/CompiledSurface.h"
#include "ms/midi/MidiEvent.h"
#include "ms/model/Project.h"
#include "ms/registry/ControlTypeRegistry.h"
#include "ms/routing/MidiPorts.h"
#include "ms/routing/Router.h"
#include "ms/storage/ProjectRepository.h"
#include "ms/storage/RuntimeStateStore.h"
#include "ms/storage/SettingsStore.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ms::application {

// meta.author of the built-in projects (UX-LIB-18): the library tags them "BUILT-IN".
inline constexpr const char* kBuiltinAuthor = "MidiSurface";

// Ids of the built-in projects, in seeding order. The plug-in root marks them seeded (the app
// seeds the shared library); AppFacade's seeding table uses the same names.
inline constexpr std::array<const char*, 3> kBuiltinProjectIds{"midi-mixer", "live-set", "reason"};

// Fast track: an enum instead of a variant of state objects.
enum class Mode : std::uint8_t { library, edit, performance };

struct Notice {
    enum class Severity : std::uint8_t { info, warning, error };
    Severity severity = Severity::info;
    std::string text;  // English, shown as is
    std::string code;  // UI_UX_SPEC §11.6 code, e.g. "saveFailed"; "" when none
    friend bool operator==(const Notice&, const Notice&) = default;
};

// The last device arrival or removal (UX-NOTE-03): "<name> connected" / "<name> disconnected".
struct DeviceEvent {
    std::string text;
    foundation::TimePoint time;
    friend bool operator==(const DeviceEvent&, const DeviceEvent&) = default;
};

// Import of a project file whose id exists already (UX-LIB-10).
enum class ImportMode : std::uint8_t { refuseExisting, keepBoth, replace };

struct ImportResult {
    model::ProjectId id;  // the imported project's id in the library
    std::vector<foundation::ValidationIssue> warnings;
};

// What MIDI learn captures into (UX-LEARN-01..05).
struct LearnTarget {
    model::ControlId control;
    std::optional<std::size_t> binding;  // index in control.bindings; nullopt: a new binding of
                                         // the control's first value channel
    friend bool operator==(const LearnTarget&, const LearnTarget&) = default;
};

// One MIDI monitor row's data (MIDI_SPEC §14). No operator==: midi::MidiEvent has none.
struct MonitorEntry {
    foundation::TimePoint time;
    bool outgoing = false;
    midi::MidiEvent event;
    std::string endpoint;  // selected output/input name; "MidiSurface (this app)" when none
    std::string control;   // name of the bound control; "" when none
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
        storage::SettingsStore& settings;
        storage::RuntimeStateStore& runtimeState;
        NetworkMidiSession& network;
        Haptics& haptics;
    };

    explicit AppFacade(Deps deps);
    ~AppFacade();
    AppFacade(const AppFacade&) = delete;
    AppFacade& operator=(const AppFacade&) = delete;
    AppFacade(AppFacade&&) = delete;
    AppFacade& operator=(AppFacade&&) = delete;

    [[nodiscard]] Mode mode() const;

    // Library. listProjects seeds each built-in project (MIDI Mixer, Live Set) once ever
    // (UX-LIB-18); a seeded project carries meta.author kBuiltinAuthor.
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
    [[nodiscard]] bool virtualPortsOpen() const;  // Router::virtualPortsOpen
    [[nodiscard]] foundation::Result<void> selectInput(std::optional<routing::EndpointRef> e);
    [[nodiscard]] foundation::Result<void> selectOutput(std::optional<routing::EndpointRef> e);
    [[nodiscard]] std::optional<routing::EndpointRef> selectedInput() const;
    [[nodiscard]] std::optional<routing::EndpointRef> selectedOutput() const;
    [[nodiscard]] routing::PortStatus inputStatus() const;
    [[nodiscard]] routing::PortStatus outputStatus() const;
    // Router::sentCount / receivedCount (activity indicators, UX-CONN-03).
    [[nodiscard]] std::uint64_t outputActivity() const;
    [[nodiscard]] std::uint64_t inputActivity() const;
    // UX-NOTE-03: devices (by endpoint name, own virtual ports excluded) that appeared or went
    // since start-up. Each raises a "deviceConnected"/"deviceDisconnected" notice outside
    // Performance and becomes the last device event (the Performance capsule text).
    [[nodiscard]] std::optional<DeviceEvent> lastDeviceEvent() const;

    // false and a notice on failure; retries while failing add no further notice.
    [[nodiscard]] bool saveNow();
    void suspend();  // saves; app goes to the background
    void resume();
    // The oldest notice not yet taken.
    [[nodiscard]] std::optional<Notice> takeNotice();

    // Library operations (R2-05, FacadeLibrary.cpp). Names: 1-100 trimmed characters.
    [[nodiscard]] foundation::Result<void> renameProject(const model::ProjectId& id,
                                                         std::string name);
    // "<name> copy", "<name> copy 2", ... (UX-LIB-07); new id; endpoint mapping copied, state not.
    [[nodiscard]] foundation::Result<model::ProjectId> duplicateProject(const model::ProjectId& id);
    // Saves a fresh copy of every built-in project (new ids; nothing existing is touched, the
    // seeded record is unchanged); returns how many were added. A save error stops the loop.
    [[nodiscard]] foundation::Result<std::size_t> restoreBuiltinProjects();
    // An existing id with refuseExisting: Error code "app.import.exists", message = existing name.
    [[nodiscard]] foundation::Result<ImportResult> importProject(std::string_view json,
                                                                 ImportMode mode);
    // The canonical project file bytes.
    [[nodiscard]] foundation::Result<std::string> exportProject(const model::ProjectId& id);
    // The project as stored (the open one as edited), read without opening it: library rows.
    [[nodiscard]] foundation::Result<model::Project> peekProject(const model::ProjectId& id);

    // MIDI learn (R2-05, FacadeFeatures.cpp); Mode::edit only. Capture is one SetBindingsCommand
    // through execute; leaving Edit Mode, a page switch and close cancel.
    [[nodiscard]] foundation::Result<void> armLearn(LearnTarget target);
    void cancelLearn();
    [[nodiscard]] std::optional<LearnTarget> learnTarget() const;  // nullopt: not armed
    [[nodiscard]] std::string learnMessage() const;  // "" or e.g. "Ignored …" while armed
    // MIDI monitor (R2-05): oldest first, at most 2000 entries; monitorCount counts
    // every entry ever recorded (the UI appends what is new).
    [[nodiscard]] const std::deque<MonitorEntry>& monitor() const;
    [[nodiscard]] std::uint64_t monitorCount() const;
    void clearMonitor();

    // Devices and session (R2-04).
    // Performance input, like pointer; `event` is control-local.
    void wheel(const model::ControlId& control, const control_engine::WheelEvent& event);
    // Default endpoints of the device settings, used for projects without a mapping; a stored
    // null reads as routing::allDevices() (MIDI_SPEC.md §12.6).
    [[nodiscard]] foundation::Result<void>
    setDefaultEndpoints(const std::optional<routing::EndpointRef>& input,
                        const std::optional<routing::EndpointRef>& output);
    [[nodiscard]] std::optional<routing::EndpointRef> defaultInput() const;
    [[nodiscard]] std::optional<routing::EndpointRef> defaultOutput() const;
    [[nodiscard]] NetworkMidiSession& networkSession();
    void setNetworkSessionEnabled(bool on);  // applies and stores in the device settings
    // Haptic feedback: `pointer` plays the Feel of an event while on (default on). Each setter
    // stores in the device settings at once.
    [[nodiscard]] bool hapticsAvailable() const;  // the port can play (iPhone only)
    [[nodiscard]] bool hapticsEnabled() const;
    void setHapticsEnabled(bool on);
    // Scenes of a sceneMorph control (Performance only; slot is 1-based, Scenes.h). A tap selects
    // the slot (recalls it, or stores the current values when empty) or, on the selected slot,
    // deselects; while one is selected, each ended gesture writes its control into it. Assign sets
    // the scene at the left or right end of the crossfader; delete (Clear) also deselects.
    bool sceneTap(const model::ControlId& control, int slot);
    bool sceneAssign(const model::ControlId& control, bool right, int slot);
    bool sceneDelete(const model::ControlId& control, int slot);
    // Beat-repeat tempo without a MIDI clock, BPM 20-300 (default 120); a setter clamps.
    static constexpr int kMinRepeatTempo = 20;
    static constexpr int kMaxRepeatTempo = 300;
    static constexpr int kDefaultRepeatTempo = 120;
    [[nodiscard]] int repeatTempo() const;
    void setRepeatTempo(int bpm);
    [[nodiscard]] bool saveFailing() const;        // the last save of the open project failed
    [[nodiscard]] bool hasUnsavedChanges() const;  // an edit not yet saved (UX-NOTE-09)
    // Copy/paste buffer of the session (survives closing and opening projects).
    void setClipboard(editing::Clipboard clipboard);
    [[nodiscard]] const editing::Clipboard* clipboard() const;  // null: empty

    // Observers connect to the signal itself.

    // NOLINTNEXTLINE(cppcoreguidelines-non-private-member-variables-in-classes,misc-non-private-member-variables-in-classes)
    foundation::Signal<> changed;  // mode, project, page, history or connections changed

private:
    void morph(const model::ControlId& control);  // recalls the mix of its two scenes
    // Writes `control`'s values into the selected scene (a gesture on it just ended).
    void sceneAutoSave(const model::ControlId& control);
    bool sceneSet(const model::ControlId& control, const char* key, const std::string& id,
                  std::optional<editing::CoalesceKey> coalesce = {});

    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ms::application
