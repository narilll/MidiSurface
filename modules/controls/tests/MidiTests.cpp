// Gesture → MIDI and MIDI → value through the Engine (MIDI_SPEC.md §6.1, §8.5, §9.4), with the
// real mapping::RangeMapping of WP-04.

#include "Rig.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <tuple>

using namespace ms;
using namespace ms::controls::test;
using Catch::Approx;
using model::Direction;
using MidiEvent = midi::MidiEvent;

namespace {

const midi::Channel ch1{1};
const foundation::Size kFader{64,
                              254};  // vertical, absolute: y = 254 - 2·raw gives raw on cc 0-127

float faderY(int raw) { return static_cast<float>(254 - (2 * raw)); }

Rig& withButton(Rig& r, const char* behavior) {
    r.add(control("b", "button", {{"behavior", std::string{behavior}}}));
    r.bind("b", "value", Direction::out, TargetKind::cc, 1, 64);
    r.publish();
    return r;
}

}  // namespace

TEST_CASE("midi: CTL-01 momentary button", "[unit][controls][needs:WP-04]") {
    Rig r;
    withButton(r, "momentary");
    r.down("b");
    CHECK(r.sink.take() == "B0 40 7F");
    r.up("b");
    CHECK(r.sink.take() == "B0 40 00");
}

TEST_CASE("midi: CTL-02 toggle button", "[unit][controls][needs:WP-04]") {
    Rig r;
    withButton(r, "toggle");
    r.down("b");
    CHECK(r.sink.take() == "B0 40 7F");
    r.up("b");
    CHECK(r.sink.take().empty());
    r.down("b");
    CHECK(r.sink.take() == "B0 40 00");
}

TEST_CASE("midi: CTL-03 trigger pulse at the first frame 100 ms after the press",
          "[unit][controls][needs:WP-04]") {
    Rig r;
    withButton(r, "trigger");
    r.down("b");
    CHECK(r.sink.take() == "B0 40 7F");
    r.clock.advance(100ms);
    (void)r.engine.pullFrame();
    CHECK(r.sink.take() == "B0 40 00");
    r.up("b");
    CHECK(r.sink.take().empty());
}

TEST_CASE("midi: CTL-04 a press during the pulse sends off then on",
          "[unit][controls][needs:WP-04]") {
    Rig r;
    withButton(r, "trigger");
    r.down("b");
    r.up("b");
    CHECK(r.sink.take() == "B0 40 7F");
    r.clock.advance(30ms);
    (void)r.engine.pullFrame();
    r.down("b");
    CHECK(r.sink.take() == "B0 40 00 B0 40 7F");
    r.clock.advance(99ms);
    (void)r.engine.pullFrame();
    CHECK(r.sink.take().empty());  // the pulse restarted
}

TEST_CASE("midi: CTL-05, CTL-10, CTL-11, VAL-12 drum pad velocity is range.max",
          "[unit][controls][needs:WP-04]") {
    const auto [min, max, on] =
        GENERATE(std::tuple{0, 100, "99 24 64"}, std::tuple{20, 100, "99 24 64"},
                 std::tuple{100, 0, "99 24 01"});
    Rig r;
    r.add(control("d", "drumPad"));
    r.bind("d", "value", Direction::out, TargetKind::note, 10, 36,
           {static_cast<std::uint16_t>(min), static_cast<std::uint16_t>(max)});
    r.publish();
    r.down("d");
    CHECK(r.sink.take() == on);
    r.up("d");
    CHECK(r.sink.take() == "89 24 40");
}

TEST_CASE("midi: CTL-06 drum pad with two touches", "[unit][controls][needs:WP-04]") {
    Rig r;
    r.add(control("d", "drumPad"));
    r.bind("d", "value", Direction::out, TargetKind::note, 10, 36, {0, 100});
    r.publish();
    r.down("d", 0, 0, 1);
    r.down("d", 0, 0, 2);
    CHECK(r.sink.take() == "99 24 64");
    r.up("d", 0, 0, 1);
    CHECK(r.sink.take().empty());
    r.up("d", 0, 0, 2);
    CHECK(r.sink.take() == "89 24 40");
}

TEST_CASE("midi: VAL-23 and VAL-24 program change as value and as event",
          "[unit][controls][needs:WP-04]") {
    Rig r;
    r.add(control("v", "button"));
    r.add(control("e", "button"));
    r.bind("v", "value", Direction::out, TargetKind::programValue, 1);
    r.bind("e", "value", Direction::out, TargetKind::programEvent, 1, 5);
    r.publish();
    r.down("v", 0, 0, 1);
    CHECK(r.sink.take() == "C0 7F");
    r.down("e", 0, 0, 2);
    CHECK(r.sink.take() == "C0 05");
    r.up("e", 0, 0, 2);
    CHECK(r.sink.take().empty());
}

