// keyboard and padGrid through the Engine (MIDI_SPEC.md §8.3, UI_UX_SPEC.md §7.8, owner's octave
// shift and 4 × 4 drum grid).

#include "Rig.h"

#include "ms/controls/NoteGeometry.h"

#include <catch2/catch_test_macros.hpp>

using namespace ms;
using namespace ms::controls::test;
using model::Direction;
using MidiEvent = midi::MidiEvent;

namespace {

// keyboard 384 × 200: octave row 32 pt, eight white keys 48 pt wide below it.
const foundation::Size kKeys{384, 200};
const foundation::Size kGrid{240, 272};  // bank row 32 pt, then 60 pt cells
const midi::Channel ch1{1};

float whiteX(int index) { return (static_cast<float>(index) * 48) + 10; }
constexpr float kWhiteY = 180;  // below the black keys
constexpr float kRowY = 10;     // octave row

Rig& withKeyboard(Rig& r, Direction direction = Direction::inout) {
    r.add(control("kb", "keyboard"));
    r.bind("kb", "notes", direction, TargetKind::noteStream, 1);
    r.publish();
    return r;
}

Rig& withGrid(Rig& r) {
    r.add(control("pg", "padGrid"));
    r.bind("pg", "notes", Direction::inout, TargetKind::noteStream, 10);
    r.publish();
    return r;
}

std::bitset<128> notesOf(Rig& r, const char* id) {
    return r.engine.live(model::ControlId{id}).notes;
}

}  // namespace

TEST_CASE("keyboard: CTL-07 key 60 down, slide to 62, up", "[unit][controls]") {
    Rig r;
    withKeyboard(r);
    r.down("kb", whiteX(0), kWhiteY, 1, kKeys);
    CHECK(r.sink.take() == "90 3C 7F");
    r.move("kb", whiteX(1), kWhiteY, 1, kKeys);
    CHECK(r.sink.take() == "80 3C 40 90 3E 7F");
    r.up("kb", whiteX(1), kWhiteY, 1, kKeys);
    CHECK(r.sink.take() == "80 3E 40");
}

TEST_CASE("keyboard: velocity is range.max; black keys are hit before white keys",
          "[unit][controls]") {
    Rig r;
    r.add(control("kb", "keyboard"));
    r.bind("kb", "notes", Direction::out, TargetKind::noteStream, 2, 0, {0, 100});
    r.publish();
    r.down("kb", 48, 60, 1, kKeys);  // the C#3 key over the C/D boundary
    CHECK(r.sink.take() == "91 3D 64");
    r.down("kb", 48, kWhiteY, 2, kKeys);  // below the black key: D3 (boundary belongs to D)
    CHECK(r.sink.take() == "91 3E 64");
}

TEST_CASE("keyboard: two touches on one key sound once; off when the last lifts",
          "[unit][controls]") {
    Rig r;
    withKeyboard(r);
    r.down("kb", whiteX(2), kWhiteY, 1, kKeys);
    r.down("kb", whiteX(2) + 5, kWhiteY, 2, kKeys);
    CHECK(r.sink.take() == "90 40 7F");
    r.up("kb", whiteX(2), kWhiteY, 1, kKeys);
    CHECK(r.sink.take().empty());
    r.up("kb", whiteX(2), kWhiteY, 2, kKeys);
    CHECK(r.sink.take() == "80 40 40");
}

TEST_CASE("keyboard: outside the keys a slide keeps its key", "[unit][controls]") {
    Rig r;
    withKeyboard(r);
    r.down("kb", whiteX(0), kWhiteY, 1, kKeys);
    r.move("kb", whiteX(3), 400, 1, kKeys);    // below the frame
    r.move("kb", whiteX(3), kRowY, 1, kKeys);  // in the octave row
    CHECK(r.sink.take() == "90 3C 7F");
    CHECK(notesOf(r, "kb").test(60));
}

