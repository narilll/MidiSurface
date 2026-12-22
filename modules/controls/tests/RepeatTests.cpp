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

TEST_CASE("repeat: Start re-anchors the grid without a hit; the next hit is tick 6 of the new bar",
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
    CHECK(r.f8().empty());  // tick 0 of the new bar: below lastGrid, reset, no hit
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
