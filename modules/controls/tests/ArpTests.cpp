// Keyboard arpeggiator through the Engine (MIDI_SPEC.md §8.3): ARP cell, patterns, grid timing on
// the internal tempo and on MIDI clock, gate. ManualClock + RecordingMidiSink.

#include "Rig.h"

#include "ms/controls/NoteGeometry.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <map>
#include <set>
#include <sstream>
#include <utility>

using namespace ms;
using namespace ms::controls::test;
using model::Direction;
using MidiEvent = midi::MidiEvent;

namespace {

const foundation::Size kKeys{384, 200};
constexpr float kArpX = 250;   // ARP cell: 228..284 (⋯ 284..328)
constexpr float kHoldX = 350;  // HOLD cell: 328..384
constexpr float kRowY = 10;
constexpr float kWhiteY = 180;
float whiteX(int index) { return (static_cast<float>(index) * 48) + 10; }

using Props = std::vector<std::pair<std::string, model::PropertyValue>>;

struct Arp : Rig {
    explicit Arp(Props props = {}) {
        add(control("kb", "keyboard", std::move(props)));
        bind("kb", "notes", Direction::inout, TargetKind::noteStream, 1);
        publish();
    }
    void tap(float x, control_engine::PointerId p = 9) {
        down("kb", x, kRowY, p, kKeys);
        up("kb", x, kRowY, p, kKeys);
    }
    void toggleArp() { tap(kArpX); }
    void toggleHold() { tap(kHoldX); }
    void key(int white, control_engine::PointerId p) {
        down("kb", whiteX(white), kWhiteY, p, kKeys);
    }
    void release(int white, control_engine::PointerId p) {
        up("kb", whiteX(white), kWhiteY, p, kKeys);
    }
    // Hold C, E, G (60, 64, 67) in the order of `whites` and switch the arp on; clears the sink.
    void chord(std::vector<int> whites = {0, 2, 4}) {
        control_engine::PointerId p = 1;
        for (const auto w : whites) {
            key(w, p++);
        }
        toggleArp();
        (void)sink.take();
    }
    std::string frame(std::chrono::milliseconds by) {
        clock.advance(by);
        (void)engine.pullFrame();
        return sink.take();
    }
    [[nodiscard]] control_engine::ControlLive live() const {
        return engine.live(model::ControlId{"kb"});
    }
    void clockTicks(int status) { receive(MidiEvent::realtime(status)); }
    std::string f8() {
        clockTicks(0xF8);
        return frame(20ms);
    }
};

// The note ons of a recorded string ("90 3C 7F 80 3C 40 ...").
std::vector<int> ons(const std::string& s) {
    std::istringstream in{s};
    std::vector<int> out;
    std::string a;
    std::string b;
    std::string c;
    while (in >> a >> b >> c) {
        if (a[0] == '9') {
            out.push_back(std::stoi(b, nullptr, 16));
        }
    }
    return out;
}

// The first `count` arp notes of a chord (gate 100: one off + one on per 125 ms step), starting
// with the immediate first note, which the caller took from `first`.
std::vector<int> pattern(const Props& props, std::vector<int> whites, int count) {
    Arp r{props};
    control_engine::PointerId p = 1;
    for (const auto w : whites) {
        r.key(w, p++);
    }
    (void)r.sink.take();
    r.toggleArp();
    auto seq = ons(r.sink.take());  // offs, then the first note at once
    while (std::cmp_less(seq.size(), count)) {
        const auto step = ons(r.frame(125ms));
        seq.insert(seq.end(), step.begin(), step.end());
    }
    return seq;
}

Props props(const char* mode, int octaves = 1, int gate = 100, const char* rate = "1/16") {
    return {{"arpMode", std::string{mode}},
            {"arpOctaves", std::int64_t{octaves}},
            {"arpGate", std::int64_t{gate}},
            {"arpRate", std::string{rate}}};
}

using V = std::vector<int>;

}  // namespace