TEST_CASE("keyboard: octave buttons shift by 12, note off first, clamped to 0-127",
          "[unit][controls]") {
    Rig r;
    withKeyboard(r);
    r.down("kb", whiteX(0), kWhiteY, 1, kKeys);  // C3 held
    CHECK(r.sink.take() == "90 3C 7F");
    r.down("kb", 300, kRowY, 2, kKeys);  // +
    CHECK(r.sink.take() == "80 3C 40");
    CHECK(r.engine.live(model::ControlId{"kb"}).octave == 1);
    CHECK(notesOf(r, "kb").none());
    r.up("kb", 300, kRowY, 2, kKeys);
    r.up("kb", whiteX(0), kWhiteY, 1, kKeys);  // its note already ended
    CHECK(r.sink.take().empty());
    r.down("kb", whiteX(0), kWhiteY, 1, kKeys);
    CHECK(r.sink.take() == "90 48 7F");  // C4
    r.up("kb", whiteX(0), kWhiteY, 1, kKeys);
    (void)r.sink.take();

    for (int i = 0; i < 10; ++i) {
        r.down("kb", 300, kRowY, 3, kKeys);
        r.up("kb", 300, kRowY, 3, kKeys);
    }
    CHECK(r.engine.live(model::ControlId{"kb"}).octave == 4);  // 72 + 48 = 120 <= 127
    for (int i = 0; i < 20; ++i) {
        r.down("kb", 20, kRowY, 3, kKeys);
        r.up("kb", 20, kRowY, 3, kKeys);
    }
    CHECK(r.engine.live(model::ControlId{"kb"}).octave == -5);  // 60 - 60 = 0
    r.down("kb", whiteX(0), kWhiteY, 1, kKeys);
    CHECK(r.sink.take() == "90 00 7F");
    r.engine.setOctave(model::ControlId{"kb"}, 9);  // restored state is clamped too
    CHECK(r.sink.take() == "80 00 40");
    CHECK(r.engine.live(model::ControlId{"kb"}).octave == 4);
}

TEST_CASE("keyboard: incoming notes light keys; a held key ignores an incoming off",
          "[unit][controls]") {
    Rig r;
    withKeyboard(r);
    r.receive(MidiEvent::noteOn(ch1, 64, 100));
    CHECK(notesOf(r, "kb").test(64));
    CHECK(r.engine.pullFrame().changed.size() == 1);
    auto zero = MidiEvent::noteOn(ch1, 64, 1).value();
    zero.value = 0;  // running-status note off as decoded
    r.engine.applyIncoming({zero, kMain});
    CHECK_FALSE(notesOf(r, "kb").test(64));
    r.down("kb", whiteX(0), kWhiteY, 1, kKeys);  // touched: notes are still displayed
    r.receive(MidiEvent::noteOn(ch1, 67, 90));
    CHECK(notesOf(r, "kb").test(67));
    r.receive(MidiEvent::noteOff(ch1, 60, 0));
    CHECK(notesOf(r, "kb").test(60));
    r.receive(MidiEvent::noteOn(midi::Channel{2}, 65, 90));  // other channel
    CHECK_FALSE(notesOf(r, "kb").test(65));
    CHECK(r.sink.take() == "90 3C 7F");  // nothing sent back
}

TEST_CASE("keyboard: cancel sends note off for every held key", "[unit][controls]") {
    Rig r;
    withKeyboard(r);
    r.down("kb", whiteX(0), kWhiteY, 1, kKeys);
    r.down("kb", whiteX(4), kWhiteY, 2, kKeys);
    CHECK(r.sink.take() == "90 3C 7F 90 43 7F");
    r.engine.cancelAllPointers();
    CHECK(r.sink.take() == "80 43 40 80 3C 40");
    CHECK(notesOf(r, "kb").none());
    CHECK_FALSE(r.engine.live(model::ControlId{"kb"}).touched);
}

TEST_CASE("padGrid: 36 bottom-left, 51 top-right, left to right then upward", "[unit][controls]") {
    CHECK(controls::padAt(kGrid, {30, 240}) == 0);
    CHECK(controls::padAt(kGrid, {90, 240}) == 1);
    CHECK(controls::padAt(kGrid, {30, 180}) == 4);
    CHECK(controls::padAt(kGrid, {210, 60}) == 15);
    CHECK(controls::padRect(kGrid, 0) == foundation::Rect{0, 212, 60, 60});
    CHECK(controls::noteName(36) == "C1");
    CHECK(controls::noteName(60) == "C3");
    CHECK(controls::noteName(61) == "C#3");

    Rig r;
    withGrid(r);
    r.down("pg", 30, 240, 1, kGrid);
    r.up("pg", 30, 240, 1, kGrid);
    CHECK(r.sink.take() == "99 24 7F 89 24 40");
    r.down("pg", 210, 60, 1, kGrid);
    r.up("pg", 210, 60, 1, kGrid);
    CHECK(r.sink.take() == "99 33 7F 89 33 40");
}

