// Scale `steps` on knob and fader (MIDI_SPEC.md §8.1): positions quantized to N steps.

#include "Rig.h"

#include "ms/controls/StepLabels.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace ms;
using namespace ms::controls::test;

namespace {

void stepped(Rig& r, const char* type, const char* labels = "A,B,C,D",
             std::vector<std::pair<std::string, model::PropertyValue>> extra = {}) {
    extra.emplace_back("scale", std::string{"steps"});
    extra.emplace_back("stepLabels", std::string{labels});
    r.add(control("c", type, std::move(extra)));
    r.bind("c", "value", model::Direction::out, TargetKind::cc, 1, 7, {0, 127});
    r.publish();
}

}  // namespace

TEST_CASE("steps: labels are trimmed, empty ones dropped, 2 to 16 allowed", "[unit][controls]") {
    CHECK(controls::parseStepLabels(" a , b,,c ") == std::vector<std::string>{"a", "b", "c"});
    CHECK(controls::parseStepLabels("a").empty());
    CHECK(controls::parseStepLabels("a,,").empty());
    CHECK(controls::parseStepLabels("1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16").size() == 16);
    CHECK(controls::parseStepLabels("1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17").empty());
}

TEST_CASE("steps: a fader drag over 4 steps sends 0, 42, 85, 127 and only on a change",
          "[unit][controls]") {
    Rig r;
    stepped(r, "fader");
    r.down("c", 50, 100);                // absolute: the bottom
    CHECK(r.sink.take() == "B0 07 00");  // the touch-down sends step 0
    r.move("c", 50, 70);                 // 0.30 -> step 1
    CHECK(r.sink.take() == "B0 07 2A");
    r.move("c", 50, 65);  // 0.35 -> still step 1
    CHECK(r.sink.take().empty());
    r.move("c", 50, 30);  // 0.70 -> step 2
    CHECK(r.sink.take() == "B0 07 55");
    r.move("c", 50, 0);  // 1.0 -> step 3
    CHECK(r.sink.take() == "B0 07 7F");
}

TEST_CASE("steps: a relative drag accumulates small moves into a step", "[unit][controls]") {
    Rig r;
    stepped(r, "knob");
    r.down("c", 50, 50);
    for (int y = 49; y >= -50; --y) {  // 100 pt up in 1 pt events: half the range
        r.move("c", 50, static_cast<float>(y));
    }
    CHECK(r.value("c") == 2.0 / 3.0);  // 0.5 of the way rounds to step 2 (0.667)
}

TEST_CASE("steps: reset and spring return land on a step", "[unit][controls]") {
    Rig r;
    stepped(r, "fader", "A,B,C,D", {{"defaultValue", 0.5}, {"springReturn", true}});
    r.down("c", 50, 0);  // top: step 3
    CHECK(r.value("c") == 1.0);
    r.up("c", 50, 0);  // spring back to the default 0.5: nearest step 2/3
    CHECK(r.value("c") == 2.0 / 3.0);
}

TEST_CASE("steps: fewer than two labels leave the control continuous", "[unit][controls]") {
    Rig r;
    stepped(r, "fader", "Only");
    r.down("c", 50, 70);
    CHECK(r.value("c") == Catch::Approx(0.3));
}

TEST_CASE("steps: an absolute knob with two steps drags across both ways", "[unit][controls]") {
    Rig r;
    stepped(r, "knob", "Off,On", {{"touchMode", std::string{"absolute"}}});
    r.down("c", 20, 72);  // lower left: the start of the arc
    CHECK(r.value("c") == 0.0);
    for (const auto [x, y] :
         {std::pair{10.F, 42.F}, {30.F, 10.F}, {55.F, 2.F}, {90.F, 42.F}, {80.F, 72.F}}) {
        r.move("c", x, y);
    }
    CHECK(r.value("c") == 1.0);
    for (const auto [x, y] :
         {std::pair{90.F, 42.F}, {55.F, 2.F}, {30.F, 10.F}, {10.F, 42.F}, {20.F, 72.F}}) {
        r.move("c", x, y);
    }
    CHECK(r.value("c") == 0.0);
}

TEST_CASE("steps: a double tap resets a stepped fader onto a step", "[unit][controls]") {
    Rig r;
    stepped(r, "fader", "A,B,C,D", {{"defaultValue", 0.5}, {"doubleTapReset", true}});
    r.down("c", 50, 0);
    r.up("c", 50, 0);
    r.down("c", 50, 0);
    CHECK(r.value("c") == 2.0 / 3.0);
}

TEST_CASE("steps: recall snaps to a step like a gesture", "[unit][controls]") {
    Rig r;
    stepped(r, "fader");
    r.engine.recall(std::vector<model::PresetEntry>{{model::ControlId{"c"}, {{"value", 0.4}}}});
    CHECK(r.sink.take() == "B0 07 2A");  // 0.4 -> step 1, as a drag to step 1 sends
    CHECK(r.value("c") == 1.0 / 3.0);
}
