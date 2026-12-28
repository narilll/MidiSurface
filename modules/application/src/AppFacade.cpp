#include "ms/application/AppFacade.h"

#include "FacadeImpl.h"
#include "LiveSetTemplate.h"
#include "MixerTemplate.h"
#include "ReasonTemplate.h"

#include "ms/foundation/Numeric.h"
#include "ms/model/Operations.h"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace ms::application {

namespace {

std::optional<storage::EndpointRef> toStored(const std::optional<routing::EndpointRef>& e) {
    if (!e) {
        return std::nullopt;
    }
    return storage::EndpointRef{e->identifier, e->name};
}

std::optional<routing::EndpointRef> toRouting(const std::optional<storage::EndpointRef>& e) {
    if (!e) {
        return std::nullopt;
    }
    return routing::EndpointRef{e->identifier, e->name};
}

// A null default endpoint means All devices (MIDI_SPEC.md §12.6).
std::optional<storage::EndpointRef> orAll(const std::optional<storage::EndpointRef>& e) {
    if (e) {
        return e;
    }
    const auto all = routing::allDevices();
    return storage::EndpointRef{all.identifier, all.name};
}

// DATA_MODEL §9.1 / §8: continuous channels, and binary ones of a toggle; never gates.
bool persistent(const model::Project& project, const registry::ControlTypeRegistry& types,
                const mapping::ChannelInfo& channel) {
    if (channel.kind != registry::ChannelKind::binary) {
        return channel.kind == registry::ChannelKind::continuous;
    }
    const auto path = model::findControl(project, channel.control);
    const auto* control = path ? model::controlAt(project, *path) : nullptr;
    const auto* type = control != nullptr ? types.find(control->type) : nullptr;
    return type != nullptr &&
           registry::effectiveString(*type, control->props, "behavior") == "toggle";
}

}  // namespace

// --- Impl: devices and runtime state ---

storage::PortEndpoints* AppFacade::Impl::mapping() {
    if (!history) {
        return nullptr;
    }
    const auto& project = doc().current();
    const auto ports = settings.projects.find(project.id.value());
    if (ports == settings.projects.end()) {
        return nullptr;
    }
    const auto port = ports->second.find(project.defaults.port.value());
    return port == ports->second.end() ? nullptr : &port->second;
}

void AppFacade::Impl::applyEndpoints() {
    const auto* stored = mapping();
    const auto wanted = stored != nullptr ? *stored
                                          : storage::PortEndpoints{orAll(settings.defaultInput),
                                                                   orAll(settings.defaultOutput)};
    selecting = true;
    static_cast<void>(deps.router.selectInput(toRouting(wanted.input)));
    static_cast<void>(deps.router.selectOutput(toRouting(wanted.output)));
    selecting = false;
    rematch();  // the endpoint may be present under a new identifier already
}

void AppFacade::Impl::rematch() {
    auto* stored = mapping();
    auto& input = stored != nullptr ? stored->input : settings.defaultInput;
    auto& output = stored != nullptr ? stored->output : settings.defaultOutput;
    bool updated = false;
    const auto update = [&](std::optional<storage::EndpointRef>& ref,
                            const std::optional<routing::EndpointRef>& selected) {
        if (ref && selected && ref->name == selected->name &&
            ref->identifier != selected->identifier) {
            ref = toStored(selected);
            updated = true;
        }
    };
    update(input, deps.router.selectedInput());
    update(output, deps.router.selectedOutput());
    if (updated) {
        static_cast<void>(saveSettings());
    }
}

void AppFacade::Impl::storeSelection(bool input) {
    const auto selected =
        toStored(input ? deps.router.selectedInput() : deps.router.selectedOutput());
    if (history) {
        const auto& project = doc().current();
        auto& ports = settings.projects[project.id.value()];
        // First choice for this project: the other direction keeps what it uses now, the default.
        auto& stored = ports
                           .try_emplace(project.defaults.port.value(),
                                        storage::PortEndpoints{orAll(settings.defaultInput),
                                                               orAll(settings.defaultOutput)})
                           .first->second;
        (input ? stored.input : stored.output) = selected;
    } else {
        (input ? settings.defaultInput : settings.defaultOutput) = selected;
    }
    static_cast<void>(saveSettings());
}