TEST_CASE("padGrid: two pads held at once; a touch stays on its pad", "[unit][controls]") {
    Rig r;
    withGrid(r);
    r.down("pg", 30, 240, 1, kGrid);
    r.down("pg", 90, 240, 2, kGrid);
    CHECK(r.sink.take() == "99 24 7F 99 25 7F");
    r.move("pg", 210, 60, 1, kGrid);  // no glissando
    CHECK(r.sink.take().empty());
    CHECK(notesOf(r, "pg").count() == 2);
    r.up("pg", 210, 60, 1, kGrid);
    CHECK(r.sink.take() == "89 24 40");
    r.up("pg", 90, 240, 2, kGrid);
    CHECK(r.sink.take() == "89 25 40");
}

TEST_CASE("padGrid: baseNote moves the grid; incoming notes light pads", "[unit][controls]") {
    Rig r;
    r.add(control("pg", "padGrid", {{"baseNote", std::int64_t{48}}}));
    r.bind("pg", "notes", Direction::inout, TargetKind::noteStream, 10);
    r.publish();
    r.down("pg", 30, 240, 1, kGrid);
    CHECK(r.sink.take() == "99 30 7F");
    r.receive(MidiEvent::noteOn(midi::Channel{10}, 50, 64));
    CHECK(notesOf(r, "pg").test(50));
    CHECK(notesOf(r, "pg").test(48));
}

TEST_CASE("keyboard: lowNote and highNote must be white keys, high above low", "[unit][controls]") {
    registry::ControlTypeRegistry types;
    control_engine::BehaviorRegistry behaviors;
    controls::registerBuiltinControls(types, behaviors);
    const auto issues = [&](model::Control c) {
        model::Project p;
        p.pages.resize(1);
        p.pages[0].controls.push_back(std::move(c));
        std::vector<std::string> out;
        for (const auto& i : registry::validate(p, types)) {
            out.push_back(i.code + " " + i.path);
        }
        return out;
    };
    CHECK(issues(control("kb", "keyboard")).empty());
    CHECK(issues(control("kb", "keyboard", {{"lowNote", std::int64_t{61}}})) ==
          std::vector<std::string>{"E_PROP_CONSTRAINT /pages/0/controls/0/props/lowNote"});
    CHECK(issues(control("kb", "keyboard",
                         {{"lowNote", std::int64_t{72}}, {"highNote", std::int64_t{60}}})) ==
          std::vector<std::string>{"E_PROP_CONSTRAINT /pages/0/controls/0/props/highNote"});
    CHECK(issues(control("pg", "padGrid", {{"baseNote", std::int64_t{113}}})) ==
          std::vector<std::string>{"E_RANGE /pages/0/controls/0/props/baseNote"});

    // The keyboard form exactly on noteEvents sources (DATA_MODEL.md §5.3).
    auto kb = control("kb", "keyboard");
    kb.bindings.push_back({model::BindingId{"b1"}, "notes", Direction::out,
                           model::NoteSpec{std::nullopt, std::uint8_t{60}}, std::nullopt});
    CHECK(issues(kb) == std::vector<std::string>{
                            "E_MESSAGE_INCOMPATIBLE /pages/0/controls/0/bindings/0/message"});
    auto pad = control("dp", "drumPad");
    pad.bindings.push_back({model::BindingId{"b1"}, "value", Direction::out,
                            model::NoteSpec{std::nullopt, std::nullopt}, std::nullopt});
    CHECK(issues(pad) == std::vector<std::string>{
                             "E_MESSAGE_INCOMPATIBLE /pages/0/controls/0/bindings/0/message"});
}

TEST_CASE("padGrid: bank buttons shift the notes by 16, note off first, clamped to 0-127",
          "[unit][controls]") {
    Rig r;
    withGrid(r);
    const auto bank = [&](float x) {
        r.down("pg", x, kRowY, 9, kGrid);
        r.up("pg", x, kRowY, 9, kGrid);
    };
    r.down("pg", 30, 240, 1, kGrid);
    CHECK(r.sink.take() == "99 24 7F");
    bank(200);  // + while pad 0 is held
    CHECK(r.sink.take() == "89 24 40");
    CHECK(r.engine.live(model::ControlId{"pg"}).octave == 1);
    r.up("pg", 30, 240, 1, kGrid);
    CHECK(r.sink.take().empty());
    r.down("pg", 30, 240, 2, kGrid);
    CHECK(r.sink.take() == "99 34 7F");  // 36 + 16
    r.up("pg", 30, 240, 2, kGrid);
    r.sink.take();
    bank(20);
    bank(20);
    bank(20);
    CHECK(r.engine.live(model::ControlId{"pg"}).octave == -2);  // 36 - 32 = 4
    bank(20);
    CHECK(r.engine.live(model::ControlId{"pg"}).octave == -2);
    for (int i = 0; i < 8; ++i) {
        bank(200);
    }
    CHECK(r.engine.live(model::ControlId{"pg"}).octave == 4);  // 36 + 64 = 100 .. 115
    r.down("pg", 210, 60, 3, kGrid);                           // top-right pad: 51 + 64
    CHECK(r.sink.take() == "99 73 7F");
}

