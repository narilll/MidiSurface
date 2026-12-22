// T-074 and R2-02: cancel, wheel, double-tap and ⌥-click reset, fine adjustment, sent-state reset
// (UI_UX_SPEC.md §1.1, UX-CTL-04, -07, -08; MIDI_SPEC.md §9.2, §13).

#include "Rig.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>

using namespace ms;
using namespace ms::controls::test;
using Catch::Approx;
using control_engine::Modifiers;
using control_engine::WheelEvent;
using model::Direction;

namespace {

const foundation::Size kFader{64, 254};  // vertical: y = 254 - 2·raw gives raw on cc 0-127

void pointer(Rig& r, const std::string& id, PointerPhase phase, float x, float y,
             PointerKind kind = PointerKind::touch, Modifiers modifiers = {},
             foundation::Size size = {100, 100}) {
    PointerEvent ev;
    ev.pointerId = 1;
    ev.phase = phase;
    ev.position = {x, y};
    ev.controlSize = size;
    ev.timestamp = r.clock.now();
    ev.kind = kind;
    ev.modifiers = modifiers;
    r.engine.pointer(model::ControlId{id}, ev);
}

void tap(Rig& r, const std::string& id, float x = 50, float y = 50, Modifiers modifiers = {},
         foundation::Size size = {100, 100}) {
    pointer(r, id, PointerPhase::down, x, y, PointerKind::touch, modifiers, size);
    pointer(r, id, PointerPhase::up, x, y, PointerKind::touch, modifiers, size);
}

void wheel(Rig& r, const std::string& id, float dx, float dy, bool precise = false,
           Modifiers modifiers = {}) {
    WheelEvent ev;
    ev.deltaX = dx;
    ev.deltaY = dy;
    ev.precise = precise;
    ev.modifiers = modifiers;
    ev.timestamp = r.clock.now();
    r.engine.wheel(model::ControlId{id}, ev);
}

bool changed(Rig& r, const std::string& id) {
    const auto frame = r.engine.pullFrame();
    return std::find(frame.changed.begin(), frame.changed.end(), model::ControlId{id}) !=
           frame.changed.end();
}

// A knob at 0.8 (from 0.25, relative drag of 110 pt up), default 0.25, on cc 1.
Rig& knobAway(Rig& r) {
    r.add(control("k", "knob", {{"defaultValue", 0.25}}));
    r.bind("k", "value", Direction::out, TargetKind::cc, 1, 1);
    r.publish();
    pointer(r, "k", PointerPhase::down, 50, 200);
    pointer(r, "k", PointerPhase::move, 50, 90);
    pointer(r, "k", PointerPhase::up, 50, 90);
    REQUIRE(r.value("k") == Approx(0.8));
    r.sink.take();
    return r;
}

}  // namespace

TEST_CASE("engine: cancelAllPointers releases every held note", "[unit][controls]") {
    Rig r;
    r.add(control("d1", "drumPad"));
    r.add(control("d2", "drumPad"));
    r.bind("d1", "value", Direction::out, TargetKind::note, 1, 36);
    r.bind("d2", "value", Direction::out, TargetKind::note, 1, 38);
    r.publish();
    r.down("d1", 0, 0, 1);
    r.down("d2", 0, 0, 2);
    CHECK(r.sink.take() == "90 24 7F 90 26 7F");
    r.engine.cancelAllPointers();
    CHECK(r.sink.take() == "80 26 40 80 24 40");
    CHECK_FALSE(r.engine.live(model::ControlId{"d1"}).touched);
}

TEST_CASE("engine: cancel sends the off value of a held momentary button", "[unit][controls]") {
    Rig r;
    r.add(control("b", "button"));
    r.bind("b", "value", Direction::out, TargetKind::cc, 1, 64);
    r.publish();
    r.down("b");
    CHECK(r.sink.take() == "B0 40 7F");
    r.engine.cancelAllPointers();
    CHECK(r.sink.take() == "B0 40 00");
    CHECK_FALSE(r.engine.live(model::ControlId{"b"}).touched);
}

