// Snapshots of every painter (DESIGN_SYSTEM.md §11), compared with toText.
#include "PaintTestUtil.h"

#include <catch2/catch_test_macros.hpp>

using namespace ms::presentation;
using namespace ms::presentation::testing;

namespace {
struct Spec {
    const char* type;
    const char* anatomy;
    float w, h;
    const char* label;
};

std::string dyn(const Spec& c, float v, ControlVisualState state) {
    const auto s = staticInput(c.w, c.h, c.label, c.anatomy);
    auto d = dynamicInput(s, v, state, "64");
    d.pressHighlight = v;
    d.padLevel = v;
    return paintDynamic(painter(c.type), d);
}
std::string stat(const Spec& c) {
    return paintStatic(painter(c.type), staticInput(c.w, c.h, c.label, c.anatomy));
}
}  // namespace

TEST_CASE("paint: Knob snapshots", "[unit][presentation]") {
    const Spec c{"knob", "", 88, 106, "Cut"};
    CHECK(stat(c) == R"(rect 0 0 88 106 fill #0E0F12
ellipse 11.04 11.04 65.92 65.92 fill #1A1C21
arc 44 44 r40.48 -2.36 2.36 stroke #2C3038 7.04
text 0 88 88 18 "Cut" 12 medium #ECEEF2 center
)");
    CHECK(dyn(c, 0.F, ControlVisualState::idle) == R"(ellipse 9.86 67.1 11.04 11.04 fill #ECEEF2
text 0 32.75 88 22.5 "64" 15 semibold #ECEEF2 center
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::idle) == R"(arc 44 44 r40.48 -2.36 0 stroke #38C8F0 7.04
ellipse 38.48 -2 11.04 11.04 fill #ECEEF2
text 0 32.75 88 22.5 "64" 15 semibold #ECEEF2 center
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::touched) ==
          R"(arc 44 44 r40.48 -2.36 0 stroke #6AD6F4 7.04
ellipse 35.72 -4.76 16.56 16.56 fill #ECEEF2
text 0 32.75 88 22.5 "64" 15 semibold #ECEEF2 center
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::feedback) ==
          R"(arc 44 44 r40.48 -2.36 0 stroke #38C8F0 7.04
ellipse 38.48 -2 11.04 11.04 fill #ECEEF2
text 0 32.75 88 22.5 "64" 15 semibold #ECEEF2 center
ellipse 80 4 4 4 fill #ECEEF2
)");
    CHECK(dyn(c, 1.F, ControlVisualState::idle) ==
          R"(arc 44 44 r40.48 -2.36 2.36 stroke #38C8F0 7.04
ellipse 67.1 67.1 11.04 11.04 fill #ECEEF2
text 0 32.75 88 22.5 "64" 15 semibold #ECEEF2 center
)");
}

TEST_CASE("paint: FaderVertical snapshots", "[unit][presentation]") {
    const Spec c{"fader", "vertical", 64, 240, "Vol"};
    CHECK(stat(c) == R"(rect 0 0 64 240 fill #0E0F12
rrect 12 18 40 204 r4 fill #2C3038
text 0 222 64 18 "Vol" 12 medium #ECEEF2 center
)");
    CHECK(dyn(c, 0.F, ControlVisualState::idle) == R"(rect 8 218 48 4 fill #ECEEF2
text 0 0 64 18 "64" 15 semibold #ECEEF2 center
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::idle) == R"(rrect 12 120 40 102 r4 fill #38C8F0
rect 8 118 48 4 fill #ECEEF2
text 0 0 64 18 "64" 15 semibold #ECEEF2 center
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::touched) == R"(rrect 12 120 40 102 r4 fill #6AD6F4
rect 8 117 48 6 fill #ECEEF2
text 0 0 64 18 "64" 15 semibold #ECEEF2 center
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::feedback) == R"(rrect 12 120 40 102 r4 fill #38C8F0
rect 8 118 48 4 fill #ECEEF2
text 0 0 64 18 "64" 15 semibold #ECEEF2 center
ellipse 56 4 4 4 fill #ECEEF2
)");
    CHECK(dyn(c, 1.F, ControlVisualState::idle) == R"(rrect 12 18 40 204 r4 fill #38C8F0
rect 8 18 48 4 fill #ECEEF2
text 0 0 64 18 "64" 15 semibold #ECEEF2 center
)");
}