TEST_CASE("arp: props have their defaults and the ARP cell sits left of HOLD", "[unit][controls]") {
    Arp r;
    const auto* type = r.types.find("keyboard");
    REQUIRE(type != nullptr);
    CHECK(registry::effectiveString(*type, r.project.pages[0].controls[0].props, "arpMode") ==
          "up");
    CHECK(registry::effectiveString(*type, r.project.pages[0].controls[0].props, "arpRate") ==
          "1/16");
    CHECK(registry::effectiveNumber(*type, r.project.pages[0].controls[0].props, "arpOctaves") ==
          1);
    CHECK(registry::effectiveNumber(*type, r.project.pages[0].controls[0].props, "arpGate") == 50);
    const auto l = controls::keyboardLayout({332, 120});
    CHECK(l.arp.width == 56.F);
    CHECK(l.arp.right() == l.more.x);
    CHECK(l.octaveUp.right() == l.arp.x);
    CHECK(l.readout.width == 88.F);  // the 332 pt minimum
    CHECK(controls::padGridLayout({240, 272}).arp.width == 0.F);
}

TEST_CASE("arp: the cell toggles live.arp and plays no key; session state like HOLD",
          "[unit][controls]") {
    Arp r;
    CHECK_FALSE(r.live().arp);
    r.toggleArp();
    CHECK(r.live().arp);
    CHECK_FALSE(r.live().hold);
    CHECK(r.sink.take().empty());
    r.toggleArp();
    CHECK_FALSE(r.live().arp);
    // same project republish keeps it
    r.toggleArp();
    r.publish();
    CHECK(r.live().arp);
}

TEST_CASE("arp: pattern orders of a 3-note chord", "[unit][controls]") {
    // C3 E3 G3 = 60 64 67 = 3C 40 43 hex; pressed G, C, E for as-played
    CHECK(pattern(props("up"), {0, 2, 4}, 7) == V{0x3C, 0x40, 0x43, 0x3C, 0x40, 0x43, 0x3C});
    CHECK(pattern(props("down"), {0, 2, 4}, 7) == V{0x43, 0x40, 0x3C, 0x43, 0x40, 0x3C, 0x43});
    CHECK(pattern(props("upDown"), {0, 2, 4}, 8) ==
          V{0x3C, 0x40, 0x43, 0x40, 0x3C, 0x40, 0x43, 0x40});
    CHECK(pattern(props("asPlayed"), {4, 0, 2}, 6) == V{0x43, 0x3C, 0x40, 0x43, 0x3C, 0x40});
    CHECK(pattern(props("up", 2), {0, 2, 4}, 7) == V{0x3C, 0x40, 0x43, 0x48, 0x4C, 0x4F, 0x3C});
    CHECK(pattern(props("down", 2), {0, 2, 4}, 6) == V{0x4F, 0x4C, 0x48, 0x43, 0x40, 0x3C});
    CHECK(pattern(props("upDown", 2), {0, 2, 4}, 10) ==
          V{0x3C, 0x40, 0x43, 0x48, 0x4C, 0x4F, 0x4C, 0x48, 0x43, 0x40});
    CHECK(pattern(props("asPlayed", 2), {4, 0, 2}, 7) ==
          V{0x43, 0x3C, 0x40, 0x4F, 0x48, 0x4C, 0x43});
}

TEST_CASE("arp: random is uniform over the expanded list and seeded", "[unit][controls]") {
    const auto run = [](std::uint32_t seed) {
        Arp r{props("random", 2)};
        r.engine.seedArp(seed);
        r.key(0, 1);
        r.key(2, 2);
        r.toggleArp();
        auto seq = ons(r.sink.take());
        for (int i = 0; i < 40; ++i) {
            const auto step = ons(r.frame(125ms));
            seq.insert(seq.end(), step.begin(), step.end());
        }
        return seq;
    };
    const auto a = run(7);
    CHECK(a == run(7));
    for (const auto n : a) {
        CHECK((n == 0x3C || n == 0x40 || n == 0x48 || n == 0x4C));
    }
    CHECK(std::set<int>(a.begin(), a.end()).size() == 4);
}