// ---- keyboard HOLD (MIDI_SPEC.md §8.3): the latch

namespace {
constexpr float kHoldX = 350;  // HOLD cell: 328..384 of the 384 pt keyboard

void toggleHold(Rig& r) {
    r.down("kb", kHoldX, kRowY, 9, kKeys);
    r.up("kb", kHoldX, kRowY, 9, kKeys);
}
}  // namespace

TEST_CASE("keyboard HOLD: a released key keeps sounding and stays lit", "[unit][controls]") {
    Rig r;
    withKeyboard(r);
    toggleHold(r);
    CHECK(r.engine.live(model::ControlId{"kb"}).hold);
    CHECK(r.sink.take().empty());  // the HOLD cell plays no key
    r.down("kb", whiteX(0), kWhiteY, 1, kKeys);
    r.up("kb", whiteX(0), kWhiteY, 1, kKeys);
    CHECK(r.sink.take() == "90 3C 7F");
    CHECK(notesOf(r, "kb").test(60));
}

TEST_CASE("keyboard HOLD: tapping a latched key sends one note off and the touch is silent",
          "[unit][controls]") {
    Rig r;
    withKeyboard(r);
    toggleHold(r);
    r.down("kb", whiteX(0), kWhiteY, 1, kKeys);
    r.up("kb", whiteX(0), kWhiteY, 1, kKeys);
    (void)r.sink.take();
    r.down("kb", whiteX(0), kWhiteY, 1, kKeys);
    CHECK(r.sink.take() == "80 3C 40");
    r.move("kb", whiteX(1), kWhiteY, 1, kKeys);
    r.up("kb", whiteX(1), kWhiteY, 1, kKeys);
    CHECK(r.sink.take().empty());
    CHECK(notesOf(r, "kb").none());
}

TEST_CASE("keyboard HOLD off releases latched notes; a held key goes off at its up",
          "[unit][controls]") {
    Rig r;
    withKeyboard(r);
    toggleHold(r);
    r.down("kb", whiteX(0), kWhiteY, 1, kKeys);
    r.up("kb", whiteX(0), kWhiteY, 1, kKeys);
    r.down("kb", whiteX(1), kWhiteY, 1, kKeys);
    r.up("kb", whiteX(1), kWhiteY, 1, kKeys);
    r.down("kb", whiteX(2), kWhiteY, 1, kKeys);  // still held when HOLD goes off
    (void)r.sink.take();
    toggleHold(r);
    CHECK_FALSE(r.engine.live(model::ControlId{"kb"}).hold);
    CHECK(r.sink.take() == "80 3C 40 80 3E 40");
    CHECK(notesOf(r, "kb").test(64));
    r.up("kb", whiteX(2), kWhiteY, 1, kKeys);
    CHECK(r.sink.take() == "80 40 40");
}

TEST_CASE(
    "keyboard HOLD: a glissando latches the keys it passed; moving onto a latched key is silent",
    "[unit][controls]") {
    Rig r;
    withKeyboard(r);
    toggleHold(r);
    r.down("kb", whiteX(0), kWhiteY, 1, kKeys);
    r.move("kb", whiteX(1), kWhiteY, 1, kKeys);
    r.up("kb", whiteX(1), kWhiteY, 1, kKeys);
    CHECK(r.sink.take() == "90 3C 7F 90 3E 7F");
    CHECK(notesOf(r, "kb").test(60));
    CHECK(notesOf(r, "kb").test(62));
    r.down("kb", whiteX(2), kWhiteY, 1, kKeys);
    (void)r.sink.take();
    r.move("kb", whiteX(1), kWhiteY, 1, kKeys);  // onto latched D3: no retrigger, no off
    CHECK(r.sink.take().empty());
    r.up("kb", whiteX(1), kWhiteY, 1, kKeys);
    CHECK(notesOf(r, "kb").test(62));
}

