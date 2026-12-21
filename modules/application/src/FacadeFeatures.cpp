#include "FacadeImpl.h"
#include "Learn.h"

#include "ms/application/AppFacade.h"
#include "ms/editing/Commands.h"
#include "ms/model/Operations.h"

#include <algorithm>
#include <deque>

namespace ms::application {

namespace {

constexpr const char* kOwnEndpoint = "MidiSurface (this app)";

const model::Control* findBoundControl(const model::Project& project, const model::ControlId& id) {
    const auto path = model::findControl(project, id);
    return path ? model::controlAt(project, *path) : nullptr;
}

// The first compiled incoming binding the event would drive (MIDI_SPEC §14.1 `binding`).
std::optional<mapping::BindingIndex> incomingMatch(const mapping::CompiledSurface& compiled,
                                                   const midi::MidiEvent& e) {
    using mapping::TargetKind;
    using midi::MessageKind;
    for (const auto& m : compiled.incoming) {
        if (m.midiChannel != e.channel.number) {
            continue;
        }
        bool hit = false;
        switch (e.kind) {
        case MessageKind::noteOn:
        case MessageKind::noteOff:
            hit = (m.kind == TargetKind::note && m.number == e.index) ||
                  m.kind == TargetKind::noteStream;
            break;
        case MessageKind::controlChange:
            hit = m.kind == TargetKind::cc && m.number == e.index;
            break;
        case MessageKind::programChange:
            hit = m.kind == TargetKind::programValue ||
                  (m.kind == TargetKind::programEvent && m.number == e.index);
            break;
        case MessageKind::pitchBend:
            hit = m.kind == TargetKind::pitchBend;
            break;
        case MessageKind::channelPressure:
            hit = m.kind == TargetKind::channelPressure;
            break;
        case MessageKind::polyPressure:
        case MessageKind::controlChange14:
        case MessageKind::nrpn:
        case MessageKind::rpn:
        case MessageKind::sysEx:
        case MessageKind::realtime:
            break;
        }
        if (hit) {
            return m.binding;
        }
    }
    return std::nullopt;
}

}  // namespace

// --- hooks of AppFacade::Impl (FacadeImpl.h) ---

void AppFacade::Impl::onOutbound(const control_engine::OutgoingMidi& message) {
    std::string control;
    // The binding index belongs to the surface it was compiled from.
    if (history && message.generation == compiled->generation &&
        message.binding < compiled->bindings.size()) {
        if (const auto* c =
                findBoundControl(doc().current(), compiled->bindings[message.binding].control)) {
            control = c->name;
        }
    }
    const auto out = deps.router.selectedOutput();
    auto event = message.event;
    event.sysex = {};
    features.monitor.push_back(
        MonitorEntry{deps.clock.now(), true, event, out ? out->name : kOwnEndpoint, control});
    ++features.monitorCount;
    if (features.monitor.size() > kMonitorHistory) {
        features.monitor.pop_front();
    }
}

void AppFacade::Impl::onInbound(const midi::MidiEvent& event) {
    // ponytail: clock and active sensing are not recorded (they would flood the history); add a
    // "show real-time" switch when the monitor filter needs them.
    const bool noise =
        event.kind == midi::MessageKind::realtime && (event.index == 0xF8 || event.index == 0xFE);
    if (!noise) {
        std::string control;
        if (history) {
            if (const auto b = incomingMatch(*compiled, event);
                b && *b < compiled->bindings.size()) {
                if (const auto* c =
                        findBoundControl(doc().current(), compiled->bindings[*b].control)) {
                    control = c->name;
                }
            }
        }
        const auto in = deps.router.selectedInput();
        auto copy = event;
        copy.sysex = {};
        features.monitor.push_back(
            MonitorEntry{deps.clock.now(), false, copy, in ? in->name : kOwnEndpoint, control});
        ++features.monitorCount;
        if (features.monitor.size() > kMonitorHistory) {
            features.monitor.pop_front();
        }
    }
    if (features.learn && qualifyLearn(event)) {
        features.learnPending.push_back(event);
    }
}

void AppFacade::Impl::featuresFrame() {
    auto& f = features;
    auto pending = std::move(f.learnPending);
    f.learnPending.clear();
    if (!f.learn) {
        return;
    }
    const auto target = *f.learn;
    const auto* control = history ? findBoundControl(doc().current(), target.control) : nullptr;
    if (control == nullptr || (target.binding && *target.binding >= control->bindings.size())) {
        cancelLearnInternal();  // the control or the binding was deleted
        return;
    }
    const auto* type = deps.types.find(control->type);
    for (const auto& event : pending) {
        const auto candidate = qualifyLearn(event);
        if (!candidate) {
            continue;  // only qualified events are queued; keeps the access below checked
        }
        model::Binding base;
        std::vector<model::Binding> bindings = control->bindings;
        std::size_t row = 0;
        if (target.binding) {
            row = *target.binding;
            base = bindings[row];
        } else {
            // UX-BIND-03: a new binding of the first value channel.
            base.id = model::BindingId{model::newId("b", [&](std::string_view s) {
                return std::ranges::any_of(control->bindings,
                                           [&](const auto& b) { return b.id.value() == s; });
            })};
            base.source = type->channels.front().name;
            base.direction = model::Direction::inout;
            row = bindings.size();
            bindings.push_back(base);
        }
        const auto source = std::ranges::find_if(
            type->channels, [&](const auto& ch) { return ch.name == base.source; });
        const auto kind =
            source != type->channels.end() ? source->kind : registry::ChannelKind::continuous;
        bindings[row] = applyLearn(base, *candidate, kind);
        // The same steps as AppFacade::execute (Impl has no facade to call).
        auto done =
            doc().apply(editing::SetBindingsCommand{target.control, std::move(bindings)}, {});
        if (done.ok()) {
            if (auto published = publish(); !published.ok()) {
                doc().undo();
                static_cast<void>(publish());
                done = std::move(published);
            }
        }
        if (done.ok()) {
            markDirty();
            f.learn.reset();
            f.learnMessage.clear();
            if (f.emitChanged) {
                f.emitChanged();
            }
            return;
        }
        f.learnMessage = "Ignored " + learnSummary(*candidate) + ": not usable on this control";
    }
    if (deps.clock.now() - f.learnSince >= kLearnTimeout) {
        cancelLearnInternal();
        notice(Notice::Severity::info, "No MIDI received", "learnTimedOut");
        if (f.emitChanged) {
            f.emitChanged();
        }
    }
}

void AppFacade::Impl::cancelLearnInternal() {
    features.learn.reset();
    features.learnMessage.clear();
    features.learnPending.clear();
}

// --- learn ---

foundation::Result<void> AppFacade::armLearn(LearnTarget target) {
    auto& d = *impl_;
    if (d.mode != Mode::edit || !d.history) {
        return appError("app.learn.not_editing", "MIDI learn needs Edit Mode");
    }
    const auto* control = findBoundControl(d.doc().current(), target.control);
    if (control == nullptr) {
        return appError("app.learn.no_control", "no such control");
    }
    const auto* type = d.deps.types.find(control->type);
    if (type == nullptr || type->channels.empty()) {
        return appError("app.learn.no_channel", "the control has no value to bind");
    }
    if (target.binding && *target.binding >= control->bindings.size()) {
        return appError("app.learn.no_binding", "no such binding");
    }
    d.cancelLearnInternal();
    d.features.learn = std::move(target);
    d.features.learnSince = d.deps.clock.now();
    d.features.emitChanged = [this] { changed.emit(); };
    changed.emit();
    return {};
}

void AppFacade::cancelLearn() {
    if (impl_->features.learn) {
        impl_->cancelLearnInternal();
        changed.emit();
    }
}

std::optional<LearnTarget> AppFacade::learnTarget() const { return impl_->features.learn; }

std::string AppFacade::learnMessage() const { return impl_->features.learnMessage; }

// --- monitor ---

const std::deque<MonitorEntry>& AppFacade::monitor() const { return impl_->features.monitor; }

std::uint64_t AppFacade::monitorCount() const { return impl_->features.monitorCount; }

void AppFacade::clearMonitor() { impl_->features.monitor.clear(); }

}  // namespace ms::application