TEST_CASE("midi: pitch bend and channel pressure from a fader", "[unit][controls][needs:WP-04]") {
    Rig r;
    r.add(control("f", "fader"));
    r.bind("f", "value", Direction::out, TargetKind::pitchBend, 2, 0, {0, 16383});
    r.bind("f", "value", Direction::out, TargetKind::channelPressure, 3);
    r.publish();
    r.down("f", 0, 50, 1, {64, 100});  // v 0.5
    CHECK(r.sink.take() == "E1 00 40 D2 40");
}

TEST_CASE("midi: bindings in array order, invert before the range, dedup on lastRaw",
          "[unit][controls][needs:WP-04]") {
    Rig r;
    r.add(control("f", "fader", {{"invert", true}}));
    r.bind("f", "value", Direction::out, TargetKind::cc, 1, 8);
    r.bind("f", "value", Direction::out, TargetKind::cc, 1, 7);
    r.publish();
    r.down("f", 0, 0, 1, {64, 127});  // top: p 1, v 0
    CHECK(r.sink.take() == "B0 08 00 B0 07 00");
    r.move("f", 0, 0.2F, 1, {64, 127});  // same raw
    CHECK(r.sink.take().empty());
    r.move("f", 0, 127, 1, {64, 127});
    CHECK(r.sink.take() == "B0 08 7F B0 07 7F");
}

TEST_CASE("midi: outgoing carries port, binding, generation and cause",
          "[unit][controls][needs:WP-04]") {
    Rig r;
    r.add(control("b", "button"));
    r.bind("b", "value", Direction::out, TargetKind::cc, 1, 64);
    r.publish();
    r.down("b");
    REQUIRE(r.sink.messages.size() == 1);
    const auto& m = r.sink.messages[0];
    CHECK(m.port == kMain);
    CHECK(m.binding == 0);
    CHECK(m.generation == 1);
    CHECK(m.cause == r.clock.now());
}

TEST_CASE("midi: one xyPad gesture sends the x bindings, then the y bindings",
          "[unit][controls][needs:WP-04]") {
    Rig r;
    r.add(control("xy", "xyPad"));
    r.bind("xy", "y", Direction::out, TargetKind::cc, 1, 2);
    r.bind("xy", "x", Direction::out, TargetKind::cc, 1, 1);
    r.publish();
    r.down("xy", 0, 0, 1, {127, 127});
    CHECK(r.sink.take() == "B0 01 00 B0 02 7F");
}

TEST_CASE("midi: cancel sends note off for every held note; a project switch for toggles",
          "[unit][controls][needs:WP-04]") {
    Rig r;
    r.add(control("d", "drumPad"));
    r.add(control("t", "button", {{"behavior", std::string{"toggle"}}}));
    r.bind("d", "value", Direction::out, TargetKind::note, 1, 36);
    r.bind("t", "value", Direction::out, TargetKind::note, 1, 40);
    r.publish();
    r.down("d", 0, 0, 1);
    r.down("t", 0, 0, 2);
    CHECK(r.sink.take() == "90 24 7F 90 28 7F");
    r.engine.cancelAllPointers();
    CHECK(r.sink.take() == "80 24 40");  // the toggle stays on

    r.project.id = model::ProjectId{"other"};
    r.publish();
    CHECK(r.sink.take() == "80 28 40");
}

TEST_CASE("midi: VAL-19 and VAL-20 inbound on gate and binary channels",
          "[unit][controls][needs:WP-04]") {
    Rig r;
    r.add(control("d", "drumPad"));
    r.add(control("b", "button"));
    r.bind("d", "value", Direction::in, TargetKind::note, 1, 36, {0, 100});
    r.bind("b", "value", Direction::in, TargetKind::cc, 1, 64);
    r.publish();
    r.receive(MidiEvent::noteOn(ch1, 36, 127));
    CHECK(r.value("d") == 1);
    r.receive(MidiEvent::noteOn(ch1, 36, 50));
    CHECK(r.value("d") == Approx(0.5));
    r.receive(MidiEvent::noteOff(ch1, 36, 64));
    CHECK(r.value("d") == 0);
    r.receive(MidiEvent::controlChange(ch1, 64, 1));
    CHECK(r.value("b") == 1);
    r.receive(MidiEvent::controlChange(ch1, 64, 0));
    CHECK(r.value("b") == 0);
    CHECK(r.sink.take().empty());
}

