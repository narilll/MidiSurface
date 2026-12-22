// padGrid BEAT REPEAT through the Engine (MIDI_SPEC.md §8.3): the row cells, the grid on the
// internal tempo and on MIDI clock, and the hit rule. ManualClock + RecordingMidiSink.

#include "Rig.h"

#include "ms/controls/NoteGeometry.h"

#include <catch2/catch_test_macros.hpp>

using namespace ms;
using namespace ms::controls::test;
using model::Direction;
using MidiEvent = midi::MidiEvent;

namespace {

const foundation::Size kGrid{272,
                             272};  // row: − 0-44, readout, + 132-176, RPT 176-220, RATE 220-272
constexpr float kRepeatX = 190;
constexpr float kRateX = 240;
constexpr float kPlusX = 150;
constexpr float kRowY = 10;
constexpr float kPad0X = 30;  // pad 0 (note 36) and pad 1 (note 37)
constexpr float kPad1X = 100;
constexpr float kPadY = 240;
constexpr const char* kOff0 = "89 24 40";
constexpr const char* kOn0 = "99 24 7F";
constexpr const char* kOff1 = "89 25 40";
constexpr const char* kOn1 = "99 25 7F";

struct Grid : Rig {
    Grid() {
        add(control("pg", "padGrid"));
        bind("pg", "notes", Direction::inout, TargetKind::noteStream, 10);
        publish();
    }
    void tap(float x) {
        down("pg", x, kRowY, 9, kGrid);
        up("pg", x, kRowY, 9, kGrid);
    }
    void press(float x, control_engine::PointerId p = 1) { down("pg", x, kPadY, p, kGrid); }
    void release(float x, control_engine::PointerId p = 1) { up("pg", x, kPadY, p, kGrid); }
    // Advance, then the display frame; the MIDI the frame sent.
    std::string frame(std::chrono::milliseconds by) {
        clock.advance(by);
        (void)engine.pullFrame();
        return sink.take();
    }
    [[nodiscard]] control_engine::ControlLive live() const {
        return engine.live(model::ControlId{"pg"});
    }
    void clockTicks(int status) { receive(MidiEvent::realtime(status)); }
    // One F8, 20 ms later, one frame (a DAW far slower than the frame rate would not do this).
    std::string f8() {
        clockTicks(0xF8);
        return frame(20ms);
    }
};

std::string pair(const char* off, const char* on) { return std::string{off} + " " + on; }

}  // namespace

TEST_CASE("repeat: the row cells toggle REPEAT and cycle RATE; neither plays a pad",
          "[unit][controls]") {
    Grid r;
    CHECK_FALSE(r.live().repeat);
    CHECK(r.live().rate == control_engine::kDefaultRepeatRate);
    r.tap(kRepeatX);
    CHECK(r.live().repeat);
    r.tap(kRepeatX);
    CHECK_FALSE(r.live().repeat);
    CHECK(std::string{control_engine::kRepeatRates.at(r.live().rate).label} == "1/16");
    const char* expected[] = {"1/16T", "1/32", "1/4", "1/8", "1/8T", "1/16"};
    for (const auto* label : expected) {
        r.tap(kRateX);
        CHECK(std::string{control_engine::kRepeatRates.at(r.live().rate).label} == label);
    }
    CHECK(r.sink.take().empty());
}

TEST_CASE("repeat: the padGrid row has − readout + REPEAT RATE, the readout at least 48 pt wide",
          "[unit][controls]") {
    const auto l = controls::padGridLayout({232, 224});
    CHECK(l.readout.width >= 48.F);
    CHECK(l.octaveUp.right() == l.repeat.x);
    CHECK(l.repeat.right() == l.rate.x);
    CHECK(l.rate.right() == 232.F);
    const auto big = controls::padGridLayout(kGrid);
    CHECK(big.repeat.width == 44.F);
    CHECK(big.rate.width == 52.F);
    CHECK(big.octaveUp.x == 132.F);
}

TEST_CASE("repeat: padGrid default size 272 x 272, minimum 232 x 224", "[unit][controls]") {
    Grid r;
    const auto* type = r.types.find("padGrid");
    REQUIRE(type != nullptr);
    CHECK(type->defaultSize.width == 272);
    CHECK(type->defaultSize.height == 272);
    CHECK(type->minimumSize.width == 232);
    CHECK(type->minimumSize.height == 224);
}