void AppFacade::Impl::updateDevices(bool announce) {
    std::set<std::string> now;
    for (const auto& e : deps.router.endpoints()) {
        if (!e.ownVirtual) {
            now.insert(e.ref.name);
        }
    }
    const auto raise = [&](const std::string& name, bool connected) {
        lastDevice =
            DeviceEvent{name + (connected ? " connected" : " disconnected"), deps.clock.now()};
        if (mode != Mode::performance) {  // the capsule shows it there (UX-NOTE-03)
            notice(Notice::Severity::info, lastDevice->text,
                   connected ? "deviceConnected" : "deviceDisconnected");
        }
    };
    if (announce) {
        for (const auto& name : now) {
            if (!devices.contains(name)) {
                raise(name, true);
            }
        }
        for (const auto& name : devices) {
            if (!now.contains(name)) {
                raise(name, false);
            }
        }
    }
    devices = std::move(now);
}

foundation::Result<void> AppFacade::Impl::saveSettings() {
    auto saved = deps.settings.save(settings);
    if (!saved.ok()) {
        notice(Notice::Severity::warning,
               "Device settings can't be saved: " + saved.error().message);
    }
    return saved;
}

void AppFacade::Impl::checkEpoch() {
    if (const auto now = deps.router.connectionEpoch(); now != epoch) {
        epoch = now;
        engine.resetSentState();
    }
}

void AppFacade::Impl::restoreState() {
    const auto& project = doc().current();
    const auto state = deps.runtimeState.load(project.id);
    if (state.currentPage) {
        for (std::size_t i = 0; i < project.pages.size(); ++i) {
            if (project.pages[i].id.value() == *state.currentPage) {
                page = i;
            }
        }
    }
    for (const auto& channel : compiled->channels) {
        const auto control = state.values.find(channel.control.value());
        if (control == state.values.end() || !persistent(project, deps.types, channel)) {
            continue;
        }
        const auto value = control->second.find(channel.channel);
        if (value == control->second.end()) {
            continue;
        }
        auto v = foundation::clamp01(value->second);
        if (channel.kind == registry::ChannelKind::binary) {
            v = v >= 0.5 ? 1.0 : 0.0;
        }
        engine.setPosition(channel.control, channel.channel, v);
    }
    for (const auto& [control, shift] : state.octaves) {
        engine.setOctave(model::ControlId{control}, shift);  // runtime state, not the project
    }
    static_cast<void>(engine.pullFrame());  // restoring is not a value change
    morphedAt.clear();  // every sceneMorph (also inside a group) starts at its restored position
    for (const auto& channel : compiled->channels) {
        if (channel.channel == "crossfader") {
            morphedAt[channel.control] = engine.live(channel.control).positions[0];
        }
    }
    valuesChangedSince.reset();
}

void AppFacade::Impl::saveState() {
    if (!history) {
        return;
    }
    const auto& project = doc().current();
    storage::RuntimeState state;
    if (page < project.pages.size()) {
        state.currentPage = project.pages[page].id.value();
    }
    // Channels of one control are consecutive, in declaration order = ControlLive order.
    std::size_t ordinal = 0;
    const model::ControlId* previous = nullptr;
    for (const auto& channel : compiled->channels) {
        ordinal = previous != nullptr && *previous == channel.control ? ordinal + 1 : 0;
        previous = &channel.control;
        const auto live = engine.live(channel.control);
        if (ordinal < live.positions.size() && persistent(project, deps.types, channel)) {
            state.values[channel.control.value()][channel.channel] = live.positions[ordinal];
        }
        if (channel.kind == registry::ChannelKind::noteEvents && live.octave != 0) {
            state.octaves[channel.control.value()] = live.octave;
        }
    }
    static_cast<void>(deps.runtimeState.save(project.id, state));  // a cache: failure is harmless
    valuesChangedSince.reset();
}

// --- AppFacade ---