TEST_CASE("engine: wheel changes the value without touching", "[unit][controls]") {
    Rig r;
    r.add(control("k", "knob"));
    r.bind("k", "value", Direction::out, TargetKind::cc, 1, 1);
    r.publish();
    (void)r.engine.pullFrame();
    wheel(r, "k", 0, -10);  // ten lines up
    CHECK(r.value("k") == Approx(0.1));
    CHECK(r.sink.take() == "B0 01 0D");
    CHECK_FALSE(r.engine.live(model::ControlId{"k"}).touched);
    CHECK(changed(r, "k"));
    wheel(r, "unknown", 0, -1);  // ignored
    CHECK(r.sink.take().empty());
}

TEST_CASE("engine: lastRaw reset makes the next value send", "[unit][controls]") {
    Rig r;
    r.add(control("f", "fader"));
    r.add(control("d", "drumPad"));
    r.bind("f", "value", Direction::out, TargetKind::cc, 1, 7);
    r.bind("d", "value", Direction::out, TargetKind::note, 1, 36);
    r.publish();
    r.down("f", 0, 254 - 128, 1, kFader);
    r.up("f", 0, 254 - 128, 1, kFader);
    CHECK(r.sink.take() == "B0 07 40");
    r.down("f", 0, 254 - 128, 1, kFader);
    r.up("f", 0, 254 - 128, 1, kFader);
    CHECK(r.sink.take().empty());  // dedup

    r.down("d", 0, 0, 2);
    CHECK(r.sink.take() == "90 24 7F");
    r.engine.resetSentState();  // the held note goes off without a note off
    CHECK(r.sink.take().empty());
    r.up("d", 0, 0, 2);
    CHECK(r.sink.take().empty());

    r.down("f", 0, 254 - 128, 1, kFader);
    CHECK(r.sink.take() == "B0 07 40");
}

TEST_CASE("engine: two taps within the section 1.1 limits are a double tap", "[unit][controls]") {
    SECTION("within 300 ms and 16 pt: reset to default, sent") {
        Rig r;
        knobAway(r);
        tap(r, "k");
        r.clock.advance(300ms);
        tap(r, "k", 50 + 16, 50);
        CHECK(r.value("k") == Approx(0.25));
        CHECK(r.sink.take() == "B0 01 20");
    }
    SECTION("after 301 ms: no reset") {
        Rig r;
        knobAway(r);
        tap(r, "k");
        r.clock.advance(301ms);
        tap(r, "k");
        CHECK(r.value("k") == Approx(0.8));
    }
    SECTION("17 pt apart: no reset") {
        Rig r;
        knobAway(r);
        tap(r, "k");
        r.clock.advance(100ms);
        tap(r, "k", 50, 50 + 17);
        CHECK(r.value("k") == Approx(0.8));
    }
    SECTION("the second tap of a double tap does not pair with a third") {
        Rig r;
        knobAway(r);
        tap(r, "k");
        tap(r, "k");
        CHECK(r.value("k") == Approx(0.25));
        pointer(r, "k", PointerPhase::down, 50, 50);    // a third tap at once, then a drag
        pointer(r, "k", PointerPhase::move, 50, -110);  // up 160 pt: 0.25 + 0.8
        pointer(r, "k", PointerPhase::up, 50, -110);
        CHECK(r.value("k") == 1);
    }
}

TEST_CASE("engine: a drag is no tap: two quick drags do not reset", "[unit][controls]") {
    SECTION("a drag, then a drag at once") {
        Rig r;
        knobAway(r);
        pointer(r, "k", PointerPhase::down, 50, 50);
        pointer(r, "k", PointerPhase::move, 50, 39);  // up 11 pt: past kTouchSlop
        pointer(r, "k", PointerPhase::up, 50, 39);
        const double after = r.value("k");
        r.clock.advance(100ms);
        pointer(r, "k", PointerPhase::down, 50, 50);
        CHECK(r.value("k") == Approx(after));
        pointer(r, "k", PointerPhase::up, 50, 50);
    }
    SECTION("a mouse press moved past kPointerSlop, then a click") {
        Rig r;
        knobAway(r);
        pointer(r, "k", PointerPhase::down, 50, 50, PointerKind::mouse);
        pointer(r, "k", PointerPhase::up, 55, 50, PointerKind::mouse);
        pointer(r, "k", PointerPhase::down, 50, 50, PointerKind::mouse);
        CHECK(r.value("k") == Approx(0.8));
    }
    SECTION("a drag, then two taps: the taps pair") {
        Rig r;
        knobAway(r);
        tap(r, "k");
        tap(r, "k");
        CHECK(r.value("k") == Approx(0.25));
    }
}