TEST_CASE("paint: FaderHorizontal snapshots", "[unit][presentation]") {
    const Spec c{"fader", "horizontal", 240, 64, "Vol"};
    CHECK(stat(c) == R"(rect 0 0 240 64 fill #0E0F12
rrect 0 22 240 38 r4 fill #2C3038
text 0 0 120 18 "Vol" 12 medium #ECEEF2 left
)");
    CHECK(dyn(c, 0.F, ControlVisualState::idle) == R"(rect 0 18 4 46 fill #ECEEF2
text 120 0 120 18 "64" 15 semibold #ECEEF2 right
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::idle) == R"(rrect 0 22 120 38 r4 fill #38C8F0
rect 118 18 4 46 fill #ECEEF2
text 120 0 120 18 "64" 15 semibold #ECEEF2 right
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::touched) == R"(rrect 0 22 120 38 r4 fill #6AD6F4
rect 117 18 6 46 fill #ECEEF2
text 120 0 120 18 "64" 15 semibold #ECEEF2 right
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::feedback) == R"(rrect 0 22 120 38 r4 fill #38C8F0
rect 118 18 4 46 fill #ECEEF2
text 120 0 120 18 "64" 15 semibold #ECEEF2 right
ellipse 232 4 4 4 fill #ECEEF2
)");
    CHECK(dyn(c, 1.F, ControlVisualState::idle) == R"(rrect 0 22 240 38 r4 fill #38C8F0
rect 236 18 4 46 fill #ECEEF2
text 120 0 120 18 "64" 15 semibold #ECEEF2 right
)");
}

TEST_CASE("paint: bipolar fader fills from the middle", "[unit][presentation]") {
    for (const bool vertical : {true, false}) {
        auto s = vertical ? staticInput(64, 240, "Vol", "vertical")
                          : staticInput(240, 64, "Vol", "horizontal");
        s.fillCentre = true;
        const auto at = [&](float v) {
            return paintDynamic(painter("fader"), dynamicInput(s, v, ControlVisualState::idle, ""));
        };
        const auto up = at(0.75F);
        const auto down = at(0.25F);
        CHECK(up != down);
        CHECK(at(0.5F).find("fill #38C8F0") == std::string::npos);  // no fill at the middle
        CHECK(at(0.5F).find("#A9AEB8") != std::string::npos);       // the centre tick
        if (vertical) {
            CHECK(up.starts_with("rrect 12 69 40 51 r4 fill #38C8F0"));     // 120 up to 69
            CHECK(down.starts_with("rrect 12 120 40 51 r4 fill #38C8F0"));  // 120 down to 171
        } else {
            CHECK(up.starts_with("rrect 120 22 60 38 r4 fill #38C8F0"));
            CHECK(down.starts_with("rrect 60 22 60 38 r4 fill #38C8F0"));
        }
    }
}

TEST_CASE("paint: bipolar knob arc runs from 12 o'clock", "[unit][presentation]") {
    auto s = staticInput(88, 106, "Pan", "");
    s.fillCentre = true;
    const auto at = [&](float v) {
        return paintDynamic(painter("knob"), dynamicInput(s, v, ControlVisualState::idle, ""));
    };
    CHECK(at(0.5F).find("arc") == std::string::npos);  // no arc at the middle
    CHECK(at(0.75F).starts_with("arc"));
    CHECK(at(0.25F).starts_with("arc"));
    CHECK(at(0.75F) != at(0.25F));
}

