// Engine coverage through the public interface with a scripted behaviour and a surface compiled by
// hand (the real behaviours are tested in `controls`).
#include "ManualClock.h"
#include "RecordingMidiSink.h"

#include "ms/control_engine/Engine.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace ms;
using namespace ms::control_engine;
using namespace std::chrono_literals;
using mapping::TargetKind;

namespace {

// Answers with whatever `next` holds; records what it was asked.
struct Script {
    BehaviorOutput next;
    bool multi = false;
    int pointers = 0;
    int cancels = 0;
    int wheels = 0;
    bool lastDoubleTap = false;
    std::size_t lastOthers = 0;
};

class ScriptedBehavior final : public ControlBehavior {
public:
    explicit ScriptedBehavior(Script& s) : s_(s) {}
    [[nodiscard]] bool multiTouch() const override { return s_.multi; }
    [[nodiscard]] BehaviorOutput onPointer(const PointerEvent& /*unused*/, const BehaviorContext& c,
                                           PointerState& /*unused*/) const override {
        ++s_.pointers;
        s_.lastDoubleTap = c.doubleTap;
        s_.lastOthers = c.otherPointers;
        return s_.next;
    }
    [[nodiscard]] BehaviorOutput onCancel(const BehaviorContext& /*unused*/,
                                          PointerState& /*unused*/) const override {
        ++s_.cancels;
        return s_.next;
    }
    [[nodiscard]] BehaviorOutput onWheel(const WheelEvent& /*unused*/,
                                         const BehaviorContext& /*unused*/) const override {
        ++s_.wheels;
        return s_.next;
    }

private:
    Script& s_;
};

model::Control makeControl(const std::string& id, const std::string& type) {
    model::Control c;
    c.id = model::ControlId{id};
    c.type = type;
    return c;
}

struct Fix {
    foundation::ManualClock clock{foundation::TimePoint{1'000'000'000}};
    RecordingMidiSink sink;
    registry::ControlTypeRegistry types;
    BehaviorRegistry behaviors;
    Script script;
    std::unique_ptr<Engine> engine;
    model::Project project;
    mapping::CompiledSurface surface;
    std::uint32_t generation = 0;

    Fix() {
        auto def = [&](const std::string& id, std::vector<registry::ValueChannelDecl> ch,
                       bool touch) {
            registry::ControlTypeDefinition d;
            d.id = id;
            d.channels = std::move(ch);
            d.touch = touch;
            REQUIRE(types.add(std::move(d)).ok());
        };
        def("fader", {{"value", registry::ChannelKind::continuous}}, true);
        def("pad", {{"value", registry::ChannelKind::binary}}, true);
        def("gatepad", {{"value", registry::ChannelKind::gate}}, true);
        def("tri",
            {{"a", registry::ChannelKind::continuous},
             {"b", registry::ChannelKind::continuous},
             {"c", registry::ChannelKind::continuous, false}},
            false);
        def("morph", {{"value", registry::ChannelKind::continuous, false}}, true);
        def("label", {}, false);
        def("ghost", {{"value", registry::ChannelKind::continuous}}, false);
        behaviors.add("fader", std::make_unique<ScriptedBehavior>(script));
        behaviors.add("pad", std::make_unique<ScriptedBehavior>(script));
        engine = std::make_unique<Engine>(sink, behaviors, types, clock);
        project.id = model::ProjectId{"p"};
        project.pages.resize(1);
    }

    void add(const std::string& id, const std::string& type, bool invert = false, double def = 0) {
        project.pages[0].controls.push_back(makeControl(id, type));
        const auto* t = types.find(type);
        for (const auto& ch : t->channels) {
            mapping::ChannelInfo info;
            info.control = model::ControlId{id};
            info.channel = ch.name;
            info.kind = ch.kind;
            info.invert = invert;
            info.defaultValue = def;
            surface.channels.push_back(info);
        }
    }
    void bind(const std::string& control, bool in, bool out, TargetKind kind,
              std::uint8_t midiChannel, std::uint8_t number, mapping::RangeMapping range = {},
              const std::string& port = "main") {
        const auto channel = *surface.channelOf(model::ControlId{control}, "value");
        const auto index = static_cast<mapping::BindingIndex>(surface.bindings.size());
        surface.bindings.push_back(
            {model::ControlId{control}, model::BindingId{"b" + std::to_string(index)}});
        if (out) {
            surface.outgoing.push_back(
                {index, channel, model::LogicalPortId{port}, kind, midiChannel, number, range});
        }
        if (in) {
            surface.incoming.push_back(
                {index, channel, model::LogicalPortId{port}, kind, midiChannel, number, range});
        }
    }
    void publish() {
        surface.generation = ++generation;
        engine->publish({std::make_shared<const model::Project>(project),
                         std::make_shared<const mapping::CompiledSurface>(surface)});
    }

    void ptr(const std::string& id, PointerPhase phase, float x = 0, float y = 0,
             PointerId pointer = 1, PointerKind kind = PointerKind::touch) const {
        PointerEvent ev;
        ev.pointerId = pointer;
        ev.phase = phase;
        ev.position = {x, y};
        ev.timestamp = clock.now();
        ev.kind = kind;
        engine->pointer(model::ControlId{id}, ev);
    }
    void tap(const std::string& id, float x = 0, float y = 0) {
        ptr(id, PointerPhase::down, x, y);
        ptr(id, PointerPhase::up, x, y);
    }
    void inbound(const midi::MidiEvent::Made& m, const std::string& port = "main") const {
        engine->applyIncoming({m.value(), model::LogicalPortId{port}});
    }
    [[nodiscard]] double value(const std::string& id) const {
        return engine->live(model::ControlId{id}).positions[0];
    }
    BehaviorOutput& out() { return script.next; }
};

const midi::Channel ch1{1};

}  // namespace

TEST_CASE("Engine: nothing published, everything is ignored", "[unit][control_engine]") {
    Fix f;
    f.ptr("x", PointerPhase::down);
    f.engine->cancelAllPointers();
    f.engine->resetSentState();
    f.engine->setPosition(model::ControlId{"x"}, "value", 0.5);
    f.engine->wheel(model::ControlId{"x"}, {});
    f.inbound(midi::MidiEvent::controlChange(ch1, 1, 1));
    CHECK(f.engine->pullFrame().changed.empty());
    CHECK(f.engine->live(model::ControlId{"x"}) == ControlLive{});
}

TEST_CASE("Engine: every outgoing kind is sent, deduplicated and tagged",
          "[unit][control_engine]") {
    Fix f;
    f.add("a", "fader");
    f.bind("a", false, true, TargetKind::cc, 1, 7);
    f.bind("a", false, true, TargetKind::programValue, 2, 0);
    f.bind("a", false, true, TargetKind::pitchBend, 3, 0, {0, 16383});
    f.bind("a", false, true, TargetKind::channelPressure, 4, 0);
    f.bind("a", false, true, TargetKind::note, 5, 60);
    f.bind("a", false, true, TargetKind::programEvent, 6, 9);
    f.publish();
    f.ptr("a", PointerPhase::down);
    f.out().positions[0] = 1.0;
    f.ptr("a", PointerPhase::move, 1, 1);
    CHECK(f.sink.take() == "B0 07 7F C1 7F E2 7F 7F D3 7F 94 3C 7F C5 09");
    CHECK(f.sink.messages.empty());
    f.ptr("a", PointerPhase::move, 2, 2);  // the same value: dedup, note stays on
    CHECK(f.sink.take().empty());
    f.out().positions[0] = 0.0;
    f.ptr("a", PointerPhase::move, 3, 3);
    CHECK(f.sink.take() == "B0 07 00 C1 00 E2 00 00 D3 00 84 3C 40");
    f.ptr("a", PointerPhase::up);
}

TEST_CASE("Engine: sent messages carry port, binding, cause and generation",
          "[unit][control_engine]") {
    Fix f;
    f.add("a", "fader", true);
    f.bind("a", false, true, TargetKind::cc, 1, 7, {}, "other");
    f.publish();
    f.ptr("a", PointerPhase::down);
    f.out().positions[0] = 0.0;  // inverted: raw 127
    f.ptr("a", PointerPhase::move);
    REQUIRE(f.sink.messages.size() == 1);
    CHECK(f.sink.messages[0].port == model::LogicalPortId{"other"});
    CHECK(f.sink.messages[0].binding == 0);
    CHECK(f.sink.messages[0].generation == 1);
    CHECK(f.sink.messages[0].event.value == 127);
}

TEST_CASE("Engine: an invalid message is not sent", "[unit][control_engine]") {
    Fix f;
    f.add("a", "fader");
    f.bind("a", false, true, TargetKind::cc, 1, 200);  // controller out of range
    f.publish();
    f.ptr("a", PointerPhase::down);
    f.out().positions[0] = 1.0;
    f.ptr("a", PointerPhase::move);
    CHECK(f.sink.messages.empty());
}

TEST_CASE("Engine: touch state, multi-touch and pointer bookkeeping", "[unit][control_engine]") {
    Fix f;
    f.add("a", "fader");
    f.add("l", "label");
    f.add("g", "ghost");
    f.publish();
    f.ptr("nope", PointerPhase::down);
    f.ptr("l", PointerPhase::down);  // no behaviour
    f.ptr("g", PointerPhase::down);  // type does not take touch
    f.ptr("a", PointerPhase::move);  // never held
    CHECK(f.script.pointers == 0);
    f.ptr("a", PointerPhase::down);
    CHECK(f.engine->live(model::ControlId{"a"}).touched);
    f.ptr("a", PointerPhase::down);           // the same pointer again
    f.ptr("a", PointerPhase::down, 0, 0, 2);  // a second finger on a single-touch control
    CHECK(f.script.pointers == 1);
    f.ptr("a", PointerPhase::up, 0, 0, 1);
    CHECK_FALSE(f.engine->live(model::ControlId{"a"}).touched);

    f.script.multi = true;
    f.ptr("a", PointerPhase::down, 0, 0, 1);
    f.ptr("a", PointerPhase::down, 0, 0, 2);
    CHECK(f.script.lastOthers == 1);
    f.ptr("a", PointerPhase::up, 0, 0, 1);
    CHECK(f.engine->live(model::ControlId{"a"}).touched);  // one finger is still down
    (void)f.engine->pullFrame();  // the first one reports the initial values
    f.ptr("a", PointerPhase::cancel, 0, 0, 2);
    CHECK(f.script.cancels == 1);
    CHECK_FALSE(f.engine->live(model::ControlId{"a"}).touched);
    const auto frame = f.engine->pullFrame();
    CHECK(std::count(frame.changed.begin(), frame.changed.end(), model::ControlId{"a"}) == 1);
    CHECK(f.engine->pullFrame().changed.empty());
}

TEST_CASE("Engine: cancelAllPointers releases every pointer and ends pulses",
          "[unit][control_engine]") {
    Fix f;
    f.add("a", "pad");
    f.bind("a", false, true, TargetKind::note, 1, 36);
    f.publish();
    f.script.multi = true;
    f.out().positions[0] = 1.0;
    f.ptr("a", PointerPhase::down, 0, 0, 1);
    f.out().pulse = true;
    f.ptr("a", PointerPhase::down, 0, 0, 2);
    f.out() = {};
    f.engine->cancelAllPointers();
    CHECK(f.script.cancels == 2);
    CHECK(f.sink.take() == "90 24 7F 80 24 40");
    CHECK_FALSE(f.engine->live(model::ControlId{"a"}).touched);
    CHECK(f.value("a") == 0);
}

TEST_CASE("Engine: a trigger pulse ends by itself, by the behaviour or by a new pulse",
          "[unit][control_engine]") {
    Fix f;
    f.add("a", "pad");
    f.bind("a", false, true, TargetKind::cc, 1, 20);
    f.publish();
    f.out().positions[0] = 1.0;
    f.out().pulse = true;
    f.ptr("a", PointerPhase::down);
    CHECK(f.sink.take() == "B0 14 7F");
    (void)f.engine->pullFrame();
    CHECK(f.sink.take().empty());
    f.clock.advance(100ms);
    (void)f.engine->pullFrame();
    CHECK(f.sink.take() == "B0 14 00");
    CHECK(f.value("a") == 0);

    f.out().pulse = false;
    f.ptr("a", PointerPhase::up);
    f.out().pulse = true;
    f.ptr("a", PointerPhase::down);  // pulse again
    CHECK(f.sink.take() == "B0 14 7F");
    f.out().pulse = false;
    f.out().endPulse = true;
    f.out().positions[0] = std::nullopt;
    f.ptr("a", PointerPhase::up);
    CHECK(f.sink.take() == "B0 14 00");
}

TEST_CASE("Engine: double tap is two quick taps close together", "[unit][control_engine]") {
    Fix f;
    f.add("a", "fader");
    f.publish();
    f.tap("a");
    f.clock.advance(100ms);
    f.ptr("a", PointerPhase::down, 5, 0);
    CHECK(f.script.lastDoubleTap);
    f.ptr("a", PointerPhase::up, 5, 0);
    f.clock.advance(100ms);
    f.ptr("a", PointerPhase::down, 5, 0);  // a double tap consumes both taps
    CHECK_FALSE(f.script.lastDoubleTap);
    f.ptr("a", PointerPhase::up, 5, 0);

    f.clock.advance(1s);  // too slow
    f.tap("a");
    f.clock.advance(400ms);
    f.ptr("a", PointerPhase::down);
    CHECK_FALSE(f.script.lastDoubleTap);
    f.ptr("a", PointerPhase::up);

    f.clock.advance(1s);  // too far
    f.tap("a", 0, 0);
    f.ptr("a", PointerPhase::down, 50, 0);
    CHECK_FALSE(f.script.lastDoubleTap);
    f.ptr("a", PointerPhase::up, 50, 0);

    f.clock.advance(1s);  // a drag is no tap; the slop depends on the device
    f.ptr("a", PointerPhase::down);
    f.ptr("a", PointerPhase::move, 6, 0);
    f.ptr("a", PointerPhase::up, 6, 0);
    f.ptr("a", PointerPhase::down, 6, 0);
    CHECK(f.script.lastDoubleTap);
    f.ptr("a", PointerPhase::up, 6, 0);
    f.clock.advance(1s);
    f.ptr("a", PointerPhase::down, 0, 0, 1, PointerKind::mouse);
    f.ptr("a", PointerPhase::move, 6, 0, 1, PointerKind::mouse);
    f.ptr("a", PointerPhase::up, 6, 0, 1, PointerKind::mouse);
    f.ptr("a", PointerPhase::down, 6, 0);
    CHECK_FALSE(f.script.lastDoubleTap);
}

TEST_CASE("Engine: inbound events set values, with touch priority and no send-back",
          "[unit][control_engine]") {
    Fix f;
    f.add("cc", "fader", true);
    f.add("pad", "pad");
    f.add("n", "fader");
    f.add("pc", "fader");
    f.add("pb", "fader");
    f.add("cp", "fader");
    f.bind("cc", true, true, TargetKind::cc, 1, 7);
    f.bind("pad", true, true, TargetKind::cc, 1, 8);
    f.bind("n", true, true, TargetKind::note, 1, 60);
    f.bind("pc", true, false, TargetKind::programValue, 1, 0);
    f.bind("pb", true, false, TargetKind::pitchBend, 1, 0, {0, 16383});
    f.bind("cp", true, false, TargetKind::channelPressure, 1, 0);
    f.publish();

    f.inbound(midi::MidiEvent::controlChange(ch1, 7, 127));
    CHECK(f.value("cc") == 0.0);  // inverted
    CHECK(f.engine->live(model::ControlId{"cc"}).lastInbound == f.clock.now());
    f.inbound(midi::MidiEvent::controlChange(ch1, 8, 3));
    CHECK(f.value("pad") == 1.0);  // binary snaps
    f.inbound(midi::MidiEvent::controlChange(ch1, 8, 0));
    CHECK(f.value("pad") == 0.0);
    f.inbound(midi::MidiEvent::noteOn(ch1, 60, 127));
    CHECK(f.value("n") == 1.0);
    f.inbound(midi::MidiEvent::noteOff(ch1, 60, 0));
    CHECK(f.value("n") == 0.0);
    f.inbound(midi::MidiEvent::noteOn(ch1, 60, 127));
    auto zero = midi::MidiEvent::noteOn(ch1, 60, 1).value();  // velocity 0 is a note off
    zero.value = 0;
    f.engine->applyIncoming({zero, model::LogicalPortId{"main"}});
    CHECK(f.value("n") == 0.0);
    f.inbound(midi::MidiEvent::programChange(ch1, 127));
    CHECK(f.value("pc") == 1.0);
    f.inbound(midi::MidiEvent::pitchBend(ch1, 16383));
    CHECK(f.value("pb") == 1.0);
    f.inbound(midi::MidiEvent::channelPressure(ch1, 127));
    CHECK(f.value("cp") == 1.0);
    CHECK(f.sink.messages.empty());

    // not matched: other channel, number, port, kind
    f.inbound(midi::MidiEvent::controlChange(midi::Channel{2}, 7, 0));
    f.inbound(midi::MidiEvent::controlChange(ch1, 99, 0));
    f.inbound(midi::MidiEvent::controlChange(ch1, 7, 0), "elsewhere");
    f.inbound(midi::MidiEvent::polyPressure(ch1, 60, 0));
    f.inbound(midi::MidiEvent::realtime(0xF8));
    f.inbound(midi::MidiEvent::controlChange14(ch1, 7, 0));
    f.inbound(midi::MidiEvent::nrpn(ch1, 1, 1, 7));
    f.inbound(midi::MidiEvent::rpn(ch1, 1, 1, 7));
    const std::uint8_t sx[] = {1};
    f.inbound(midi::MidiEvent::sysEx(sx, 1, 1));
    CHECK(f.value("cc") == 0.0);

    // a touched control ignores inbound values
    f.ptr("pb", PointerPhase::down);
    f.inbound(midi::MidiEvent::pitchBend(ch1, 0));
    CHECK(f.value("pb") == 1.0);
    f.ptr("pb", PointerPhase::up);
    f.inbound(midi::MidiEvent::pitchBend(ch1, 0));
    CHECK(f.value("pb") == 0.0);

    // the value that came in is the last one sent: an equal gesture value is not sent again
    f.ptr("cc", PointerPhase::down);
    f.out().positions[0] = 0.0;
    f.ptr("cc", PointerPhase::move);
    CHECK(f.sink.take().empty());
}

TEST_CASE("Engine: inbound for a channel whose control is unknown still sets the value",
          "[unit][control_engine]") {
    Fix f;
    f.add("a", "fader");
    f.bind("a", true, false, TargetKind::cc, 1, 7);
    f.project.pages[0].controls.clear();  // the surface knows the control, the project does not
    f.publish();
    f.inbound(midi::MidiEvent::controlChange(ch1, 7, 127));
    f.engine->setPosition(model::ControlId{"a"}, "value", 0.5);
    f.engine->setPosition(model::ControlId{"a"}, "nope", 0.5);
    CHECK(f.engine->pullFrame().changed.empty());
}

TEST_CASE("Engine: setPosition and wheel", "[unit][control_engine]") {
    Fix f;
    f.add("a", "fader");
    f.add("l", "label");
    f.bind("a", false, true, TargetKind::cc, 1, 7);
    f.publish();
    f.engine->setPosition(model::ControlId{"a"}, "value", 0.5);
    CHECK(f.value("a") == 0.5);
    CHECK(f.sink.messages.empty());
    CHECK(f.engine->pullFrame().changed == std::vector{model::ControlId{"a"}});

    f.out().positions[0] = 1.0;
    f.engine->wheel(model::ControlId{"a"}, {});
    CHECK(f.script.wheels == 1);
    CHECK(f.sink.take() == "B0 07 7F");
    f.engine->wheel(model::ControlId{"l"}, {});
    f.engine->wheel(model::ControlId{"nope"}, {});
    CHECK(f.script.wheels == 1);
}

TEST_CASE("Engine: resetSentState makes the next equal value go out again",
          "[unit][control_engine]") {
    Fix f;
    f.add("a", "fader");
    f.bind("a", false, true, TargetKind::cc, 1, 7);
    f.publish();
    f.out().positions[0] = 1.0;
    f.ptr("a", PointerPhase::down);
    CHECK(f.sink.take() == "B0 07 7F");
    f.ptr("a", PointerPhase::move);
    CHECK(f.sink.take().empty());
    f.engine->resetSentState();
    f.ptr("a", PointerPhase::move);
    CHECK(f.sink.take() == "B0 07 7F");
}

TEST_CASE("Engine: publish keeps values and sent state of unchanged bindings",
          "[unit][control_engine]") {
    Fix f;
    f.add("a", "fader", false, 0.25);
    f.bind("a", true, true, TargetKind::cc, 1, 7);
    f.publish();
    CHECK(f.value("a") == 0.25);
    f.out().positions[0] = 1.0;
    f.ptr("a", PointerPhase::down);
    f.ptr("a", PointerPhase::up);
    f.sink.take();
    f.clock.advance(50ms);
    f.publish();  // the same project and bindings: value and last sent value carry over
    CHECK(f.value("a") == 1.0);
    f.ptr("a", PointerPhase::down);
    CHECK(f.sink.take().empty());

    // a new control starts at its default; a held pointer stays held
    f.add("b", "fader", false, 0.75);
    f.publish();
    CHECK(f.value("b") == 0.75);
    CHECK(f.engine->live(model::ControlId{"a"}).touched);
    f.ptr("a", PointerPhase::up);
    CHECK_FALSE(f.engine->live(model::ControlId{"a"}).touched);

    // a control that left takes its held pointer with it
    f.ptr("b", PointerPhase::down);
    f.project.pages[0].controls.pop_back();
    f.surface.channels.pop_back();
    f.publish();
    CHECK_FALSE(f.engine->live(model::ControlId{"b"}).touched);

    // an unknown type is skipped
    f.project.pages[0].controls.push_back(makeControl("u", "unregistered"));
    f.publish();
    CHECK(f.engine->live(model::ControlId{"u"}) == ControlLive{});

    // publishing nothing clears everything
    f.engine->publish({});
    CHECK(f.engine->live(model::ControlId{"a"}) == ControlLive{});
}

TEST_CASE("Engine: publish ends a note whose binding goes away or is retargeted",
          "[unit][control_engine]") {
    Fix f;
    f.add("a", "pad");
    f.add("b", "pad");
    f.bind("a", false, true, TargetKind::note, 1, 60);
    f.bind("b", false, true, TargetKind::note, 1, 61);
    f.publish();
    f.out().positions[0] = 1.0;
    f.ptr("a", PointerPhase::down);
    f.ptr("b", PointerPhase::down);
    f.ptr("a", PointerPhase::up);
    f.ptr("b", PointerPhase::up);
    CHECK(f.sink.take() == "90 3C 7F 90 3D 7F");

    f.surface.outgoing[0].number = 62;  // a retargeted
    f.surface.outgoing.pop_back();      // b deleted
    f.publish();
    CHECK(f.sink.take() == "80 3C 40 80 3D 40");

    // another project: the same note-off rule, and the old values are not carried
    f.ptr("a", PointerPhase::down);
    f.ptr("a", PointerPhase::up);
    f.sink.take();
    f.project.id = model::ProjectId{"other"};
    f.publish();
    CHECK(f.sink.take() == "80 3E 40");
}

TEST_CASE("Engine: a note held by an inbound value is ended the same way",
          "[unit][control_engine]") {
    Fix f;
    f.add("a", "pad");
    f.bind("a", true, true, TargetKind::note, 1, 60);
    f.publish();
    f.inbound(midi::MidiEvent::noteOn(ch1, 60, 100));
    f.surface.incoming.clear();
    f.surface.outgoing.clear();
    f.surface.bindings.clear();
    f.publish();
    CHECK(f.sink.take() == "80 3C 40");
}

TEST_CASE("Engine: recall sends untouched channels with dedup, skips touched ones (FB-12)",
          "[unit][control_engine]") {
    Fix f;
    f.add("a", "fader");
    f.add("b", "fader");
    f.bind("a", false, true, TargetKind::cc, 1, 7);
    f.bind("b", false, true, TargetKind::cc, 1, 8);
    f.publish();
    const std::vector<model::PresetEntry> scene{{model::ControlId{"a"}, {{"value", 1.0}}},
                                                {model::ControlId{"b"}, {{"value", 1.0}}},
                                                {model::ControlId{"nope"}, {{"value", 1.0}}},
                                                {model::ControlId{"a"}, {{"nope", 1.0}}}};
    f.ptr("b", PointerPhase::down);  // touched: neither applied nor sent
    f.engine->recall(scene);
    CHECK(f.sink.take() == "B0 07 7F");
    CHECK(f.value("a") == 1.0);
    CHECK(f.value("b") == 0.0);
    f.engine->recall(scene);  // same value again: dedup
    CHECK(f.sink.take().empty());
}

TEST_CASE("Engine: snapshot holds continuous channels only", "[unit][control_engine]") {
    Fix f;
    f.add("a", "fader");
    f.add("p", "pad");
    f.add("l", "label");
    f.publish();
    f.engine->setPosition(model::ControlId{"a"}, "value", 0.25);
    const auto s = f.engine->snapshot();
    REQUIRE(s.size() == 1);
    CHECK(s[0].control == model::ControlId{"a"});
    CHECK(s[0].values == std::vector<std::pair<std::string, double>>{{"value", 0.25}});
}

TEST_CASE("Engine: snapshot leaves out a channel that is not part of a scene",
          "[unit][control_engine]") {
    Fix f;
    f.add("a", "fader");
    f.add("m", "morph");
    f.publish();
    f.engine->setPosition(model::ControlId{"m"}, "value", 0.5);
    const auto s = f.engine->snapshot();
    REQUIRE(s.size() == 1);
    CHECK(s[0].control == model::ControlId{"a"});
    CHECK(f.value("m") == 0.5);
}

TEST_CASE("Engine: a third channel kept out of scenes is not snapshotted or recalled",
          "[unit][control_engine]") {
    Fix f;
    f.add("t", "tri");
    // ControlLive holds two positions only, so the third channel is observed on the wire: cc 20
    const auto channel = *f.surface.channelOf(model::ControlId{"t"}, "c");
    f.surface.bindings.push_back({model::ControlId{"t"}, model::BindingId{"b0"}});
    f.surface.outgoing.push_back(
        {0, channel, model::LogicalPortId{"main"}, TargetKind::cc, 1, 20, mapping::RangeMapping{}});
    f.publish();
    f.engine->setPosition(model::ControlId{"t"}, "c", 0.5);
    const auto s = f.engine->snapshot();
    REQUIRE(s.size() == 1);
    CHECK(s[0].values.size() == 2);
    f.engine->recall(std::vector<model::PresetEntry>{{model::ControlId{"t"}, {{"c", 1.0}}}});
    CHECK(f.sink.take().empty());  // recall would send B0 14 7F
}

TEST_CASE("Engine: recall skips a channel kept out of scenes", "[unit][control_engine]") {
    Fix f;
    f.add("m", "morph");
    f.publish();
    f.engine->recall(std::vector<model::PresetEntry>{{model::ControlId{"m"}, {{"value", 1.0}}}});
    CHECK(f.value("m") == 0.0);
}

TEST_CASE("Engine: recall follows invert, coerces binary, skips gate channels",
          "[unit][control_engine]") {
    Fix f;
    f.add("a", "fader", true);
    f.add("p", "pad");
    f.add("g", "gatepad");
    f.bind("a", false, true, TargetKind::cc, 1, 7);
    f.bind("p", false, true, TargetKind::cc, 1, 8);
    f.bind("g", false, true, TargetKind::cc, 1, 9);
    f.publish();
    f.engine->recall(std::vector<model::PresetEntry>{{model::ControlId{"a"}, {{"value", 1.0}}},
                                                     {model::ControlId{"p"}, {{"value", 0.5}}},
                                                     {model::ControlId{"g"}, {{"value", 1.0}}}});
    // the stored position is pre-invert: 1.0 sends 0 on an inverted fader (DATA_MODEL §8)
    CHECK(f.sink.take() == "B0 07 00 B0 08 7F");
    CHECK(f.value("a") == 1.0);
    CHECK(f.value("p") == 1.0);
    CHECK(f.value("g") == 0.0);
}