TEST_CASE("engine: taps on two controls are not a double tap", "[unit][controls]") {
    Rig r;
    knobAway(r);
    r.add(control("k2", "knob", {{"defaultValue", 0.25}}));
    r.publish();
    r.engine.setPosition(model::ControlId{"k2"}, "value", 0.6);
    tap(r, "k");
    r.clock.advance(50ms);
    tap(r, "k2");
    CHECK(r.value("k") == Approx(0.8));
    CHECK(r.value("k2") == Approx(0.6));
}

TEST_CASE("engine: a double tap resets both axes of an xyPad, not a fader", "[unit][controls]") {
    Rig r;
    r.add(control("xy", "xyPad", {{"defaultX", 0.2}, {"defaultY", 0.7}}));
    r.add(control("f", "fader", {{"defaultValue", 0.5}}));
    r.publish();
    // Absolute: the first tap jumps, the second resets.
    const foundation::Size size{100, 100};
    tap(r, "xy", 90, 90, {}, size);
    CHECK(r.value("xy", 0) == Approx(0.9));
    tap(r, "xy", 90, 90, {}, size);
    CHECK(r.value("xy", 0) == Approx(0.2));
    CHECK(r.value("xy", 1) == Approx(0.7));

    tap(r, "f", 0, 254, {}, kFader);
    tap(r, "f", 0, 254, {}, kFader);
    CHECK(r.value("f") == 0);  // faders reset with ⌥-click only
}

TEST_CASE("engine: alt-click resets knob, fader and xyPad and ignores the rest of the drag",
          "[unit][controls]") {
    Rig r;
    r.add(control("f", "fader", {{"defaultValue", 0.75}}));
    r.bind("f", "value", Direction::out, TargetKind::cc, 1, 7);
    r.add(control("xy", "xyPad"));
    r.publish();
    const Modifiers alt{.alt = true};
    pointer(r, "f", PointerPhase::down, 0, 254, PointerKind::mouse, alt, kFader);
    CHECK(r.value("f") == Approx(0.75));
    CHECK(r.sink.take() == "B0 07 5F");
    pointer(r, "f", PointerPhase::move, 0, 0, PointerKind::mouse, alt, kFader);
    pointer(r, "f", PointerPhase::up, 0, 0, PointerKind::mouse, alt, kFader);
    CHECK(r.value("f") == Approx(0.75));

    r.engine.setPosition(model::ControlId{"xy"}, "x", 1);
    pointer(r, "xy", PointerPhase::down, 0, 0, PointerKind::mouse, alt);
    CHECK(r.value("xy", 0) == Approx(0.5));
    CHECK(r.value("xy", 1) == Approx(0.5));

    Rig k;
    knobAway(k);
    pointer(k, "k", PointerPhase::down, 50, 50, PointerKind::mouse, alt);
    CHECK(k.value("k") == Approx(0.25));
}

TEST_CASE("engine: doubleTapReset on a fader resets to the centre, CC 64; default does not",
          "[unit][controls]") {
    Rig r;
    r.add(control("b", "fader", {{"defaultValue", 64.0 / 127.0}, {"doubleTapReset", true}}));
    r.bind("b", "value", Direction::out, TargetKind::cc, 1, 7);
    r.add(control("p", "fader", {{"defaultValue", 64.0 / 127.0}}));
    r.publish();
    tap(r, "b", 0, 254, {}, kFader);
    CHECK(r.value("b") == 0);
    static_cast<void>(r.sink.take());
    tap(r, "b", 0, 254, {}, kFader);
    CHECK(r.value("b") == Approx(64.0 / 127.0));
    CHECK(r.sink.take() == "B0 07 40");
    tap(r, "p", 0, 254, {}, kFader);
    tap(r, "p", 0, 254, {}, kFader);
    CHECK(r.value("p") == 0);  // a plain fader: ⌥-click only
}