TEST_CASE("repeat: 120 BPM 1/16 gives a hit every 125 ms from the press, legato, none after up",
          "[unit][controls]") {
    Grid r;
    r.tap(kRepeatX);
    (void)r.frame(37ms);  // the press is not on any epoch: the grid aligns to it
    r.press(kPad0X);
    CHECK(r.sink.take() == kOn0);
    CHECK(r.frame(124ms).empty());
    CHECK(r.frame(1ms) == pair(kOff0, kOn0));  // off right before the next on
    CHECK(r.frame(124ms).empty());
    CHECK(r.frame(1ms) == pair(kOff0, kOn0));
    r.release(kPad0X);
    CHECK(r.sink.take() == kOff0);
    CHECK(r.frame(1s).empty());
}

TEST_CASE("repeat: a stall gives one retrigger, never a burst", "[unit][controls]") {
    Grid r;
    r.tap(kRepeatX);
    r.press(kPad0X);
    (void)r.sink.take();
    CHECK(r.frame(1s) == pair(kOff0, kOn0));
    CHECK(r.frame(1ms).empty());
}

TEST_CASE("repeat: a pad pressed 0.9 step after the first skips the next grid tick",
          "[unit][controls]") {
    Grid r;
    r.tap(kRepeatX);
    r.press(kPad0X);
    (void)r.sink.take();
    CHECK(r.frame(112ms).empty());  // 0.9 of a 125 ms step
    r.press(kPad1X, 2);
    CHECK(r.sink.take() == kOn1);
    // The grid tick 13 ms later is within half a step of pad 1's press: only pad 0 repeats.
    CHECK(r.frame(13ms) == pair(kOff0, kOn0));
    CHECK(r.frame(125ms) == pair(kOff0, kOn0) + " " + pair(kOff1, kOn1));
}

TEST_CASE("repeat: two pointers on one pad retrigger once per grid tick", "[unit][controls]") {
    Grid r;
    r.tap(kRepeatX);
    r.press(kPad0X, 1);
    r.press(kPad0X, 2);
    (void)r.sink.take();
    CHECK(r.frame(125ms) == pair(kOff0, kOn0));
    r.release(kPad0X, 1);
    CHECK(r.sink.take().empty());  // the other pointer still holds the note
}

TEST_CASE("repeat: MIDI clock drives the grid; the DAW count, not the app tempo",
          "[unit][controls]") {
    Grid r;
    r.tap(kRepeatX);
    r.clockTicks(0xFA);
    CHECK(r.f8().empty());  // tick 0
    r.press(kPad0X);
    CHECK(r.sink.take() == kOn0);
    CHECK(r.live().synced);
    for (int i = 1; i <= 5; ++i) {
        CHECK(r.f8().empty());  // ticks 1-5
    }
    CHECK(r.f8() == pair(kOff0, kOn0));  // tick 6
    for (int i = 7; i <= 11; ++i) {
        CHECK(r.f8().empty());
    }
    CHECK(r.f8() == pair(kOff0, kOn0));  // tick 12
}

TEST_CASE("repeat: Start re-anchors the grid; a held pad hits on the downbeat, then every 6 ticks",
          "[unit][controls]") {
    Grid r;
    r.tap(kRepeatX);
    r.clockTicks(0xFA);
    (void)r.f8();
    r.press(kPad0X);
    (void)r.sink.take();
    for (int i = 1; i <= 14; ++i) {
        (void)r.f8();  // hits at 6 and 12
    }
    r.clockTicks(0xFA);
    CHECK(r.f8() == pair(kOff0, kOn0));  // tick 0 of the new bar: the downbeat hits
    for (int i = 1; i <= 5; ++i) {
        CHECK(r.f8().empty());
    }
    CHECK(r.f8() == pair(kOff0, kOn0));
}

TEST_CASE("repeat: after the clock stops for 500 ms the internal grid continues, one hit",
          "[unit][controls]") {
    Grid r;
    r.tap(kRepeatX);
    r.clockTicks(0xFA);
    (void)r.f8();
    r.press(kPad0X);
    for (int i = 1; i <= 6; ++i) {
        (void)r.f8();
    }
    (void)r.sink.take();
    CHECK(r.frame(400ms).empty());  // within the timeout: the count stands still
    CHECK(r.live().synced);
    CHECK(r.frame(200ms) == pair(kOff0, kOn0));  // lost: internal tempo from the last count
    CHECK_FALSE(r.live().synced);
    CHECK(r.frame(125ms) == pair(kOff0, kOn0));
}