TEST_CASE("arp: first note at once, then the grid at 1/16 and 1/8T", "[unit][controls]") {
    Arp r{props("up", 1, 100)};
    r.key(0, 1);
    r.toggleArp();
    (void)r.sink.take();
    r.key(2, 2);
    CHECK(r.sink.take().empty());  // a second key does not play at once while the arp runs
    CHECK(r.frame(124ms).empty());
    CHECK(r.frame(1ms) == "80 3C 40 90 40 7F");  // 125 ms = 6 ticks

    Arp s{props("up", 1, 100, "1/8T")};
    s.key(0, 1);
    s.key(2, 2);
    s.toggleArp();
    (void)s.sink.take();
    CHECK(s.frame(166ms).empty());
    CHECK(s.frame(1ms) == "80 3C 40 90 40 7F");  // 8 ticks
}

TEST_CASE("arp: the first note of an empty set plays at once and the grid starts there",
          "[unit][controls]") {
    Arp r{props("up", 1, 100)};
    r.toggleArp();
    CHECK(r.sink.take().empty());
    r.key(0, 1);
    CHECK(r.sink.take() == "90 3C 7F");
    CHECK(r.frame(125ms) == "80 3C 40 90 3C 7F");
}

TEST_CASE("arp: gate 50 % ends the note at half a step, 100 % at the next step",
          "[unit][controls]") {
    Arp r{props("up", 1, 50)};
    r.key(0, 1);
    r.toggleArp();
    (void)r.sink.take();
    CHECK(r.frame(62ms).empty());
    CHECK(r.frame(1ms) == "80 3C 40");
    CHECK(r.frame(62ms) == "90 3C 7F");  // 125 ms: next step, nothing to turn off
    CHECK(r.frame(63ms) == "80 3C 40");  // the grid note: half a step after 125 ms

    Arp l{props("up", 1, 100)};
    l.key(0, 1);
    l.toggleArp();
    (void)l.sink.take();
    CHECK(l.frame(100ms).empty());
    CHECK(l.frame(25ms) == "80 3C 40 90 3C 7F");
}

TEST_CASE("arp: ARP on turns the sounding notes off, then arps; off sounds the set",
          "[unit][controls]") {
    Arp r{props("up", 1, 100)};
    r.key(0, 1);
    r.key(2, 2);
    r.key(4, 3);
    CHECK(r.sink.take() == "90 3C 7F 90 40 7F 90 43 7F");
    r.toggleArp();
    CHECK(r.sink.take() == "80 3C 40 80 40 40 80 43 40 90 3C 7F");
    CHECK(r.frame(125ms) == "80 3C 40 90 40 7F");
    r.toggleArp();
    CHECK(r.sink.take() == "80 40 40 90 3C 7F 90 40 7F 90 43 7F");
    CHECK(r.frame(500ms).empty());
    r.release(0, 1);
    CHECK(r.sink.take() == "80 3C 40");  // sounds as without the arp
}

TEST_CASE("arp: releasing every key ends the arp and resets the pattern", "[unit][controls]") {
    Arp r{props("up", 1, 100)};
    r.chord();
    CHECK(r.frame(125ms) == "80 3C 40 90 40 7F");
    r.release(0, 1);
    r.release(2, 2);
    CHECK(r.sink.take().empty());
    r.release(4, 3);
    CHECK(r.sink.take() == "80 40 40");  // the arp note
    CHECK(r.frame(500ms).empty());
    r.key(4, 1);  // restarts from the first step
    CHECK(r.sink.take() == "90 43 7F");
    CHECK(r.frame(125ms) == "80 43 40 90 43 7F");
}

