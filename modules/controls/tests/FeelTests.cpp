// The Feel (haptics cue) of a pointer event, returned by Engine::pointer (design: perform round 2).

#include "Rig.h"

#include <catch2/catch_test_macros.hpp>

using namespace ms;
using namespace ms::controls::test;
using control_engine::Feel;
using model::Direction;

namespace {

const foundation::Size kKeys{384, 200};
const foundation::Size kGrid{272, 272};
const foundation::Size kFader{64, 240};
constexpr float kWhiteY = 180;
constexpr float kRowY = 10;

}  // namespace

TEST_CASE("feel: buttons and drum pads press, toggles toggle, release is silent",
          "[unit][controls]") {
    Rig r;
    r.add(control("m", "button"));
    r.add(control("t", "button", {{"behavior", std::string{"toggle"}}}));
    r.add(control("d", "drumPad"));
    r.publish();
    CHECK(r.down("m", 0, 0, 1) == Feel::press);
    CHECK(r.up("m", 0, 0, 1) == Feel::none);
    CHECK(r.down("t", 0, 0, 2) == Feel::toggle);
    CHECK(r.up("t", 0, 0, 2) == Feel::none);
    CHECK(r.down("t", 0, 0, 2) == Feel::toggle);  // both directions
    CHECK(r.down("d", 0, 0, 3) == Feel::press);
    CHECK(r.up("d", 0, 0, 3) == Feel::none);
}

TEST_CASE("feel: keys press, a glissando onto a new key presses, octave and HOLD step",
          "[unit][controls]") {
    Rig r;
    r.add(control("kb", "keyboard"));
    r.bind("kb", "notes", Direction::inout, TargetKind::noteStream, 1);
    r.publish();
    CHECK(r.down("kb", 10, kWhiteY, 1, kKeys) == Feel::press);
    CHECK(r.move("kb", 15, kWhiteY, 1, kKeys) == Feel::none);  // same key
    CHECK(r.move("kb", 58, kWhiteY, 1, kKeys) == Feel::press);
    CHECK(r.up("kb", 58, kWhiteY, 1, kKeys) == Feel::none);
    for (int i = 0; i < 4; ++i) {
        CHECK(r.down("kb", 200, kRowY, 2, kKeys) == Feel::step);
        r.up("kb", 200, kRowY, 2, kKeys);
    }
    CHECK(r.engine.live(model::ControlId{"kb"}).octave == 4);
    CHECK(r.down("kb", 200, kRowY, 2, kKeys) == Feel::none);  // at the limit
    r.up("kb", 200, kRowY, 2, kKeys);
    CHECK(r.down("kb", 350, kRowY, 3, kKeys) == Feel::step);  // HOLD
    r.up("kb", 350, kRowY, 3, kKeys);
    CHECK(r.down("kb", 10, kWhiteY, 1, kKeys) == Feel::press);
    r.up("kb", 10, kWhiteY, 1, kKeys);                         // latched
    CHECK(r.down("kb", 10, kWhiteY, 1, kKeys) == Feel::step);  // the tap that unlatches
}

TEST_CASE("feel: padGrid pads press; bank, REPEAT and RATE step", "[unit][controls]") {
    Rig r;
    r.add(control("pg", "padGrid"));
    r.bind("pg", "notes", Direction::inout, TargetKind::noteStream, 10);
    r.publish();
    CHECK(r.down("pg", 30, 240, 1, kGrid) == Feel::press);
    CHECK(r.up("pg", 30, 240, 1, kGrid) == Feel::none);
    CHECK(r.down("pg", 250, 10, 2, kGrid) == Feel::step);  // +
    r.up("pg", 250, 10, 2, kGrid);
    CHECK(r.down("pg", 244, 48, 3, kGrid) == Feel::step);  // RPT
    r.up("pg", 244, 48, 3, kGrid);
    CHECK(r.down("pg", 244, 80, 4, kGrid) == Feel::step);   // a rate cell
    CHECK(r.move("pg", 244, 120, 4, kGrid) == Feel::step);  // slides to the next rate
    CHECK(r.move("pg", 244, 125, 4, kGrid) == Feel::none);  // same cell
    r.up("pg", 244, 125, 4, kGrid);
    CHECK(r.down("pg", 100, 10, 5, kGrid) == Feel::none);  // the readout
}

TEST_CASE("feel: a fader ticks at its default and at its end stops, not while it stays",
          "[unit][controls]") {
    Rig r;
    r.add(control("f", "fader", {{"defaultValue", 0.5}}));
    r.publish();
    CHECK(r.down("f", 10, 180, 1, kFader) == Feel::none);  // 0.5 → 0.25: leaves the default
    CHECK(r.move("f", 10, 150, 1, kFader) == Feel::none);
    CHECK(r.move("f", 10, 60, 1, kFader) == Feel::step);   // crosses 0.5
    CHECK(r.move("f", 10, 0, 1, kFader) == Feel::step);    // reaches 1
    CHECK(r.move("f", 10, -20, 1, kFader) == Feel::none);  // stays at the stop
    CHECK(r.move("f", 10, 120, 1, kFader) == Feel::step);  // lands on 0.5
}

TEST_CASE("feel: a knob with default 0 crossing nothing is silent; spring return ticks once",
          "[unit][controls]") {
    Rig r;
    r.add(control("k", "knob"));
    r.add(control("s", "fader", {{"defaultValue", 0.5}, {"springReturn", true}}));
    r.publish();
    CHECK(r.pointer("k", PointerPhase::down, 50, 50, 1, {88, 106}, PointerKind::mouse) ==
          Feel::none);
    CHECK(r.pointer("k", PointerPhase::move, 70, 50, 1, {88, 106}, PointerKind::mouse) ==
          Feel::none);
    CHECK(r.down("s", 10, 60, 2, kFader) == Feel::none);
    CHECK(r.up("s", 10, 60, 2, kFader) == Feel::step);
}