TEST_CASE("repeat: a rate change mid-hold gives no instant hit and the new spacing",
          "[unit][controls]") {
    Grid r;
    r.tap(kRepeatX);
    r.press(kPad0X);
    (void)r.sink.take();
    CHECK(r.frame(62ms).empty());
    r.tap(kRateX);  // 1/16T: 4 ticks = 83.3 ms
    CHECK(r.sink.take().empty());
    CHECK(r.frame(0ms).empty());
    CHECK(r.frame(21ms).empty());  // 83 ms after the press
    CHECK(r.frame(1ms) == pair(kOff0, kOn0));
    CHECK(r.frame(82ms).empty());
    CHECK(r.frame(1ms) == pair(kOff0, kOn0));
}

TEST_CASE("repeat: REPEAT off mid-hold stops the retriggers; the note ends at up",
          "[unit][controls]") {
    Grid r;
    r.tap(kRepeatX);
    r.press(kPad0X);
    (void)r.sink.take();
    r.tap(kRepeatX);
    CHECK(r.frame(1s).empty());
    r.release(kPad0X);
    CHECK(r.sink.take() == kOff0);
}

TEST_CASE("repeat: REPEAT on mid-hold repeats from the next grid tick, with no instant hit",
          "[unit][controls]") {
    Grid r;
    r.press(kPad0X);
    CHECK(r.sink.take() == kOn0);
    CHECK(r.frame(60ms).empty());
    r.tap(kRepeatX);
    CHECK(r.sink.take().empty());
    CHECK(r.frame(1s) == pair(kOff0, kOn0));
}

TEST_CASE("repeat: setTempo mid-hold rebases with no extra hit", "[unit][controls]") {
    Grid r;
    r.tap(kRepeatX);
    r.press(kPad0X);
    (void)r.sink.take();
    CHECK(r.frame(62ms).empty());
    r.engine.setTempo(60);  // a tick is 41.7 ms; the next 1/16 tick is 4 ticks away
    CHECK(r.frame(0ms).empty());
    CHECK(r.frame(166ms).empty());
    CHECK(r.frame(1ms) == pair(kOff0, kOn0));
    CHECK(r.frame(249ms).empty());
    CHECK(r.frame(1ms) == pair(kOff0, kOn0));  // 250 ms spacing at 60 BPM
}

TEST_CASE("repeat: setTempo clamps to 20-300", "[unit][controls]") {
    Grid r;
    r.engine.setTempo(1000);  // 300 BPM: 1/16 every 50 ms
    r.tap(kRepeatX);
    r.press(kPad0X);
    (void)r.sink.take();
    CHECK(r.frame(49ms).empty());
    CHECK(r.frame(1ms) == pair(kOff0, kOn0));
}

TEST_CASE("repeat: a bank shift while repeating sends the offs and stops the retriggers",
          "[unit][controls]") {
    Grid r;
    r.tap(kRepeatX);
    r.press(kPad0X);
    (void)r.sink.take();
    r.tap(kPlusX);
    CHECK(r.sink.take() == kOff0);
    CHECK(r.frame(1s).empty());
    r.release(kPad0X);
    CHECK(r.sink.take().empty());
}

TEST_CASE("repeat: a pad held since a high count resumes on the new grid after Start",
          "[unit][controls]") {
    Grid r;
    r.tap(kRepeatX);
    r.clockTicks(0xFA);
    (void)r.f8();
    for (int i = 0; i < 200; ++i) {
        (void)r.f8();
    }
    r.press(kPad0X);  // count ~200: repeatFrom is far above the new bar's ticks
    (void)r.sink.take();
    r.clockTicks(0xFA);
    r.clockTicks(0xF8);  // Start and the first F8 drained in one batch, one frame
    (void)r.engine.pullFrame();
    CHECK(r.sink.take() == pair(kOff0, kOn0));  // the downbeat
    for (int i = 1; i <= 5; ++i) {
        CHECK(r.f8().empty());
    }
    CHECK(r.f8() == pair(kOff0, kOn0));  // tick 6
}