TEST_CASE("midi: FB-01 echoes after release are applied in order, nothing sent",
          "[unit][controls][needs:WP-04]") {
    Rig r;
    r.add(control("f", "fader"));
    r.bind("f", "value", Direction::inout, TargetKind::cc, 1, 7);
    r.publish();
    r.down("f", 0, faderY(64), 1, kFader);
    r.move("f", 0, faderY(65), 1, kFader);
    r.move("f", 0, faderY(66), 1, kFader);
    CHECK(r.sink.take() == "B0 07 40 B0 07 41 B0 07 42");
    r.up("f", 0, faderY(66), 1, kFader);
    for (const int raw : {64, 65, 66}) {
        r.receive(MidiEvent::controlChange(ch1, 7, raw));
        CHECK(r.value("f") == Approx(raw / 127.0));
    }
    CHECK(r.sink.take().empty());
}

TEST_CASE("midi: FB-02, FB-03 automation applies, a touched fader drops and discards",
          "[unit][controls][needs:WP-04]") {
    Rig r;
    r.add(control("f", "fader"));
    r.bind("f", "value", Direction::inout, TargetKind::cc, 1, 7);
    r.publish();
    r.receive(MidiEvent::controlChange(ch1, 7, 90));
    CHECK(r.value("f") == Approx(90 / 127.0));
    CHECK(r.engine.live(model::ControlId{"f"}).lastInbound == r.clock.now());
    CHECK(r.sink.take().empty());

    r.down("f", 0, faderY(10), 1, kFader);
    r.sink.take();
    r.receive(MidiEvent::controlChange(ch1, 7, 90));
    r.up("f", 0, faderY(10), 1, kFader);
    CHECK(r.value("f") == Approx(10 / 127.0).margin(0.004));
    CHECK(r.sink.take().empty());
}

TEST_CASE("midi: FB-05, FB-06 two knobs on one cc, touch priority per control",
          "[unit][controls][needs:WP-04]") {
    Rig r;
    r.add(control("k1", "knob"));
    r.add(control("k2", "knob"));
    r.bind("k1", "value", Direction::inout, TargetKind::cc, 1, 7);
    r.bind("k2", "value", Direction::inout, TargetKind::cc, 1, 7);
    r.publish();
    r.receive(MidiEvent::controlChange(ch1, 7, 30));  // FB-06
    CHECK(r.value("k1") == Approx(30 / 127.0));
    CHECK(r.value("k2") == Approx(30 / 127.0));

    r.engine.setPosition(model::ControlId{"k1"}, "value", 0);
    r.down("k1", 0, 0);
    r.move("k1", 0, static_cast<float>(-200.0 * 64 / 127));  // FB-05
    CHECK(r.sink.take() == "B0 07 40");
    r.receive(MidiEvent::controlChange(ch1, 7, 64));
    CHECK(r.value("k2") == Approx(64 / 127.0));
    CHECK(r.value("k1") == Approx(64 / 127.0));  // its own gesture value, the echo dropped
    CHECK(r.sink.take().empty());
}

TEST_CASE("midi: FB-07 a dragged xyPad drops feedback for both axes",
          "[unit][controls][needs:WP-04]") {
    Rig r;
    r.add(control("xy", "xyPad"));
    r.bind("xy", "x", Direction::inout, TargetKind::cc, 1, 1);
    r.bind("xy", "y", Direction::inout, TargetKind::cc, 1, 2);
    r.publish();
    r.down("xy", 50, 50);
    r.receive(MidiEvent::controlChange(ch1, 2, 80));
    CHECK(r.value("xy", 1) == Approx(0.5));
}

TEST_CASE("midi: FB-08 a gesture reproducing the received raw sends nothing",
          "[unit][controls][needs:WP-04]") {
    Rig r;
    r.add(control("f", "fader"));
    r.bind("f", "value", Direction::inout, TargetKind::cc, 1, 7);
    r.publish();
    r.receive(MidiEvent::controlChange(ch1, 7, 64));
    CHECK(r.value("f") == Approx(64 / 127.0));
    r.down("f", 0, faderY(64), 1, kFader);
    CHECK(r.sink.take().empty());
    r.move("f", 0, faderY(65), 1, kFader);
    CHECK(r.sink.take() == "B0 07 41");
}

TEST_CASE("midi: FB-09 hidden pages receive; other channels, numbers and ports do not match",
          "[unit][controls][needs:WP-04]") {
    Rig r;
    r.add(control("k", "knob"), 1);
    r.bind("k", "value", Direction::in, TargetKind::cc, 1, 7);
    r.publish();
    r.receive(MidiEvent::controlChange(midi::Channel{2}, 7, 10));
    r.receive(MidiEvent::controlChange(ch1, 8, 10));
    r.receive(MidiEvent::controlChange(ch1, 7, 10), model::LogicalPortId{"other"});
    CHECK(r.value("k") == 0);
    r.receive(MidiEvent::controlChange(ch1, 7, 100));
    CHECK(r.value("k") == Approx(100 / 127.0));
}