TEST_CASE("engine: bipolar fader (defaultValue 64/127) alt-click lands on the centre, CC 64",
          "[unit][controls]") {
    Rig r;
    r.add(control("f", "fader", {{"defaultValue", 64.0 / 127.0}}));
    r.bind("f", "value", Direction::out, TargetKind::cc, 1, 7);
    r.publish();
    pointer(r, "f", PointerPhase::down, 0, 254, PointerKind::mouse, {.alt = true}, kFader);
    CHECK(r.value("f") == Approx(64.0 / 127.0));
    CHECK(r.sink.take() == "B0 07 40");
}

TEST_CASE("engine: wheel on knob, fader and xyPad", "[unit][controls]") {
    Rig r;
    r.add(control("k", "knob", {{"sensitivity", 2.0}}));
    r.add(control("f", "fader"));
    r.add(control("xy", "xyPad"));
    r.add(control("b", "button"));
    r.publish();

    wheel(r, "k", 0, -5);  // 5 lines × 0.01 × sensitivity 2
    CHECK(r.value("k") == Approx(0.1));
    wheel(r, "k", 10, 0, true);  // trackpad 10 pt right ÷ 200 × 2
    CHECK(r.value("k") == Approx(0.2));
    wheel(r, "k", 0, -10, false, {.shift = true});  // fine
    CHECK(r.value("k") == Approx(0.22));

    wheel(r, "f", 0, -20, true);  // 20 pt up ÷ 200
    CHECK(r.value("f") == Approx(0.1));
    wheel(r, "f", 0, 100, true);  // clamped
    CHECK(r.value("f") == 0);

    wheel(r, "xy", 20, 0, true);  // horizontal drives X
    CHECK(r.value("xy", 0) == Approx(0.6));
    CHECK(r.value("xy", 1) == Approx(0.5));
    wheel(r, "xy", 0, -3);  // vertical up drives Y
    CHECK(r.value("xy", 0) == Approx(0.6));
    CHECK(r.value("xy", 1) == Approx(0.53));

    wheel(r, "b", 0, -10);  // no wheel on buttons
    CHECK(r.value("b") == 0);
}

TEST_CASE("engine: Shift drags fine and turns an absolute drag relative", "[unit][controls]") {
    Rig r;
    r.add(control("k", "knob"));
    r.add(control("f", "fader"));
    r.publish();
    const Modifiers shift{.shift = true};
    pointer(r, "k", PointerPhase::down, 50, 100, PointerKind::mouse, shift);
    pointer(r, "k", PointerPhase::move, 50, 0, PointerKind::mouse, shift);  // 100 pt up
    CHECK(r.value("k") == Approx(0.05));

    r.engine.setPosition(model::ControlId{"f"}, "value", 0.5);
    pointer(r, "f", PointerPhase::down, 0, 254, PointerKind::mouse, shift, kFader);
    CHECK(r.value("f") == Approx(0.5));  // no jump
    pointer(r, "f", PointerPhase::move, 0, 254 - 127, PointerKind::mouse, shift, kFader);
    CHECK(r.value("f") == Approx(0.55));
}

TEST_CASE("engine: a touch held still for kFineHold drags fine", "[unit][controls]") {
    Rig r;
    r.add(control("k", "knob"));
    r.publish();
    pointer(r, "k", PointerPhase::down, 50, 100);
    pointer(r, "k", PointerPhase::move, 50, 97);  // within 4 pt, early: normal
    CHECK(r.value("k") == Approx(0.015));
    r.clock.advance(500ms);
    pointer(r, "k", PointerPhase::move, 50, 0);  // leaves the radius after the hold: fine
    CHECK(r.value("k") == Approx(0.015 + 0.0485));
    pointer(r, "k", PointerPhase::up, 50, 0);

    pointer(r, "k", PointerPhase::down, 50, 100);
    pointer(r, "k", PointerPhase::move, 50, 90);  // moved at once: normal for the gesture
    r.clock.advance(600ms);
    pointer(r, "k", PointerPhase::move, 50, 70);
    CHECK(r.value("k") == Approx(0.0635 + 0.15));
}