TEST_CASE("paint: Button snapshots", "[unit][presentation]") {
    const Spec c{"button", "momentary", 88, 56, "Go"};
    CHECK(stat(c) == R"(rect 0 0 88 56 fill #0E0F12
)");
    CHECK(dyn(c, 0.F, ControlVisualState::idle) == R"(rrect 0 0 88 56 r8 fill #21424F
rrect 0.5 0.5 87 55 r7.5 stroke #38C8F0 1
text 8 0 72 56 "Go" 12 medium #ECEEF2 center
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::idle) == R"(rrect 0 0 88 56 r8 fill #2D85A0
rrect 0.5 0.5 87 55 r7.5 stroke #38C8F0 1
text 8 0 72 56 "Go" 12 medium #0E0F12 center
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::touched) == R"(rrect 0 0 88 56 r8 fill #2D85A0
rrect 0.5 0.5 87 55 r7.5 stroke #38C8F0 1
text 8 0 72 56 "Go" 12 medium #0E0F12 center
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::feedback) == R"(rrect 0 0 88 56 r8 fill #2D85A0
rrect 0.5 0.5 87 55 r7.5 stroke #38C8F0 1
text 8 0 72 56 "Go" 12 medium #0E0F12 center
ellipse 80 4 4 4 fill #ECEEF2
)");
    CHECK(dyn(c, 1.F, ControlVisualState::idle) == R"(rrect 0 0 88 56 r8 fill #38C8F0
text 8 0 72 56 "Go" 12 medium #0E0F12 center
)");
}

TEST_CASE("paint: XyPad snapshots", "[unit][presentation]") {
    const Spec c{"xyPad", "", 240, 258, "XY"};
    CHECK(stat(c) == R"(rect 0 0 240 258 fill #0E0F12
rrect 0 0 240 240 r12 fill #1A1C21
rrect 0.5 0.5 239 239 r11.5 stroke #353943 1
line 60 0 60 240 stroke #24272E 1
line 0 60 240 60 stroke #24272E 1
line 120 0 120 240 stroke #24272E 1
line 0 120 240 120 stroke #24272E 1
line 180 0 180 240 stroke #24272E 1
line 0 180 240 180 stroke #24272E 1
text 0 240 240 18 "XY" 12 medium #ECEEF2 center
)");
    CHECK(dyn(c, 0.F, ControlVisualState::idle) == R"(line 0 240 240 240 stroke #38C8F099 1
line 0 0 0 240 stroke #38C8F099 1
ellipse -14 226 28 28 fill #38C8F0
text 8 8 224 18 "64" 12 medium #A9AEB8 left
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::idle) == R"(line 0 120 240 120 stroke #38C8F099 1
line 120 0 120 240 stroke #38C8F099 1
ellipse 106 106 28 28 fill #38C8F0
text 8 8 224 18 "64" 12 medium #A9AEB8 left
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::touched) == R"(line 0 120 240 120 stroke #38C8F0 1
line 120 0 120 240 stroke #38C8F0 1
ellipse 106 106 28 28 fill #38C8F0
ellipse 106 106 28 28 stroke #ECEEF2 2
text 8 8 224 18 "64" 12 medium #A9AEB8 left
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::feedback) == R"(line 0 120 240 120 stroke #38C8F099 1
line 120 0 120 240 stroke #38C8F099 1
ellipse 106 106 28 28 fill #38C8F0
text 8 8 224 18 "64" 12 medium #A9AEB8 left
ellipse 232 4 4 4 fill #ECEEF2
)");
    CHECK(dyn(c, 1.F, ControlVisualState::idle) == R"(line 0 0 240 0 stroke #38C8F099 1
line 240 0 240 240 stroke #38C8F099 1
ellipse 226 -14 28 28 fill #38C8F0
text 8 8 224 18 "64" 12 medium #A9AEB8 left
)");
}