TEST_CASE("midi: a project compiled by mapping plays end to end", "[unit][controls][needs:WP-04]") {
    registry::ControlTypeRegistry types;
    control_engine::BehaviorRegistry behaviors;
    controls::registerBuiltinControls(types, behaviors);
    model::Project p;
    p.id = model::ProjectId{"p"};
    p.ports = {{kMain, "Main"}};
    p.defaults = {kMain, 1};
    model::Page page;
    page.id = model::PageId{"pg"};
    auto f = control("f", "fader");
    model::Binding b;
    b.id = model::BindingId{"b1"};
    b.source = "value";
    b.direction = Direction::inout;
    b.message = model::CcSpec{std::nullopt, 7};
    f.bindings.push_back(b);
    page.controls.push_back(f);
    p.pages.push_back(page);
    auto compiled = mapping::compile(p, types, 1);
    REQUIRE(compiled.ok());

    foundation::ManualClock clock;
    control_engine::RecordingMidiSink sink;
    control_engine::Engine engine{sink, behaviors, types, clock};
    engine.publish({std::make_shared<const model::Project>(p),
                    std::make_shared<const mapping::CompiledSurface>(compiled.value())});
    control_engine::PointerEvent ev;
    ev.position = {0, 0};
    ev.controlSize = {64, 100};
    engine.pointer(model::ControlId{"f"}, ev);
    CHECK(sink.take() == "B0 07 7F");
    ev.phase = control_engine::PointerPhase::up;
    engine.pointer(model::ControlId{"f"}, ev);
    engine.applyIncoming({MidiEvent::controlChange(ch1, 7, 0).value(), kMain});
    CHECK(engine.live(model::ControlId{"f"}).positions[0] == 0);
}

TEST_CASE("midi: an edit that deletes or retargets an on note sends its note off",
          "[unit][controls][needs:WP-04]") {
    Rig r;
    r.add(control("t", "button", {{"behavior", std::string{"toggle"}}}));
    r.bind("t", "value", Direction::out, TargetKind::note, 1, 60);
    r.publish();
    r.down("t");
    r.up("t");
    CHECK(r.sink.take() == "90 3C 7F");

    r.pending[0].number = 61;  // same binding id, new note
    r.publish();
    CHECK(r.sink.take() == "80 3C 40");

    r.down("t");  // toggles off: nothing is on any more
    r.up("t");
    r.down("t");
    r.up("t");
    CHECK(r.sink.take() == "90 3D 7F");
    r.pending.clear();  // binding deleted
    r.publish();
    CHECK(r.sink.take() == "80 3D 40");
}

TEST_CASE("midi: a retargeted cc does not dedup against the old target's last value",
          "[unit][controls][needs:WP-04]") {
    Rig r;
    r.add(control("f", "fader"));
    r.bind("f", "value", Direction::out, TargetKind::cc, 1, 7);
    r.publish();
    r.down("f", 0, faderY(64), 1, kFader);
    r.up("f", 0, faderY(64), 1, kFader);
    CHECK(r.sink.take() == "B0 07 40");
    r.publish();  // unchanged target: the state carries, dedup holds
    r.down("f", 0, faderY(64), 1, kFader);
    r.up("f", 0, faderY(64), 1, kFader);
    CHECK(r.sink.take().empty());
    r.pending[0].number = 8;
    r.publish();
    r.down("f", 0, faderY(64), 1, kFader);
    r.up("f", 0, faderY(64), 1, kFader);
    CHECK(r.sink.take() == "B0 08 40");
}

TEST_CASE("midi: inbound note on and off move the note state of an inout note binding",
          "[unit][controls][needs:WP-04]") {
    Rig r;
    r.add(control("t", "button", {{"behavior", std::string{"toggle"}}}));
    r.bind("t", "value", Direction::inout, TargetKind::note, 1, 60);
    r.publish();
    r.down("t");
    r.up("t");
    CHECK(r.sink.take() == "90 3C 7F");
    r.receive(MidiEvent::noteOff(ch1, 60, 64));
    CHECK(r.value("t") == 0);
    r.down("t");
    r.up("t");
    CHECK(r.sink.take() == "90 3C 7F");

    r.receive(MidiEvent::noteOff(ch1, 60, 64));
    r.receive(MidiEvent::noteOn(ch1, 60, 127));
    CHECK(r.value("t") == 1);
    r.down("t");
    r.up("t");
    CHECK(r.sink.take() == "80 3C 40");
}
