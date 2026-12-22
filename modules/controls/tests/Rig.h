#pragma once

// Test rig: builtin controls, an Engine with a recording sink and a manual clock, and a project
// compiled by hand (channels in pre-order, defaults and invert from the props), so the gesture
// tests do not wait for mapping::compile.

#include "ManualClock.h"
#include "RecordingMidiSink.h"

#include "ms/control_engine/Engine.h"
#include "ms/controls/BuiltinControls.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace ms::controls::test {

using namespace std::chrono_literals;
using control_engine::PointerEvent;
using control_engine::PointerKind;
using control_engine::PointerPhase;
using mapping::TargetKind;

inline model::Control
control(std::string id, std::string type,
        std::vector<std::pair<std::string, model::PropertyValue>> props = {}) {
    model::Control c;
    c.id = model::ControlId{std::move(id)};
    c.type = std::move(type);
    c.props.entries = std::move(props);
    return c;
}

inline const model::LogicalPortId kMain{"main"};

struct Rig {
    foundation::ManualClock clock{foundation::TimePoint{1'000'000'000}};
    control_engine::RecordingMidiSink sink;
    registry::ControlTypeRegistry types;
    control_engine::BehaviorRegistry behaviors;
    control_engine::Engine engine{sink, behaviors, types, clock};
    model::Project project;
    std::uint32_t generation = 0;

    struct PendingBinding {
        model::ControlId control;
        std::string channel;
        model::Direction direction;
        TargetKind kind;
        std::uint8_t midiChannel;
        std::uint8_t number;
        mapping::RangeMapping range;
    };
    std::vector<PendingBinding> pending;

    Rig() {
        registerBuiltinControls(types, behaviors);
        project.id = model::ProjectId{"p1"};
        project.pages.resize(2);
        project.pages[0].id = model::PageId{"page1"};
        project.pages[1].id = model::PageId{"page2"};
    }

    void add(model::Control c, std::size_t page = 0) {
        project.pages[page].controls.push_back(std::move(c));
    }

    // One binding of `control`'s `channel`, in array order.
    void bind(const std::string& control, const std::string& channel, model::Direction direction,
              TargetKind kind, std::uint8_t midiChannel, std::uint8_t number = 0,
              mapping::RangeMapping range = {}) {
        pending.push_back(
            {model::ControlId{control}, channel, direction, kind, midiChannel, number, range});
    }

    static void collect(const std::vector<model::Control>& in,
                        std::vector<const model::Control*>& out) {
        for (const auto& c : in) {
            out.push_back(&c);
            collect(c.children, out);
        }
    }

    [[nodiscard]] mapping::CompiledSurface compileByHand() const {
        mapping::CompiledSurface s;
        s.generation = generation;
        std::vector<const model::Control*> all;
        for (const auto& page : project.pages) {
            collect(page.controls, all);
        }
        for (const auto* c : all) {
            const auto* type = types.find(c->type);
            for (const auto& ch : type->channels) {
                const bool axis = type->channels.size() == 2;
                const std::string suffix = ch.name == "x" ? "X" : "Y";
                mapping::ChannelInfo info;
                info.control = c->id;
                info.channel = ch.name;
                info.kind = ch.kind;
                info.invert =
                    registry::effectiveBool(*type, c->props, axis ? "invert" + suffix : "invert");
                info.defaultValue = registry::effectiveNumber(
                    *type, c->props, axis ? "default" + suffix : "defaultValue");
                if (info.invert) {
                    info.defaultValue = 1.0 - info.defaultValue;
                }
                s.channels.push_back(info);
            }
        }
        for (std::size_t i = 0; i < pending.size(); ++i) {
            const auto& p = pending[i];
            const auto index = static_cast<mapping::BindingIndex>(i);
            const auto channel = *s.channelOf(p.control, p.channel);
            s.bindings.push_back({p.control, model::BindingId{"b" + std::to_string(i)}});
            if (p.direction != model::Direction::in) {
                s.outgoing.push_back(
                    {index, channel, kMain, p.kind, p.midiChannel, p.number, p.range});
            }
            if (p.direction != model::Direction::out) {
                s.incoming.push_back(
                    {index, channel, kMain, p.kind, p.midiChannel, p.number, p.range});
            }
        }
        std::stable_sort(s.outgoing.begin(), s.outgoing.end(),
                         [](const auto& a, const auto& b) { return a.channel < b.channel; });
        return s;
    }

    void publish() {
        ++generation;
        engine.publish({std::make_shared<const model::Project>(project),
                        std::make_shared<const mapping::CompiledSurface>(compileByHand())});
    }

    control_engine::Feel pointer(const std::string& id, PointerPhase phase, float x, float y,
                                 control_engine::PointerId pointerId = 1,
                                 foundation::Size size = {100, 100},
                                 PointerKind kind = PointerKind::touch) {
        PointerEvent ev;
        ev.pointerId = pointerId;
        ev.phase = phase;
        ev.position = {x, y};
        ev.controlSize = size;
        ev.timestamp = clock.now();
        ev.kind = kind;
        return engine.pointer(model::ControlId{id}, ev);
    }
    control_engine::Feel down(const std::string& id, float x = 0, float y = 0,
                              control_engine::PointerId p = 1, foundation::Size size = {100, 100}) {
        return pointer(id, PointerPhase::down, x, y, p, size);
    }
    control_engine::Feel move(const std::string& id, float x, float y,
                              control_engine::PointerId p = 1, foundation::Size size = {100, 100}) {
        return pointer(id, PointerPhase::move, x, y, p, size);
    }
    control_engine::Feel up(const std::string& id, float x = 0, float y = 0,
                            control_engine::PointerId p = 1, foundation::Size size = {100, 100}) {
        return pointer(id, PointerPhase::up, x, y, p, size);
    }

    void receive(const midi::MidiEvent::Made& event, const model::LogicalPortId& port = kMain) {
        engine.applyIncoming({event.value(), port});
    }

    [[nodiscard]] double value(const std::string& id, std::size_t channel = 0) const {
        return engine.live(model::ControlId{id}).positions[channel];
    }
};

}  // namespace ms::controls::test