TEST_CASE("keyboard HOLD: + keeps latched and held notes sounding; off silences them",
          "[unit][controls]") {
    Rig r;
    withKeyboard(r);
    r.down("kb", whiteX(0), kWhiteY, 1, kKeys);  // HOLD off: shift silences as before
    r.down("kb", 300, kRowY, 2, kKeys);
    CHECK(r.sink.take() == "90 3C 7F 80 3C 40");
    r.up("kb", 300, kRowY, 2, kKeys);
    r.up("kb", whiteX(0), kWhiteY, 1, kKeys);
    toggleHold(r);
    r.down("kb", whiteX(0), kWhiteY, 1, kKeys);  // C4 (shifted), held
    CHECK(r.sink.take() == "90 48 7F");
    r.down("kb", 300, kRowY, 2, kKeys);  // + with a key held
    CHECK(r.sink.take().empty());
    CHECK(r.engine.live(model::ControlId{"kb"}).octave == 2);
    CHECK(notesOf(r, "kb").test(72));  // latched, absolute note
    r.up("kb", 300, kRowY, 2, kKeys);
    r.up("kb", whiteX(0), kWhiteY, 1, kKeys);
    CHECK(r.sink.take().empty());
    r.down("kb", whiteX(0), kWhiteY, 1, kKeys);  // C5 sounds above the drone
    CHECK(r.sink.take() == "90 54 7F");
    toggleHold(r);
    CHECK(r.sink.take() == "80 48 40");  // C5 is still under the finger
    r.up("kb", whiteX(0), kWhiteY, 1, kKeys);
    CHECK(r.sink.take() == "80 54 40");
}

TEST_CASE("keyboard HOLD: cancelAllPointers latches instead of sending note off",
          "[unit][controls]") {
    Rig r;
    withKeyboard(r);
    toggleHold(r);
    r.down("kb", whiteX(0), kWhiteY, 1, kKeys);
    (void)r.sink.take();
    r.engine.cancelAllPointers();
    CHECK(r.sink.take().empty());
    CHECK(notesOf(r, "kb").test(60));
}

TEST_CASE("keyboard HOLD: publish keeps hold and latched in one project, ends them otherwise",
          "[unit][controls]") {
    Rig r;
    withKeyboard(r);
    toggleHold(r);
    r.down("kb", whiteX(0), kWhiteY, 1, kKeys);
    r.up("kb", whiteX(0), kWhiteY, 1, kKeys);
    (void)r.sink.take();
    r.publish();  // same project
    CHECK(r.sink.take().empty());
    CHECK(r.engine.live(model::ControlId{"kb"}).hold);
    CHECK(notesOf(r, "kb").test(60));
    r.project.id = model::ProjectId{"other"};
    r.publish();
    CHECK(r.sink.take() == "80 3C 40");
    CHECK_FALSE(r.engine.live(model::ControlId{"kb"}).hold);
    CHECK(notesOf(r, "kb").none());
}

TEST_CASE("keyboard HOLD: a deleted keyboard sends note off for its latched notes",
          "[unit][controls]") {
    Rig r;
    withKeyboard(r);
    toggleHold(r);
    r.down("kb", whiteX(0), kWhiteY, 1, kKeys);
    r.up("kb", whiteX(0), kWhiteY, 1, kKeys);
    (void)r.sink.take();
    r.project.pages[0].controls.clear();
    r.pending.clear();
    r.publish();
    CHECK(r.sink.take() == "80 3C 40");
}

TEST_CASE("keyboard HOLD: resetSentState forgets latched notes without sending",
          "[unit][controls]") {
    Rig r;
    withKeyboard(r);
    toggleHold(r);
    r.down("kb", whiteX(0), kWhiteY, 1, kKeys);
    r.up("kb", whiteX(0), kWhiteY, 1, kKeys);
    (void)r.sink.take();
    r.engine.resetSentState();
    CHECK(r.sink.take().empty());
    CHECK(notesOf(r, "kb").none());
}

TEST_CASE("keyboard HOLD: the cell sits at the right end and padGrid has none",
          "[unit][controls]") {
    const auto l = controls::keyboardLayout({240, 120});
    CHECK(l.hold.x == 184.F);
    CHECK(l.hold.width == 56.F);
    CHECK(l.octaveUp.right() == l.hold.x);
    CHECK(l.readout.width == 96.F);  // the 240 pt minimum
    CHECK(controls::padGridLayout({240, 272}).hold.width == 0.F);
    CHECK(controls::padGridLayout({240, 272}).readout.width == 152.F);
}