TEST_CASE("repeat: a clock appearing after internal running continues the position",
          "[unit][controls]") {
    Grid r;
    r.tap(kRepeatX);
    r.press(kPad0X);  // aligned: the grid starts at 0
    (void)r.sink.take();
    CHECK(r.frame(10s) == pair(kOff0, kOn0));  // tick 480
    CHECK(r.frame(42ms).empty());              // tick 482
    CHECK(r.f8().empty());                     // 483: the clock carries on from the internal count
    CHECK(r.f8().empty());
    CHECK(r.f8().empty());
    CHECK(r.f8() == pair(kOff0, kOn0));  // 486
}

TEST_CASE("repeat: a clock returning after a stop continues the position", "[unit][controls]") {
    Grid r;
    r.tap(kRepeatX);
    r.clockTicks(0xFA);
    (void)r.f8();
    r.press(kPad0X);
    for (int i = 1; i <= 6; ++i) {
        (void)r.f8();
    }
    (void)r.sink.take();
    CHECK(r.frame(520ms) == pair(kOff0, kOn0));  // lost: internal ticks to 31, grid 30
    CHECK(r.f8().empty());                       // 32
    for (int i = 0; i < 3; ++i) {
        CHECK(r.f8().empty());
    }
    CHECK(r.f8() == pair(kOff0, kOn0));  // 36
}

TEST_CASE("repeat: at 1/32 a press just before a grid tick does not flam", "[unit][controls]") {
    Grid r;
    r.tap(kRepeatX);
    r.tap(kRateX);
    r.tap(kRateX);  // 1/32: 3 ticks
    r.clockTicks(0xFA);
    (void)r.f8();  // tick 0
    for (int i = 1; i <= 5; ++i) {
        (void)r.f8();
    }
    r.press(kPad0X);  // tick 5, one tick before the grid tick 6
    (void)r.sink.take();
    CHECK(r.f8().empty());               // 6: too close to the press
    CHECK(r.f8().empty());               // 7
    CHECK(r.f8().empty());               // 8
    CHECK(r.f8() == pair(kOff0, kOn0));  // 9
}

TEST_CASE("repeat: two drum grids share one tick source", "[unit][controls]") {
    Rig r;
    r.add(control("pg", "padGrid"));
    r.add(control("pg2", "padGrid"));
    r.bind("pg", "notes", Direction::inout, TargetKind::noteStream, 10);
    r.bind("pg2", "notes", Direction::inout, TargetKind::noteStream, 11);
    r.publish();
    for (const char* id : {"pg", "pg2"}) {
        r.down(id, kRepeatX, kRowY, 9, kGrid);
        r.up(id, kRepeatX, kRowY, 9, kGrid);
    }
    r.down("pg", kPad0X, kPadY, 1, kGrid);
    (void)r.sink.take();
    r.clock.advance(112ms);
    (void)r.engine.pullFrame();
    r.down("pg2", kPad0X, kPadY, 1, kGrid);  // 0.9 step later; no second alignment
    CHECK(r.sink.take() == "9A 24 7F");
    r.clock.advance(13ms);
    (void)r.engine.pullFrame();
    CHECK(r.sink.take() == pair(kOff0, kOn0));  // only the first grid
    r.clock.advance(125ms);
    (void)r.engine.pullFrame();
    CHECK(r.sink.take() == pair(kOff0, kOn0) + " 8A 24 40 9A 24 7F");
}

TEST_CASE("repeat: a page switch (cancel) while repeating sends the note off and stops the hits",
          "[unit][controls]") {
    Grid r;
    r.tap(kRepeatX);
    r.press(kPad0X);
    (void)r.sink.take();
    r.engine.cancelAllPointers();
    CHECK(r.sink.take() == kOff0);
    CHECK(r.frame(1s).empty());
}

TEST_CASE(
    "repeat: REPEAT and RATE survive a republish of the project, a project switch resets them",
    "[unit][controls]") {
    Grid r;
    r.tap(kRepeatX);
    r.tap(kRateX);
    r.publish();
    CHECK(r.live().repeat);
    CHECK(r.live().rate == 4);
    r.project.id = model::ProjectId{"p2"};
    r.publish();
    CHECK_FALSE(r.live().repeat);
    CHECK(r.live().rate == control_engine::kDefaultRepeatRate);
}
