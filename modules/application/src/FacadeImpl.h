#pragma once

// AppFacade internals shared by AppFacade.cpp (R2-04), FacadeLibrary.cpp and FacadeFeatures.cpp
// (R2-05). Thread: main.

#include "FeatureState.h"

#include "ms/application/AppFacade.h"
#include "ms/editing/Clipboard.h"
#include "ms/editing/DocumentHistory.h"

#include <chrono>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>

namespace ms::application {

inline constexpr std::chrono::seconds kAutosaveDelay{2};

inline foundation::Error appError(std::string code, std::string message) {
    return foundation::Error{
        foundation::ErrorCategory::validation, std::move(code), std::move(message), "", {}};
}

struct AppFacade::Impl {
    // The engine's MidiEventSink: every outgoing event goes to the monitor hook, then the Router
    // (fast track: one output).
    class RouterSink final : public control_engine::MidiEventSink {
    public:
        explicit RouterSink(Impl& impl) : impl_(impl) {}
        // Silenced: only an allocation failure can throw; the port is noexcept
        // NOLINTNEXTLINE(bugprone-exception-escape)
        void send(const control_engine::OutgoingMidi& message) noexcept override {
            impl_.onOutbound(message);
            impl_.deps.router.send(message.event);
        }

    private:
        Impl& impl_;
    };

    explicit Impl(Deps d) : deps(d), sink(*this), engine(sink, d.behaviors, d.types, d.clock) {}

    Deps deps;
    RouterSink sink;
    control_engine::Engine engine;
    foundation::Connection routerChanged;
    foundation::Connection networkChanged;

    Mode mode = Mode::library;
    std::optional<editing::DocumentHistory> history;
    // The open document; callers run only while a project is open (history is set).
    editing::DocumentHistory& doc() {
        return *history;  // NOLINT(bugprone-unchecked-optional-access): open-project invariant
    }
    const editing::DocumentHistory& doc() const {
        return *history;  // NOLINT(bugprone-unchecked-optional-access): open-project invariant
    }
    std::shared_ptr<const mapping::CompiledSurface> compiled =
        std::make_shared<mapping::CompiledSurface>();
    std::uint32_t generation = 0;
    std::size_t page = 0;
    bool dirty = false;
    std::optional<foundation::TimePoint> dirtySince;  // first unsaved edit
    bool seeded = false;
    bool saveFailing = false;  // one notice per failure, not one per autosave retry
    std::deque<Notice> notices;
    std::optional<editing::Clipboard> clipboard;
    FeatureState features;

    // Devices and runtime state (R2-04, AppFacade.cpp).
    storage::DeviceSettings settings;  // loaded once at construction, written through
    std::uint32_t epoch = 0;           // the Router's connectionEpoch last seen
    bool selecting = false;            // the facade itself is changing the Router's selection
    // Crossfader position each sceneMorph last morphed at (or was first seen at): a frame in
    // which the control merely changed (publish, touch flag) must not recall the mix.
    std::map<model::ControlId, double> morphedAt;
    std::optional<foundation::TimePoint> valuesChangedSince;  // first value change not in the state
    std::set<std::string> devices;  // names of the foreign endpoints last listed (UX-NOTE-03)
    std::optional<DeviceEvent> lastDevice;
    // Compares the Router's endpoints with `devices`; raises device notices when `announce`.
    void updateDevices(bool announce);

    // The open project's stored endpoints of its default port; null: no project or none stored.
    storage::PortEndpoints* mapping();
    // Selects the mapping of the open project, else the default endpoints.
    void applyEndpoints();
    // After the Router matched a selection by name: the stored ref takes its identifier.
    void rematch();
    // Stores the Router's current selection as the open project's mapping (no project: default).
    void storeSelection(bool input);
    foundation::Result<void> saveSettings();
    // A new connection epoch makes the next value of every binding send (MIDI_SPEC §9.2).
    void checkEpoch();
    void restoreState();  // values and page of the open project (DATA_MODEL §9.1)
    void saveState();

    // Feature hooks (R2-05, FacadeFeatures.cpp). onOutbound: every message the engine sends,
    // before the Router; onInbound: every drained inbound event (frame(), with or without a
    // project, and the drain when a project opens); featuresFrame: once at the end of every
    // frame(); cancelLearnInternal: leaving Edit Mode, page switch, open, close.
    void onOutbound(const control_engine::OutgoingMidi& message);
    void onInbound(const midi::MidiEvent& event);
    void featuresFrame();
    void cancelLearnInternal();

    void notice(Notice::Severity severity, std::string text, std::string code = {}) {
        notices.push_back(Notice{severity, std::move(text), std::move(code)});
    }

    // Compiles the current document and hands it to the engine; values stay by control and channel.
    foundation::Result<void> publish() {
        auto project = std::make_shared<const model::Project>(doc().current());
        auto result = mapping::compile(*project, deps.types, ++generation);
        if (!result.ok()) {
            return std::move(result).error();
        }
        compiled = std::make_shared<const mapping::CompiledSurface>(std::move(result).value());
        engine.publish(control_engine::EngineSnapshot{std::move(project), compiled});
        // undo, redo and execute all publish; a page they removed must not stay current.
        if (const auto count = doc().current().pages.size(); count > 0 && page >= count) {
            page = count - 1;
        }
        return {};
    }

    // An empty surface: every value is dropped, so the next publish starts from the defaults.
    void publishEmpty() {
        compiled = std::make_shared<const mapping::CompiledSurface>();
        engine.publish(
            control_engine::EngineSnapshot{std::make_shared<const model::Project>(), compiled});
    }

    void markDirty() {
        dirty = true;
        if (!dirtySince) {
            dirtySince = deps.clock.now();
        }
    }

    foundation::Result<void> save() {
        if (!history || !dirty) {
            return {};
        }
        auto result = deps.projects.save(doc().current());
        if (!result.ok()) {
            // Retry at the next autosave delay, not every frame.
            dirtySince = deps.clock.now();
            if (!saveFailing) {
                notice(Notice::Severity::error,
                       "Changes can't be saved: " + result.error().message +
                           ". They are kept while the app is open.",
                       "saveFailed");
            }
            saveFailing = true;
            return result;
        }
        saveFailing = false;
        dirty = false;
        dirtySince.reset();
        return {};
    }

    void setMode(Mode m) {
        mode = m;
        deps.keepAwake.setKeepAwake(m == Mode::performance);
    }
};

}  // namespace ms::application