TEST_CASE("arp: HOLD + ARP keeps arping after release; HOLD off with nothing held stops it",
          "[unit][controls]") {
    Arp r{props("up", 1, 100)};
    r.toggleHold();
    r.toggleArp();
    r.key(0, 1);
    r.release(0, 1);
    CHECK(r.sink.take() == "90 3C 7F");
    CHECK(r.frame(125ms) == "80 3C 40 90 3C 7F");
    r.toggleHold();
    CHECK(r.sink.take() == "80 3C 40");
    CHECK(r.frame(500ms).empty());
}

TEST_CASE("arp: a set change keeps the step index modulo the new length", "[unit][controls]") {
    Arp r{props("up", 1, 100)};
    r.chord();
    CHECK(r.frame(125ms) == "80 3C 40 90 40 7F");  // E, step 2 of 3 next
    r.release(4, 3);                               // C E left: index 2 % 2 = 0 -> C
    CHECK(r.sink.take().empty());
    CHECK(r.frame(125ms) == "80 40 40 90 3C 7F");
}

TEST_CASE("arp: notes above 127 are skipped", "[unit][controls]") {
    Props p = props("up", 2, 100);
    p.emplace_back("lowNote", std::int64_t{120});
    p.emplace_back("highNote", std::int64_t{127});
    Arp r{p};
    const auto layout = controls::keyboardLayout(kKeys);
    for (const auto& k : controls::keyboardKeys(layout.keys, 120, 127)) {
        if (k.note == 124 && !k.black) {
            r.down("kb", k.rect.x + 2, kWhiteY, 1, kKeys);
        }
    }
    r.toggleArp();
    (void)r.sink.take();
    CHECK(r.frame(125ms) == "80 7C 40 90 7C 7F");  // 124 + 12 = 136 is skipped: 124 again
}

TEST_CASE("arp: follows MIDI clock; Start restarts the grid", "[unit][controls]") {
    Arp r{props("up", 1, 100)};
    r.key(0, 1);
    r.key(2, 2);
    r.clockTicks(0xFA);
    (void)r.f8();  // tick 0
    r.toggleArp();
    (void)r.sink.take();
    CHECK(r.live().arp);
    for (int i = 1; i <= 5; ++i) {
        CHECK(r.f8().empty());
    }
    CHECK(r.f8() == "80 3C 40 90 40 7F");  // tick 6
    for (int i = 7; i <= 11; ++i) {
        CHECK(r.f8().empty());
    }
    CHECK(r.f8() == "80 40 40 90 3C 7F");  // tick 12
    r.clockTicks(0xFA);
    CHECK(r.f8() == "80 3C 40 90 40 7F");  // tick 0 of the new bar
    for (int i = 1; i <= 5; ++i) {
        CHECK(r.f8().empty());
    }
    CHECK(r.f8() == "80 40 40 90 3C 7F");
}

TEST_CASE("arp: a rate change applies from the next step", "[unit][controls]") {
    Arp r{props("up", 1, 100)};
    r.key(0, 1);
    r.toggleArp();
    (void)r.sink.take();
    auto p = props("up", 1, 100, "1/8");
    r.project.pages[0].controls[0].props.entries = p;
    r.publish();
    CHECK(r.frame(124ms).empty());
    CHECK(r.frame(1ms) == "80 3C 40 90 3C 7F");  // the step already scheduled, at 6 ticks
    CHECK(r.frame(124ms).empty());               // then 1/8 = 12 ticks (the grid at 12)
    CHECK(r.frame(126ms) == "80 3C 40 90 3C 7F");
}

// ---- review round 1

