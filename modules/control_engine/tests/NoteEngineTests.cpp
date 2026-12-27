// Engine note, octave, HOLD, arpeggiator and beat-repeat paths through the public interface, with a
// scripted behaviour (the real keyboard and padGrid are tested in `controls`; this module's gate
// counts only its own tests). The engine recognises the keyboard arpeggiator by the type id
// "keyboard"; any noteEvents type repeats.
#include "ManualClock.h"
#include "RecordingMidiSink.h"

#include "ms/control_engine/Engine.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace ms;
using namespace ms::control_engine;
using namespace std::chrono_literals;
using mapping::TargetKind;

namespace {

// Answers every pointer event with `next`; `strip` marks the pointer as resting on the rate strip.
struct NoteScript {
    BehaviorOutput next;
    bool strip = false;
    int clampTo = 2;
};

class NoteBehavior final : public ControlBehavior {
public:
    explicit NoteBehavior(NoteScript& s) : s_(s) {}
    [[nodiscard]] bool multiTouch() const override { return true; }
    [[nodiscard]] BehaviorOutput onPointer(const PointerEvent& /*unused*/,
                                           const BehaviorContext& /*unused*/,
                                           PointerState& state) const override {
        state.strip = s_.strip;
        return s_.next;
    }
    [[nodiscard]] BehaviorOutput onCancel(const BehaviorContext& /*unused*/,
                                          PointerState& /*unused*/) const override {
        BehaviorOutput out;
        out.noteRelease = true;
        return out;
    }
    [[nodiscard]] int clampOctave(const BehaviorContext& /*unused*/, int shift) const override {
        return std::clamp(shift, -s_.clampTo, s_.clampTo);
    }
    [[nodiscard]] BehaviorOutput onWheel(const WheelEvent& /*unused*/,
                                         const BehaviorContext& /*unused*/) const override {
        return s_.next;
    }

private:
    NoteScript& s_;
};

using Props = std::vector<std::pair<std::string, model::PropertyValue>>;

registry::PropertyDescriptor prop(const char* key, model::PropertyValue def) {
    registry::PropertyDescriptor d;
    d.key = key;
    d.defaultValue = std::move(def);
    return d;
}

// 125 ms is one 1/16 step at the internal 120 bpm (6 ticks of 20.83 ms).
constexpr auto kStep = 125ms;

struct NoteFix {
    foundation::ManualClock clock{foundation::TimePoint{1'000'000'000}};
    RecordingMidiSink sink;
    registry::ControlTypeRegistry types;
    BehaviorRegistry behaviors;
    NoteScript script;
    std::unique_ptr<Engine> engine;
    model::Project project;
    mapping::CompiledSurface surface;
    std::uint32_t generation = 0;

    explicit NoteFix(const std::vector<std::pair<std::string, Props>>& controls = {{"kb", {}}}) {
        for (const auto* id : {"keyboard", "pads"}) {
            registry::ControlTypeDefinition d;
            d.id = id;
            d.touch = true;
            d.channels = {{"notes", registry::ChannelKind::noteEvents}};
            d.properties = {prop("arpMode", std::string{"up"}),
                            prop("arpRate", std::string{"1/16"}),
                            prop("arpOctaves", std::int64_t{1}), prop("arpGate", std::int64_t{50})};
            REQUIRE(types.add(std::move(d)).ok());
            behaviors.add(id, std::make_unique<NoteBehavior>(script));
        }
        engine = std::make_unique<Engine>(sink, behaviors, types, clock);
        engine->seedArp(1);
        project.id = model::ProjectId{"p"};
        project.pages.resize(1);
        project.pages[0].controls.reserve(controls.size());
        for (const auto& [id, props] : controls) {
            addControl(id, id.starts_with("pad") ? "pads" : "keyboard", props);
        }
        publish();
    }

    void addControl(const std::string& id, const char* type, Props props) {
        model::Control c;
        c.id = model::ControlId{id};
        c.type = type;
        c.props.entries = std::move(props);
        project.pages[0].controls.push_back(std::move(c));
        mapping::ChannelInfo info;
        info.control = model::ControlId{id};
        info.channel = "notes";
        info.kind = registry::ChannelKind::noteEvents;
        surface.channels.push_back(info);
        const auto channel = static_cast<mapping::ChannelIndex>(surface.channels.size() - 1);
        const auto index = static_cast<mapping::BindingIndex>(surface.bindings.size());
        surface.bindings.push_back({model::ControlId{id}, model::BindingId{"b" + id}});
        const mapping::OutgoingBinding out{
            index, channel, model::LogicalPortId{"main"}, TargetKind::noteStream, 1, 0, {}};
        surface.outgoing.push_back(out);
        surface.incoming.push_back(
            {index, channel, model::LogicalPortId{"main"}, TargetKind::noteStream, 1, 0, {}});
    }

    void publish() {
        surface.generation = ++generation;
        engine->publish({std::make_shared<const model::Project>(project),
                         std::make_shared<const mapping::CompiledSurface>(surface)});
    }

    void ptr(const std::string& id, PointerPhase phase, PointerId pointer = 1) {
        PointerEvent ev;
        ev.pointerId = pointer;
        ev.phase = phase;
        ev.timestamp = clock.now();
        engine->pointer(model::ControlId{id}, ev);
    }
    // A pointer down that plays `key`, and its lift.
    void press(int key, PointerId p = 1, const std::string& id = "kb") {
        script.next = {};
        script.next.note = static_cast<std::uint8_t>(key);
        ptr(id, PointerPhase::down, p);
    }
    void lift(PointerId p = 1, const std::string& id = "kb") {
        script.next = {};
        script.next.noteRelease = true;
        ptr(id, PointerPhase::up, p);
    }
    // A press that does something other than play a key; `set` fills the output.
    template <class F>
    void cell(F set, const std::string& id = "kb", PointerId p = 9) {
        script.next = {};
        set(script.next);
        ptr(id, PointerPhase::down, p);
        script.next = {};
        ptr(id, PointerPhase::up, p);
    }
    void toggleArp(const std::string& id = "kb") {
        cell([](BehaviorOutput& o) { o.toggleArp = true; }, id);
    }
    void toggleHold(const std::string& id = "kb") {
        cell([](BehaviorOutput& o) { o.toggleHold = true; }, id);
    }
    // Holds the keys with pointers 1.. in order, arms the arp, clears the sink.
    void chord(std::vector<int> keys = {60, 64, 67}) {
        PointerId p = 1;
        for (const auto k : keys) {
            press(k, p++);
        }
        toggleArp();
        (void)sink.take();
    }
    std::string frame(std::chrono::milliseconds by) {
        clock.advance(by);
        (void)engine->pullFrame();
        return sink.take();
    }
    void realtime(int status) {
        engine->applyIncoming(
            {midi::MidiEvent::realtime(status).value(), model::LogicalPortId{"main"}});
    }
    // One MIDI clock tick, then a frame.
    std::string f8() {
        realtime(0xF8);
        return frame(5ms);
    }
    // `n` clock ticks with a frame each; everything sent meanwhile.
    std::string clocks(int n) {
        std::string all;
        for (int i = 0; i < n; ++i) {
            all += f8() + " ";
        }
        return all;
    }
    [[nodiscard]] ControlLive live(const std::string& id = "kb") const {
        return engine->live(model::ControlId{id});
    }
};

// The note numbers of the note ons in a recorded string ("90 3C 7F 80 3C 40 ...").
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

using V = std::vector<int>;

// The first `count` arp notes of `keys` held in that order.
V arpNotes(const Props& props, std::vector<int> keys, std::size_t count) {
    NoteFix f{{{"kb", props}}};
    PointerId p = 1;
    for (const auto k : keys) {
        f.press(k, p++);
    }
    (void)f.sink.take();
    f.toggleArp();
    auto seq = ons(f.sink.take());
    while (seq.size() < count) {
        const auto step = ons(f.frame(kStep));
        seq.insert(seq.end(), step.begin(), step.end());
    }
    return seq;
}

Props arpProps(const char* mode, int octaves = 1, int gate = 100, const char* rate = "1/16") {
    return {{"arpMode", std::string{mode}},
            {"arpOctaves", std::int64_t{octaves}},
            {"arpGate", std::int64_t{gate}},
            {"arpRate", std::string{rate}}};
}

}  // namespace

// ---- notes, octave, HOLD

TEST_CASE("Engine notes: a key sounds once for two pointers and stops with the last",
          "[unit][control_engine]") {
    NoteFix f;
    f.press(60, 1);
    CHECK(f.sink.take() == "90 3C 7F");
    f.press(60, 2);
    CHECK(f.sink.take().empty());
    CHECK(f.live().notes.test(60));
    f.lift(1);
    CHECK(f.sink.take().empty());
    f.lift(2);
    CHECK(f.sink.take() == "80 3C 40");
    CHECK_FALSE(f.live().notes.test(60));
}

TEST_CASE("Engine notes: a pointer moving to another key releases the first",
          "[unit][control_engine]") {
    NoteFix f;
    f.press(60);
    f.script.next = {};
    f.script.next.note = std::uint8_t{62};
    f.ptr("kb", PointerPhase::move);
    CHECK(f.sink.take() == "90 3C 7F 80 3C 40 90 3E 7F");
    f.ptr("kb", PointerPhase::cancel);
    CHECK(f.sink.take() == "80 3E 40");
}

TEST_CASE("Engine notes: cancelAllPointers releases every held key", "[unit][control_engine]") {
    NoteFix f;
    f.press(60, 1);
    f.press(64, 2);
    (void)f.sink.take();
    f.engine->cancelAllPointers();
    CHECK(f.sink.take() == "80 40 40 80 3C 40");  // last pointer first
}

TEST_CASE("Engine notes: octave shifts the keys, clamps and stops the held ones",
          "[unit][control_engine]") {
    NoteFix f;
    f.press(60);
    (void)f.sink.take();
    f.engine->setOctave(model::ControlId{"kb"}, 1);  // no HOLD: the held key goes off
    CHECK(f.sink.take() == "80 3C 40");
    CHECK(f.live().octave == 1);
    f.lift();
    f.press(60, 2);
    CHECK(f.sink.take() == "90 48 7F");  // 60 + 12
    f.lift(2);
    (void)f.sink.take();
    f.engine->setOctave(model::ControlId{"kb"}, 9);  // clamped to 2
    CHECK(f.live().octave == 2);
    // an unchanged octave and an unknown control send nothing; the sink checked below is empty
    f.engine->setOctave(model::ControlId{"kb"}, 9);
    f.engine->setOctave(model::ControlId{"nope"}, 1);
    f.press(110, 3);  // 110 + 24 is above 127: silent
    CHECK(f.sink.take().empty());
    f.script.next = {};
    f.script.next.octave = -2;  // by a behaviour output
    f.ptr("kb", PointerPhase::move, 3);
    CHECK(f.live().octave == -2);
}

TEST_CASE("Engine notes: a key below the range is silent", "[unit][control_engine]") {
    NoteFix f;
    f.engine->setOctave(model::ControlId{"kb"}, -2);
    f.press(10);  // 10 - 24 < 0
    CHECK(f.sink.take().empty());
}

TEST_CASE("Engine HOLD: released keys stay on until HOLD goes off", "[unit][control_engine]") {
    NoteFix f;
    f.press(60, 1);
    f.press(64, 2);
    (void)f.sink.take();
    f.toggleHold();
    CHECK(f.live().hold);
    f.lift(1);  // latched: no note off
    CHECK(f.sink.take().empty());
    CHECK(f.live().notes.test(60));
    f.toggleHold();  // off: 60 (latched, not held) goes off; 64 is still held
    CHECK(f.sink.take() == "80 3C 40");
    CHECK_FALSE(f.live().hold);
    f.lift(2);
    CHECK(f.sink.take() == "80 40 40");
}

TEST_CASE("Engine HOLD: a touch on a latched key unlatches it and stays silent",
          "[unit][control_engine]") {
    NoteFix f;
    f.toggleHold();
    f.press(60, 1);
    f.lift(1);
    (void)f.sink.take();
    f.press(60, 2);  // down on the latched key
    CHECK(f.sink.take() == "80 3C 40");
    CHECK_FALSE(f.live().notes.test(60));
    f.lift(2);
    CHECK(f.sink.take().empty());
}

TEST_CASE("Engine HOLD: an unlatching touch on a key another pointer holds sends no note off",
          "[unit][control_engine]") {
    NoteFix f;
    f.toggleHold();
    f.press(60, 1);
    f.press(60, 2);  // two pointers, latched on release
    f.lift(1);
    f.lift(2);
    f.press(60, 3);  // unlatches
    (void)f.sink.take();
    f.press(60, 4);
    CHECK(f.sink.take() == "90 3C 7F");
}

TEST_CASE("Engine HOLD: an octave change latches the held keys instead of stopping them",
          "[unit][control_engine]") {
    NoteFix f;
    f.toggleHold();
    f.press(60);
    (void)f.sink.take();
    f.engine->setOctave(model::ControlId{"kb"}, 1);
    CHECK(f.sink.take().empty());
    CHECK(f.live().notes.test(60));
    f.lift();  // the pointer no longer sounds anything
    CHECK(f.sink.take().empty());
    f.toggleHold();
    CHECK(f.sink.take() == "80 3C 40");
}

TEST_CASE("Engine notes: the wheel is applied and a missing control ignored",
          "[unit][control_engine]") {
    NoteFix f;
    f.script.next = {};
    f.script.next.toggleHold = true;
    f.engine->wheel(model::ControlId{"kb"}, {});
    CHECK(f.live().hold);
    (void)f.sink.take();
    f.engine->wheel(model::ControlId{"nope"}, {});  // no such control: nothing happens
    CHECK(f.sink.take().empty());
}

TEST_CASE("Engine notes: inbound notes light the keys, the channel position sends nothing",
          "[unit][control_engine]") {
    NoteFix f;
    f.engine->applyIncoming(
        {midi::MidiEvent::noteOn(midi::Channel{1}, 61, 100).value(), model::LogicalPortId{"main"}});
    CHECK(f.live().notes.test(61));
    CHECK(f.live().lastInbound.has_value());
    f.engine->applyIncoming(
        {midi::MidiEvent::noteOff(midi::Channel{1}, 61, 0).value(), model::LogicalPortId{"main"}});
    CHECK_FALSE(f.live().notes.test(61));
    f.script.next = {};
    f.script.next.positions[0] = 0.5;  // a noteEvents channel value drives no binding
    f.ptr("kb", PointerPhase::down);
    CHECK(f.sink.take().empty());
}

TEST_CASE("Engine notes: a new project ends held, latched and arp notes",
          "[unit][control_engine]") {
    NoteFix f;
    f.toggleHold();
    f.press(60, 1);
    f.lift(1);
    f.press(64, 2);
    (void)f.sink.take();
    f.project.id = model::ProjectId{"other"};
    f.publish();
    CHECK(f.sink.take() == "80 3C 40 80 40 40");

    NoteFix g;
    g.chord();
    g.project.id = model::ProjectId{"other"};
    g.publish();  // the arp note goes off, the set (silent under the arp) does not
    CHECK(g.sink.take() == "80 3C 40");
}

TEST_CASE("Engine notes: the same project keeps HOLD, the arp and the octave",
          "[unit][control_engine]") {
    NoteFix f;
    f.toggleHold();
    f.engine->setOctave(model::ControlId{"kb"}, 1);
    f.press(60, 1);
    f.lift(1);
    f.toggleArp();
    f.publish();
    const auto live = f.live();
    CHECK(live.hold);
    CHECK(live.arp);
    CHECK(live.octave == 1);
    CHECK(live.notes.test(72));
}

TEST_CASE("Engine notes: resetSentState forgets the sounding notes without a note off",
          "[unit][control_engine]") {
    NoteFix f;
    f.chord();
    f.engine->resetSentState();
    CHECK(f.sink.take().empty());
    CHECK_FALSE(f.live().notes.test(60));
    CHECK(f.frame(kStep).empty());  // the arp stopped with it
}

// ---- arpeggiator

TEST_CASE("Engine arp: the ARP cell takes the set over from the keys", "[unit][control_engine]") {
    NoteFix f;
    f.press(60, 1);
    f.press(64, 2);
    (void)f.sink.take();
    f.toggleArp();
    CHECK(f.live().arp);
    CHECK(f.sink.take() == "80 3C 40 80 40 40 90 3C 7F");  // the keys off, the first arp note on
    f.press(67, 3);  // a new key under the arp does not sound by itself
    CHECK(f.sink.take().empty());
    f.toggleArp();  // off: the arp note off, the set sounds as without the arp
    CHECK_FALSE(f.live().arp);
    CHECK(f.sink.take() == "80 3C 40 90 3C 7F 90 40 7F 90 43 7F");
}

TEST_CASE("Engine arp: modes", "[unit][control_engine]") {
    CHECK(arpNotes(arpProps("up"), {67, 60, 64}, 6) == V{60, 64, 67, 60, 64, 67});
    CHECK(arpNotes(arpProps("down"), {67, 60, 64}, 4) == V{67, 64, 60, 67});
    CHECK(arpNotes(arpProps("upDown"), {60, 64, 67}, 6) == V{60, 64, 67, 64, 60, 64});
    CHECK(arpNotes(arpProps("asPlayed"), {67, 60, 64}, 4) == V{67, 60, 64, 67});
}

TEST_CASE("Engine arp: random mode picks from the set and is seeded", "[unit][control_engine]") {
    const auto a = arpNotes(arpProps("random"), {60, 64, 67}, 8);
    CHECK(a == arpNotes(arpProps("random"), {60, 64, 67}, 8));
    for (const auto n : a) {
        CHECK((n == 60 || n == 64 || n == 67));
    }
}

TEST_CASE("Engine arp: octaves extend the pattern and stop at 127", "[unit][control_engine]") {
    CHECK(arpNotes(arpProps("up", 2), {60, 64}, 5) == V{60, 64, 72, 76, 60});
    CHECK(arpNotes(arpProps("up", 4), {120}, 2) == V{120, 120});  // 132 and up are dropped
}

TEST_CASE("Engine arp: the gate ends a note inside the step, 100 % does not",
          "[unit][control_engine]") {
    NoteFix f{{{"kb", arpProps("up", 1, 50)}}};
    f.chord({60});
    CHECK(f.frame(63ms) == "80 3C 40");  // 3 ticks of the 6
    CHECK(f.frame(62ms) == "90 3C 7F");  // the next step
    NoteFix g{{{"kb", arpProps("up", 1, 100)}}};
    g.chord({60});
    CHECK(g.frame(63ms).empty());  // legato: the off comes with the next step
    CHECK(g.frame(62ms) == "80 3C 40 90 3C 7F");
}

TEST_CASE("Engine arp: rates, an unknown rate falls back to 1/16", "[unit][control_engine]") {
    NoteFix f{{{"kb", arpProps("up", 1, 100, "1/8")}}};
    f.chord({60});
    CHECK(ons(f.frame(125ms)).empty());
    CHECK(ons(f.frame(125ms)) == V{60});
    NoteFix g{{{"kb", arpProps("up", 1, 100, "nonsense")}}};
    g.chord({60});
    CHECK(ons(g.frame(125ms)) == V{60});
}

TEST_CASE("Engine arp: releasing the last key ends it, HOLD keeps it going",
          "[unit][control_engine]") {
    NoteFix f;
    f.chord({60});
    f.lift(1);
    CHECK(f.sink.take() == "80 3C 40");
    CHECK(f.frame(kStep).empty());

    NoteFix g;
    g.toggleHold();
    g.chord({60});
    g.lift(1);
    CHECK(ons(g.frame(kStep)) == V{60});  // the latched key goes on
}

TEST_CASE("Engine arp: a stalled frame gives one step, not a burst", "[unit][control_engine]") {
    NoteFix f;
    f.chord({60});
    CHECK(ons(f.frame(1s)).size() == 1);
}

TEST_CASE("Engine arp: a new key joins the pattern in press order", "[unit][control_engine]") {
    NoteFix f{{{"kb", arpProps("asPlayed", 1, 100)}}};
    f.chord({60, 64});
    f.press(55, 3);
    CHECK(ons(f.frame(kStep)) == V{64});
    CHECK(ons(f.frame(kStep)) == V{55});
}

TEST_CASE("Engine arp: MIDI clock drives the steps, Start restarts the bar",
          "[unit][control_engine]") {
    NoteFix f{{{"kb", arpProps("up", 1, 100)}}};
    f.chord({60, 64});
    // five ticks: nothing, the sixth makes the next step
    CHECK(ons(f.clocks(5)).empty());
    CHECK(ons(f.f8()) == V{64});
    f.realtime(0xFA);  // Start: tick 0 of the new bar is the next step
    CHECK(f.live().arp);
    CHECK(ons(f.f8()) == V{60});
    CHECK(ons(f.clocks(5)).empty());
}

TEST_CASE("Engine arp: two arps share one grid, the second does not realign it",
          "[unit][control_engine]") {
    NoteFix f{{{"kb", {}}, {"kb2", {}}}};
    f.chord({60});
    f.clock.advance(40ms);
    f.press(62, 7, "kb2");
    (void)f.sink.take();
    f.toggleArp("kb2");
    CHECK(ons(f.sink.take()) == V{62});  // plays at once
    // not realigned to 40 ms: both arps step together on the first arp's grid (125 ms)
    CHECK(ons(f.frame(85ms)) == V{60, 62});
}

TEST_CASE("Engine arp: a key held on a repeating pad also keeps the arp from realigning",
          "[unit][control_engine]") {
    NoteFix f{{{"kb", {}}, {"pad", {}}}};
    f.cell([](BehaviorOutput& o) { o.toggleRepeat = true; }, "pad");
    f.press(36, 1, "pad");
    f.clock.advance(40ms);
    f.press(60, 2, "kb");
    f.toggleArp();
    (void)f.sink.take();
    // the arp joined the running grid: its step and the pad's hit fall on the 125 ms tick
    CHECK(ons(f.frame(85ms)) == V{60, 36});
}

// ---- beat repeat

TEST_CASE("Engine repeat: latched repeat retriggers a held pad on the grid",
          "[unit][control_engine]") {
    NoteFix f{{{"pad", {}}}};
    f.cell([](BehaviorOutput& o) { o.toggleRepeat = true; }, "pad");
    CHECK(f.live("pad").repeat);
    CHECK(f.live("pad").repeating);
    f.press(36, 1, "pad");
    CHECK(f.sink.take() == "90 24 7F");
    CHECK(f.frame(kStep) == "80 24 40 90 24 7F");
    CHECK(f.frame(kStep) == "80 24 40 90 24 7F");
    f.lift(1, "pad");
    CHECK(f.sink.take() == "80 24 40");
    CHECK(f.frame(kStep).empty());
}

TEST_CASE("Engine repeat: a stalled frame gives one hit and two pads on one note hit once",
          "[unit][control_engine]") {
    NoteFix f{{{"pad", {}}}};
    f.cell([](BehaviorOutput& o) { o.toggleRepeat = true; }, "pad");
    f.press(36, 1, "pad");
    f.press(36, 2, "pad");
    f.press(38, 3, "pad");
    (void)f.sink.take();
    CHECK(f.frame(1s) == "80 24 40 90 24 7F 80 26 40 90 26 7F");
}

TEST_CASE("Engine repeat: the rate strip repeats while a finger rests on it",
          "[unit][control_engine]") {
    NoteFix f{{{"pad", {}}}};
    f.press(36, 1, "pad");
    (void)f.sink.take();
    CHECK_FALSE(f.live("pad").repeating);
    f.script.strip = true;
    f.script.next = {};
    f.script.next.stripDown = true;
    f.ptr("pad", PointerPhase::down, 5);
    f.ptr("pad", PointerPhase::down, 6);  // a second finger on the strip: no new arming
    CHECK(f.live("pad").repeating);
    CHECK(f.frame(kStep) == "80 24 40 90 24 7F");
    f.script.strip = false;
    f.script.next = {};
    f.ptr("pad", PointerPhase::up, 5);
    f.ptr("pad", PointerPhase::up, 6);
    CHECK_FALSE(f.live("pad").repeating);
}

TEST_CASE("Engine repeat: a latched repeat is not re-armed by the strip",
          "[unit][control_engine]") {
    NoteFix f{{{"pad", {}}}};
    f.cell([](BehaviorOutput& o) { o.toggleRepeat = true; }, "pad");
    f.script.strip = true;
    f.script.next = {};
    f.script.next.stripDown = true;
    f.ptr("pad", PointerPhase::down, 5);
    CHECK(f.live("pad").repeating);
    f.cell([](BehaviorOutput& o) { o.toggleRepeat = true; }, "pad");  // off: the strip still holds
    CHECK(f.live("pad").repeating);
    CHECK_FALSE(f.live("pad").repeat);
}

TEST_CASE("Engine repeat: a rate change keeps the grid, an invalid or same one is ignored",
          "[unit][control_engine]") {
    NoteFix f{{{"pad", {}}}};
    f.cell([](BehaviorOutput& o) { o.toggleRepeat = true; }, "pad");
    f.press(36, 1, "pad");
    (void)f.sink.take();
    f.cell([](BehaviorOutput& o) { o.rate = std::uint8_t{0}; }, "pad");  // 1/4: 500 ms
    CHECK(f.live("pad").rate == 0);
    f.cell([](BehaviorOutput& o) { o.rate = std::uint8_t{0}; }, "pad");
    f.cell([](BehaviorOutput& o) { o.rate = std::uint8_t{99}; }, "pad");
    CHECK(f.live("pad").rate == 0);
    CHECK(ons(f.frame(500ms)) == V{36});
}

TEST_CASE("Engine repeat: a second repeating pointer joins without realigning the grid",
          "[unit][control_engine]") {
    NoteFix f{{{"pad", {}}}};
    f.cell([](BehaviorOutput& o) { o.toggleRepeat = true; }, "pad");
    f.press(36, 1, "pad");
    f.clock.advance(70ms);
    f.press(38, 2, "pad");
    (void)f.sink.take();
    CHECK(ons(f.frame(kStep)) == V{36});  // 38 joins after a half step
    CHECK(ons(f.frame(kStep)) == V{36, 38});
}

TEST_CASE("Engine repeat: a pad pressed while an arp runs does not realign the grid",
          "[unit][control_engine]") {
    NoteFix f{{{"kb", {}}, {"pad", {}}}};
    f.cell([](BehaviorOutput& o) { o.toggleRepeat = true; }, "pad");
    f.chord({60});
    f.clock.advance(40ms);
    f.press(36, 1, "pad");
    CHECK(f.sink.take() == "90 24 7F");
}

TEST_CASE("Engine repeat: MIDI clock steps the grid, Start re-arms held pads, sync shows",
          "[unit][control_engine]") {
    NoteFix f{{{"pad", {}}}};
    f.cell([](BehaviorOutput& o) { o.toggleRepeat = true; }, "pad");
    f.press(36, 1, "pad");
    (void)f.sink.take();
    CHECK_FALSE(f.live("pad").synced);
    (void)f.clocks(5);
    CHECK(f.live("pad").synced);
    CHECK_FALSE(ons(f.clocks(6)).empty());
    f.realtime(0xFA);  // Start: grid tick 0 is above the last one
    (void)f.engine->pullFrame();
    CHECK(ons(f.f8()) == V{36});  // the downbeat hit
    f.realtime(0xFB);             // Continue changes nothing
    // the clock goes away: the internal tempo carries on from the count
    (void)f.frame(600ms);
    CHECK_FALSE(f.live("pad").synced);
}

TEST_CASE("Engine repeat: a position that went back resets the grid", "[unit][control_engine]") {
    NoteFix f{{{"pad", {}}}};
    f.cell([](BehaviorOutput& o) { o.toggleRepeat = true; }, "pad");
    f.press(36, 1, "pad");
    (void)f.clocks(14);
    f.realtime(0xFA);
    (void)f.engine->pullFrame();  // the grid sits below the old one: re-armed, no hit
    CHECK(f.sink.take().empty());
    CHECK_FALSE(ons(f.clocks(7)).empty());
}

TEST_CASE("Engine repeat: tempo changes the step length", "[unit][control_engine]") {
    NoteFix f{{{"pad", {}}}};
    f.engine->setTempo(240);  // a 1/16 step is 62.5 ms
    f.cell([](BehaviorOutput& o) { o.toggleRepeat = true; }, "pad");
    f.press(36, 1, "pad");
    (void)f.sink.take();
    (void)f.frame(63ms);
    CHECK(ons(f.frame(63ms)) == V{36});
}

TEST_CASE("Engine repeat: a tempo below 20 bpm is clamped to 20", "[unit][control_engine]") {
    NoteFix f{{{"pad", {}}}};
    f.engine->setTempo(1);  // 20 bpm: a 1/16 step is 750 ms
    f.cell([](BehaviorOutput& o) { o.toggleRepeat = true; }, "pad");
    f.press(36, 1, "pad");
    (void)f.sink.take();
    CHECK(f.frame(700ms).empty());
    CHECK(ons(f.frame(50ms)) == V{36});
}

TEST_CASE("Engine repeat: the held pointer survives a republish and keeps repeating",
          "[unit][control_engine]") {
    NoteFix f{{{"pad", {}}}};
    f.cell([](BehaviorOutput& o) { o.toggleRepeat = true; }, "pad");
    f.press(36, 1, "pad");
    f.publish();
    (void)f.sink.take();
    (void)f.frame(kStep);
    CHECK(ons(f.frame(kStep)) == V{36});
    f.lift(1, "pad");
    CHECK(f.sink.take() == "80 24 40");
}

TEST_CASE("Engine repeat: a pointer cancelled by the behaviour stops its note",
          "[unit][control_engine]") {
    NoteFix f{{{"pad", {}}}};
    f.press(36, 1, "pad");
    f.ptr("pad", PointerPhase::cancel, 1);
    CHECK(f.sink.take() == "90 24 7F 80 24 40");
}