AppFacade::AppFacade(Deps deps) : impl_(std::make_unique<Impl>(deps)) {
    auto& d = *impl_;
    auto loaded = deps.settings.load();
    d.settings = std::move(loaded.settings);
    if (loaded.reset) {
        d.notice(Notice::Severity::warning,
                 "Device settings were reset because the file was damaged.", "settingsReset");
    }
    d.epoch = deps.router.connectionEpoch();
    d.routerChanged = deps.router.changed.connect([this] {
        if (!impl_->selecting) {
            impl_->rematch();
        }
        impl_->checkEpoch();
        impl_->updateDevices(true);
        changed.emit();
    });
    d.updateDevices(false);  // the list at start-up raises nothing
    d.networkChanged = deps.network.changed.connect([this] { changed.emit(); });
    // ponytail: only "on" is applied; "off" would switch off a session another app may own (macOS)
    if (d.settings.networkSessionEnabled) {
        deps.network.setEnabled(true);
    }
    d.applyEndpoints();
    d.engine.setTempo(d.settings.repeatTempo.value_or(kDefaultRepeatTempo));
}

AppFacade::~AppFacade() = default;

Mode AppFacade::mode() const { return impl_->mode; }

namespace {
struct BuiltinProject {
    const char* id;
    const char* name;
    model::Project (*make)(std::string);
};
// UX-LIB-18: each is seeded once ever, in this order.
constexpr BuiltinProject kBuiltins[]{{kBuiltinProjectIds[0], "MIDI Mixer", &createMixerTemplate},
                                     {kBuiltinProjectIds[1], "Live Set", &createLiveSetTemplate},
                                     {kBuiltinProjectIds[2], "Reason", &createReasonTemplate}};
}  // namespace

foundation::Result<std::vector<storage::ProjectSummary>> AppFacade::listProjects() {
    auto listed = impl_->deps.projects.list();
    if (impl_->seeded || !listed.ok()) {
        return listed;
    }
    impl_->seeded = true;
    auto& done = impl_->settings.seededProjects;
    if (!done) {  // settings from before the key: a library that has projects has the mixer
        done = std::vector<std::string>{};
        if (!listed.value().empty()) {
            done->emplace_back(kBuiltins[0].id);
        }
    }
    bool added = false;
    for (const auto& b : kBuiltins) {
        if (std::find(done->begin(), done->end(), b.id) != done->end()) {
            continue;
        }
        if (const auto saved = impl_->deps.projects.save(b.make(b.name)); !saved.ok()) {
            impl_->notice(Notice::Severity::warning, std::string{"Could not create the "} + b.name +
                                                         " project: " + saved.error().message);
            continue;  // not recorded: tried again at the next launch
        }
        done->emplace_back(b.id);
        added = true;
    }
    static_cast<void>(impl_->saveSettings());
    return added ? impl_->deps.projects.list() : listed;
}

foundation::Result<std::size_t> AppFacade::restoreBuiltinProjects() {
    std::size_t added = 0;
    std::string names;
    foundation::Result<std::size_t> out{added};
    for (const auto& b : kBuiltins) {  // newProject gives each copy a fresh id
        if (const auto saved = impl_->deps.projects.save(b.make(b.name)); !saved.ok()) {
            out = saved.error();
            break;
        }
        names += (added++ ? ", " : "") + std::string{b.name};
    }
    if (const auto last = names.rfind(", "); last != std::string::npos) {
        names.replace(last, 2, " and ");  // "A, B and C"
    }
    if (added > 0) {
        impl_->notice(Notice::Severity::info, "Restored " + names, "builtinsRestored");
        changed.emit();
    }
    return out.ok() ? foundation::Result<std::size_t>{added} : out;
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
        impl_->notice(Notice::Severity::warning,
                      "Opened with " + std::to_string(value.warnings.size()) + " warnings.",
                      "projectWarnings");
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
    d.saveState();  // of the project open until now, if any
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
    d.restoreState();
    d.dirty = false;
    d.dirtySince.reset();
    d.applyEndpoints();
    d.setMode(target);
    changed.emit();
    return {};
}