namespace {

// Keyboard and padGrid side by side (the Live Set Play page), no MIDI clock.
struct Both : Arp {
    explicit Both(Props p) : Arp(std::move(p)) {
        add(control("pg", "padGrid"));
        bind("pg", "notes", Direction::inout, TargetKind::noteStream, 10);
        publish();
    }
    void padTap(float x, float y) {
        down("pg", x, y, 8, kGrid);
        up("pg", x, y, 8, kGrid);
    }
    // REPEAT on, rate 1/4 (24 ticks = 500 ms)
    void repeatQuarter() {
        padTap(244, 48);
        const auto r = controls::rateRect(kGrid, 0);
        padTap(244, r.y + (r.height / 2));
    }
    // Advances in 20 ms frames to `to` ms after `from`; the times (ms from `from`) whose output has
    // `needle`.
    std::vector<int> times(int from, int to, const std::string& needle) {
        std::vector<int> out;
        for (int t = from + 20; t <= to; t += 20) {
            if (frame(20ms).find(needle) != std::string::npos) {
                out.push_back(t);
            }
        }
        return out;
    }
    static inline const foundation::Size kGrid{272, 272};
};

}  // namespace

TEST_CASE("arp: starting the arp does not move a running pad repeat", "[unit][controls]") {
    Both r{props("up", 1, 100, "1/4")};
    r.repeatQuarter();
    r.down("pg", 30, 240, 1, Both::kGrid);  // pad 0 (note 36), hits every 500 ms
    (void)r.sink.take();
    CHECK(r.times(0, 600, "89 24 40") == std::vector<int>{500});
    r.toggleArp();
    r.key(0, 1);  // the arp starts at 600 ms
    CHECK(r.sink.take() == "90 3C 7F");
    CHECK(r.times(600, 1100, "89 24 40") == std::vector<int>{1000});  // not 620
}

TEST_CASE("arp: a pad press does not move a running arp", "[unit][controls]") {
    Both r{props("up", 1, 100, "1/4")};
    r.repeatQuarter();
    r.toggleArp();
    r.key(0, 1);
    (void)r.sink.take();
    CHECK(r.times(0, 300, "90 3C 7F").empty());
    r.down("pg", 30, 240, 1, Both::kGrid);  // a pad press at 300 ms
    (void)r.sink.take();
    CHECK(r.times(300, 1000, "90 3C 7F") == std::vector<int>{500, 1000});  // not 320
}

TEST_CASE("arp: Start gives the downbeat step even when the last step was tick 0",
          "[unit][controls]") {
    Arp r{props("up", 1, 100)};
    r.key(0, 1);
    r.key(2, 2);
    r.clockTicks(0xFA);
    (void)r.f8();  // tick 0
    r.toggleArp();
    CHECK(r.sink.take() == "80 3C 40 80 40 40 90 3C 7F");  // the arp starts on tick 0
    for (int i = 1; i <= 3; ++i) {
        CHECK(r.f8().empty());
    }
    r.clockTicks(0xFA);
    CHECK(r.f8() == "80 3C 40 90 40 7F");  // tick 0 of the new bar
    for (int i = 1; i <= 5; ++i) {
        CHECK(r.f8().empty());
    }
    CHECK(r.f8() == "80 40 40 90 3C 7F");  // tick 6
}

TEST_CASE("arp: the first step after the first note is more than half a step later",
          "[unit][controls]") {
    Arp r{props("up", 1, 100)};
    r.clockTicks(0xFA);
    for (int t = 0; t <= 4; ++t) {
        (void)r.f8();
    }
    r.toggleArp();
    r.key(0, 1);
    r.key(2, 2);
    CHECK(r.sink.take() == "90 3C 7F");  // at tick 4
    for (int t = 5; t <= 11; ++t) {
        CHECK(r.f8().empty());  // tick 6 is only 2 ticks later: skipped
    }
    CHECK(r.f8() == "80 3C 40 90 40 7F");  // tick 12
}