TEST_CASE("paint: DrumPad snapshots", "[unit][presentation]") {
    const Spec c{"drumPad", "", 96, 96, "Kick"};
    CHECK(stat(c) == R"(rect 0 0 96 96 fill #0E0F12
)");
    CHECK(dyn(c, 0.F, ControlVisualState::idle) == R"(rrect 0 0 96 96 r8 fill #21424F
text 8 8 80 18 "Kick" 12 medium #ECEEF2 left
text 8 70 80 18 "64" 15 semibold #ECEEF2 right
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::idle) == R"(rrect 0 0 96 96 r8 fill #3B7689
text 8 8 80 18 "Kick" 12 medium #0E0F12 left
text 8 70 80 18 "64" 15 semibold #0E0F12 right
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::touched) == R"(rrect 0 0 96 96 r8 fill #3B7689
text 8 8 80 18 "Kick" 12 medium #0E0F12 left
text 8 70 80 18 "64" 15 semibold #0E0F12 right
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::feedback) == R"(rrect 0 0 96 96 r8 fill #3B7689
text 8 8 80 18 "Kick" 12 medium #0E0F12 left
text 8 70 80 18 "64" 15 semibold #0E0F12 right
ellipse 88 4 4 4 fill #ECEEF2
)");
    CHECK(dyn(c, 1.F, ControlVisualState::idle) == R"(rrect 0 0 96 96 r8 fill #6AD6F4
text 8 8 80 18 "Kick" 12 medium #0E0F12 left
text 8 70 80 18 "64" 15 semibold #0E0F12 right
)");
}

TEST_CASE("paint: Label snapshots", "[unit][presentation]") {
    const Spec c{"label", "", 120, 24, "Hello"};
    CHECK(stat(c) == R"(rect 0 0 120 24 fill #0E0F12
text 0 0 120 24 "Hello" 12 medium #ECEEF2 left
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::idle).empty());
}

TEST_CASE("paint: Group snapshots", "[unit][presentation]") {
    const Spec c{"group", "", 320, 240, "Mixer"};
    CHECK(stat(c) == R"(rect 0 0 320 240 fill #0E0F12
rrect 0 0 320 240 r12 fill #14161A
rrect 0.5 0.5 319 239 r11.5 stroke #24272E 1
text 12 0 296 24 "MIXER" 12 medium #A9AEB8 left
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::idle).empty());
}

TEST_CASE("paint: a label that does not fit is truncated, and a short frame hides the row",
          "[unit][presentation]") {
    const auto& p = painter("knob");
    auto text = paintStatic(p, staticInput(56, 74, "A very long label indeed"));
    CHECK(text.find("\"A very \xE2\x80\xA6\"") != std::string::npos);  // 8 glyphs fit in 56 pt
    // a 40 pt frame has no room for body plus label row: no label text, the dial fills the frame
    text = paintStatic(p, staticInput(56, 40, "Cut"));
    CHECK(text.find("text") == std::string::npos);
}

TEST_CASE("paint: keyboard lights sounding keys, shows the octave and its limits",
          "[unit][presentation]") {
    auto s = staticInput(384, 200, "");
    s.lowNote = 60;
    s.highNote = 72;
    auto d = dynamicInput(s, 0, ControlVisualState::idle, "");
    d.notes.set(61);  // C#3 sounding
    const auto text = paintDynamic(painter("keyboard"), d);
    CHECK(text.find("\"C3\" 12 medium") != std::string::npos);          // readout
    CHECK(text.find("\"C4\" 11 medium #4C515D") != std::string::npos);  // octave label on C4
    CHECK(text.find("fill #38C8F0") != std::string::npos);              // the lit key
    CHECK(text.find("#545964") == std::string::npos);                   // both buttons enabled
    d.octave = 4;  // the top: + disabled, readout C7
    d.notes.reset();
    const auto top = paintDynamic(painter("keyboard"), d);
    CHECK(top.find("\"C7\" 12 medium") != std::string::npos);
    CHECK(top.find("\"+\" 15 semibold #545964") != std::string::npos);
    CHECK(top.find("fill #38C8F0") == std::string::npos);
}

TEST_CASE("paint: padGrid names its pads and lights sounding ones", "[unit][presentation]") {
    auto s = staticInput(240, 240, "");
    s.lowNote = 36;
    s.highNote = 51;
    auto d = dynamicInput(s, 0, ControlVisualState::idle, "");
    d.notes.set(36);
    const auto text = paintDynamic(painter("padGrid"), d);
    CHECK(text.find("rect 2 182 56 56 r8 fill #6AD6F4") != std::string::npos);  // C1, lit
    CHECK(text.find("\"C1\"") != std::string::npos);
    CHECK(text.find("\"D#2\"") != std::string::npos);  // 51, top-right
}