foundation::Result<void> AppFacade::deleteProject(const model::ProjectId& id) {
    if (impl_->history && impl_->doc().current().id == id) {
        impl_->dirty = false;               // ponytail: deleting the open project closes it unsaved
        static_cast<void>(closeProject());  // not dirty: cannot fail
    }
    auto removed = impl_->deps.projects.remove(id);
    if (removed.ok()) {
        impl_->deps.runtimeState.remove(id);
        if (impl_->settings.projects.erase(id.value()) > 0) {
            static_cast<void>(impl_->saveSettings());
        }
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
    d.saveState();
    if (auto saved = d.save(); !saved.ok()) {
        return saved;  // the project stays open with its edits; the notice tells the user
    }
    d.history.reset();
    d.publishEmpty();
    d.dirty = false;
    d.dirtySince.reset();
    d.setMode(Mode::library);  // before the Router's changed: listeners must not read project()
    d.applyEndpoints();        // the defaults
    changed.emit();
    return {};
}

const model::Project& AppFacade::project() const { return impl_->doc().current(); }

const mapping::CompiledSurface& AppFacade::compiled() const { return *impl_->compiled; }

std::size_t AppFacade::currentPage() const { return impl_->page; }

void AppFacade::setCurrentPage(std::size_t page) {
    auto& d = *impl_;
    if (!d.history || page >= d.doc().current().pages.size() || page == d.page) {
        return;
    }
    d.cancelLearnInternal();
    d.engine.cancelAllPointers();
    d.page = page;
    d.saveState();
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
    if (auto applied = d.doc().apply(command, key); !applied.ok()) {
        return applied;
    }
    if (auto published = d.publish(); !published.ok()) {
        // ponytail: a validated document that does not compile is a bug elsewhere; undo takes the
        // whole coalesced step back, not only this command.
        d.doc().undo();
        static_cast<void>(d.publish());
        return published;
    }
    d.markDirty();
    changed.emit();
    return {};
}

bool AppFacade::canUndo() const { return impl_->history && impl_->doc().canUndo(); }

bool AppFacade::canRedo() const { return impl_->history && impl_->doc().canRedo(); }

void AppFacade::undo() {
    if (!canUndo()) {
        return;
    }
    impl_->doc().undo();
    if (auto published = impl_->publish(); !published.ok()) {
        impl_->doc().redo();  // step back to the document the engine still runs
        impl_->notice(Notice::Severity::error, published.error().message, "commandFailed");
        return;
    }
    impl_->markDirty();
    changed.emit();
}

void AppFacade::redo() {
    if (!canRedo()) {
        return;
    }
    impl_->doc().redo();
    if (auto published = impl_->publish(); !published.ok()) {
        impl_->doc().undo();  // step back to the document the engine still runs
        impl_->notice(Notice::Severity::error, published.error().message, "commandFailed");
        return;
    }
    impl_->markDirty();
    changed.emit();
}

void AppFacade::pointer(const model::ControlId& control,
                        const control_engine::PointerEvent& event) {
    if (impl_->mode == Mode::performance) {
        const auto feel = impl_->engine.pointer(control, event);
        if (feel != control_engine::Feel::none && hapticsEnabled()) {
            impl_->deps.haptics.play(feel);
        }
        if (event.phase == control_engine::PointerPhase::up ||
            event.phase == control_engine::PointerPhase::cancel) {
            sceneAutoSave(control);
        }
    }
}

void AppFacade::frame() {
    auto& d = *impl_;
    d.checkEpoch();
    if (!d.history) {
        // Nothing to apply to; drain so the queues do not hold stale messages.
        static_cast<void>(
            d.deps.router.drainInbound([&](const midi::MidiEvent& event) { d.onInbound(event); }));
        d.featuresFrame();
        return;
    }
    const auto port = d.doc().current().defaults.port;
    const bool learning = d.features.learn.has_value();  // events go to learn only (FB-10)
    static_cast<void>(d.deps.router.drainInbound([&](const midi::MidiEvent& event) {
        d.onInbound(event);
        if (!learning) {
            d.engine.applyIncoming(control_engine::InboundEvent{event, port});
        }
    }));
    const auto frameChanges = d.engine.pullFrame();
    if (!frameChanges.changed.empty() && !d.valuesChangedSince) {
        d.valuesChangedSince = d.deps.clock.now();
    }
    for (const auto& control : frameChanges.changed) {
        morph(control);  // a moved crossfader mixes its scenes, once per frame
    }
    if (d.valuesChangedSince && d.deps.clock.now() - *d.valuesChangedSince >= kAutosaveDelay) {
        d.saveState();
    }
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

bool AppFacade::virtualPortsOpen() const { return impl_->deps.router.virtualPortsOpen(); }

foundation::Result<void> AppFacade::selectInput(std::optional<routing::EndpointRef> e) {
    impl_->selecting = true;
    auto result = impl_->deps.router.selectInput(std::move(e));
    impl_->selecting = false;
    if (result.ok()) {
        impl_->storeSelection(true);
    }
    changed.emit();
    return result;
}

foundation::Result<void> AppFacade::selectOutput(std::optional<routing::EndpointRef> e) {
    impl_->selecting = true;
    auto result = impl_->deps.router.selectOutput(std::move(e));
    impl_->selecting = false;
    if (result.ok()) {
        impl_->storeSelection(false);
    }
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

std::uint64_t AppFacade::outputActivity() const { return impl_->deps.router.sentCount(); }

std::uint64_t AppFacade::inputActivity() const { return impl_->deps.router.receivedCount(); }

std::optional<DeviceEvent> AppFacade::lastDeviceEvent() const { return impl_->lastDevice; }

bool AppFacade::saveNow() { return impl_->save().ok(); }

void AppFacade::suspend() {
    impl_->engine.cancelAllPointers();
    impl_->saveState();
    static_cast<void>(impl_->save());
    impl_->deps.keepAwake.setKeepAwake(false);
}

void AppFacade::resume() {
    impl_->deps.keepAwake.setKeepAwake(impl_->mode == Mode::performance);
    if (impl_->settings.networkSessionEnabled) {
        impl_->deps.network.setEnabled(true);  // the system may have dropped it (T-087)
    }
}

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
        sceneAutoSave(control);  // each wheel step ends a gesture
    }
}

foundation::Result<void>
AppFacade::setDefaultEndpoints(const std::optional<routing::EndpointRef>& input,
                               const std::optional<routing::EndpointRef>& output) {
    auto& d = *impl_;
    d.settings.defaultInput = toStored(input);
    d.settings.defaultOutput = toStored(output);
    auto saved = d.saveSettings();
    d.applyEndpoints();  // in effect now when no project is open or the open one has no mapping
    changed.emit();
    return saved;
}

std::optional<routing::EndpointRef> AppFacade::defaultInput() const {
    return toRouting(orAll(impl_->settings.defaultInput));
}

std::optional<routing::EndpointRef> AppFacade::defaultOutput() const {
    return toRouting(orAll(impl_->settings.defaultOutput));
}

NetworkMidiSession& AppFacade::networkSession() { return impl_->deps.network; }

void AppFacade::setNetworkSessionEnabled(bool on) {
    impl_->settings.networkSessionEnabled = on;
    impl_->deps.network.setEnabled(on);
    static_cast<void>(impl_->saveSettings());
}

bool AppFacade::hapticsAvailable() const { return impl_->deps.haptics.available(); }

bool AppFacade::hapticsEnabled() const { return impl_->settings.haptics.value_or(true); }

void AppFacade::setHapticsEnabled(bool on) {
    impl_->settings.haptics = on;
    static_cast<void>(impl_->saveSettings());
    changed.emit();
}

int AppFacade::repeatTempo() const {
    return std::clamp(impl_->settings.repeatTempo.value_or(kDefaultRepeatTempo), kMinRepeatTempo,
                      kMaxRepeatTempo);
}

void AppFacade::setRepeatTempo(int bpm) {
    const int clamped = std::clamp(bpm, kMinRepeatTempo, kMaxRepeatTempo);
    impl_->settings.repeatTempo = clamped;
    impl_->engine.setTempo(clamped);
    static_cast<void>(impl_->saveSettings());
    changed.emit();
}

bool AppFacade::saveFailing() const { return impl_->saveFailing; }

bool AppFacade::hasUnsavedChanges() const { return impl_->dirty; }

void AppFacade::setClipboard(editing::Clipboard clipboard) {
    impl_->clipboard = std::move(clipboard);
}

const editing::Clipboard* AppFacade::clipboard() const {
    return impl_->clipboard ? &*impl_->clipboard : nullptr;
}

}  // namespace ms::application