TEST_CASE("arp: publish ends the arp note: project close, keyboard deleted, binding retargeted",
          "[unit][controls]") {
    const auto arping = [](Arp& r) {
        r.toggleHold();
        r.toggleArp();
        r.key(0, 1);
        r.release(0, 1);
        CHECK(r.sink.take() == "90 3C 7F");
    };
    {
        Arp r{props("up", 1, 100)};
        arping(r);
        r.engine.publish({});
        CHECK(r.sink.take() == "80 3C 40");
    }
    {
        Arp r{props("up", 1, 100)};
        arping(r);
        r.project.pages[0].controls.clear();
        r.pending.clear();
        r.publish();
        CHECK(r.sink.take() == "80 3C 40");
    }
    {
        Arp r{props("up", 1, 100)};
        arping(r);
        r.pending[0].midiChannel = 2;
        r.publish();
        CHECK(r.sink.take() == "80 3C 40");  // on the old binding
    }
}

TEST_CASE("arp: octave + stops the arp without HOLD and keeps it with HOLD", "[unit][controls]") {
    constexpr float kPlusX = 200;
    Arp r{props("up", 1, 100)};
    r.toggleArp();
    r.key(0, 1);
    CHECK(r.sink.take() == "90 3C 7F");
    r.tap(kPlusX);
    CHECK(r.sink.take() == "80 3C 40");
    CHECK(r.frame(500ms).empty());

    Arp h{props("up", 1, 100)};
    h.toggleHold();
    h.toggleArp();
    h.key(0, 1);
    h.release(0, 1);
    (void)h.sink.take();
    h.tap(kPlusX);
    CHECK(h.sink.take().empty());
    CHECK(h.frame(125ms) == "80 3C 40 90 3C 7F");  // the latched C keeps arping
}

TEST_CASE("arp: inbound notes never feed the arp", "[unit][controls]") {
    Arp r{props("up", 1, 50)};
    r.toggleArp();
    r.receive(MidiEvent::noteOn(midi::Channel{1}, 62, 100));
    CHECK(r.sink.take().empty());
    CHECK(r.frame(500ms).empty());
}

TEST_CASE("arp: cancelAllPointers ends the arp note; a new project starts with ARP off",
          "[unit][controls]") {
    Arp r{props("up", 1, 100)};
    r.toggleArp();
    r.key(0, 1);
    (void)r.sink.take();
    r.engine.cancelAllPointers();
    CHECK(r.sink.take() == "80 3C 40");
    CHECK(r.frame(500ms).empty());
    CHECK(r.live().arp);
    r.project.id = model::ProjectId{"p2"};
    r.publish();
    CHECK_FALSE(r.live().arp);
}

// Octaves shrink while the arp is in a high octave: every note on is balanced by an off.
TEST_CASE("arp: octaves 4 -> 1 mid pattern leaves no stuck notes", "[unit][controls]") {
    const auto sounding = [](const std::string& s) {
        std::istringstream in{s};
        std::map<int, int> m;
        std::string a;
        std::string b;
        std::string c;
        while (in >> a >> b >> c) {
            m[std::stoi(b, nullptr, 16)] += a[0] == '9' ? 1 : a[0] == '8' ? -1 : 0;
        }
        return std::count_if(m.begin(), m.end(), [](const auto& kv) { return kv.second != 0; });
    };
    for (const int gate : {50, 100}) {
        Arp r{props("up", 4, gate)};
        std::string all;
        r.key(0, 1);
        r.key(2, 2);
        r.key(4, 3);
        all += " " + r.sink.take();
        r.toggleArp();
        all += " " + r.sink.take();
        for (int i = 0; i < 9; ++i) {
            all += " " + r.frame(125ms);  // into octave 3
        }
        r.project.pages[0].controls[0].props.entries = props("up", 1, gate);
        r.publish();
        all += " " + r.sink.take();
        for (int i = 0; i < 5; ++i) {
            all += " " + r.frame(125ms);
        }
        r.release(0, 1);
        r.release(2, 2);
        r.release(4, 3);
        all += " " + r.sink.take();
        all += " " + r.frame(125ms);
        INFO(all);
        CHECK(sounding(all) == 0);
    }
}