TEST_CASE(
    "engine: knob double-tap resets by default, not with doubleTapReset false; alt still does",
    "[unit][controls]") {
    Rig r;
    r.add(control("k", "knob", {{"defaultValue", 0.25}}));
    r.add(control("n", "knob", {{"defaultValue", 0.25}, {"doubleTapReset", false}}));
    r.publish();
    for (const char* id : {"k", "n"}) {
        r.engine.setPosition(model::ControlId{id}, "value", 1);
        tap(r, id, 0, 254, {}, kFader);
        tap(r, id, 0, 254, {}, kFader);
    }
    CHECK(r.value("k") == Approx(0.25));
    CHECK(r.value("n") != Approx(0.25));
    pointer(r, "n", PointerPhase::down, 0, 0, PointerKind::mouse, {.alt = true});
    CHECK(r.value("n") == Approx(0.25));
}

TEST_CASE("engine: springReturn returns knob, fader and xyPad to the default on up and cancel",
          "[unit][controls]") {
    Rig r;
    r.add(control("k", "knob", {{"defaultValue", 0.25}, {"springReturn", true}}));
    r.add(control("b", "fader", {{"defaultValue", 64.0 / 127.0}, {"springReturn", true}}));
    r.add(control("xy", "xyPad", {{"springReturn", true}}));
    r.add(control("p", "fader"));  // off: stays
    r.bind("k", "value", Direction::out, TargetKind::cc, 1, 1);
    r.bind("b", "value", Direction::out, TargetKind::cc, 1, 7);
    r.bind("xy", "x", Direction::out, TargetKind::cc, 1, 20);
    r.bind("xy", "y", Direction::out, TargetKind::cc, 1, 21);
    r.bind("p", "value", Direction::out, TargetKind::cc, 1, 8);
    r.publish();

    pointer(r, "k", PointerPhase::down, 50, 200);
    pointer(r, "k", PointerPhase::move, 50, 90);
    CHECK(r.value("k") == Approx(0.8));
    static_cast<void>(r.sink.take());
    pointer(r, "k", PointerPhase::up, 50, 90);
    CHECK(r.value("k") == Approx(0.25));
    CHECK(r.sink.take() == "B0 01 20");  // 0.25 → 32

    pointer(r, "b", PointerPhase::down, 0, 0, PointerKind::touch, {}, kFader);
    CHECK(r.value("b") == Approx(1.0));
    static_cast<void>(r.sink.take());
    pointer(r, "b", PointerPhase::up, 0, 0, PointerKind::touch, {}, kFader);
    CHECK(r.value("b") == Approx(64.0 / 127.0));  // the bipolar centre
    CHECK(r.sink.take() == "B0 07 40");

    pointer(r, "xy", PointerPhase::down, 100, 0);
    static_cast<void>(r.sink.take());
    pointer(r, "xy", PointerPhase::up, 100, 0);
    CHECK(r.value("xy", 0) == Approx(0.5));
    CHECK(r.value("xy", 1) == Approx(0.5));
    CHECK(r.sink.take() == "B0 14 40 B0 15 40");

    pointer(r, "b", PointerPhase::down, 0, 0, PointerKind::touch, {}, kFader);  // cancel
    static_cast<void>(r.sink.take());
    r.engine.cancelAllPointers();
    CHECK(r.value("b") == Approx(64.0 / 127.0));
    CHECK(r.sink.take() == "B0 07 40");
    CHECK_FALSE(r.engine.live(model::ControlId{"b"}).touched);

    pointer(r, "p", PointerPhase::down, 0, 0, PointerKind::touch, {}, kFader);
    pointer(r, "p", PointerPhase::up, 0, 0, PointerKind::touch, {}, kFader);
    CHECK(r.value("p") == Approx(1.0));  // springReturn off
}

TEST_CASE("engine: springReturn does nothing after a reset gesture or on the wheel",
          "[unit][controls]") {
    Rig r;
    r.add(control("f", "fader", {{"defaultValue", 0.25}, {"springReturn", true}}));
    r.bind("f", "value", Direction::out, TargetKind::cc, 1, 7);
    r.publish();
    r.engine.setPosition(model::ControlId{"f"}, "value", 1);
    wheel(r, "f", 0, -1);
    CHECK(r.value("f") == Approx(1.0));
    pointer(r, "f", PointerPhase::down, 0, 0, PointerKind::mouse, {.alt = true}, kFader);
    static_cast<void>(r.sink.take());
    pointer(r, "f", PointerPhase::up, 0, 0, PointerKind::mouse, {.alt = true}, kFader);
    CHECK(r.value("f") == Approx(0.25));
    CHECK(r.sink.take().empty());
}
