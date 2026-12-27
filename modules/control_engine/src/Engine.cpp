#include "ms/control_engine/Engine.h"

#include "TickSource.h"

#include "ms/control_engine/ControlBehavior.h"
#include "ms/control_engine/ValueStore.h"

#include <algorithm>
#include <bitset>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>
#include <utility>
#include <vector>

namespace ms::control_engine {

namespace {

constexpr std::chrono::milliseconds kTriggerPulse{100};  // MIDI_SPEC.md §15.3
constexpr int kNoteOffVelocity = 0x40;                   // MIDI_SPEC.md §8.4
constexpr std::size_t kNoControl = static_cast<std::size_t>(-1);
constexpr std::chrono::milliseconds kDoubleTapTime{300};  // kDoubleTap, UI_UX_SPEC.md §1.1
constexpr double kDoubleTapDistance = 16;                 // kDoubleTap, pt
constexpr double kTouchSlop = 8;    // UI_UX_SPEC.md §1.1, pt: a press that moves more is no tap
constexpr double kPointerSlop = 4;  // UI_UX_SPEC.md §1.1, pt (mouse, pen)

struct ControlEntry {
    const model::Control* control = nullptr;
    const registry::ControlTypeDefinition* type = nullptr;
    const ControlBehavior* behavior = nullptr;
    std::size_t first = 0;  // first channel index
    std::size_t count = 0;  // channels, at most 2
    std::size_t pointers = 0;
    std::optional<foundation::TimePoint> lastInbound;
    std::optional<foundation::TimePoint> pulseUntil;
    std::optional<foundation::TimePoint> lastTap;  // `down` of the last tap, for double-tap
    foundation::Point lastTapAt;
    // noteEvents (MIDI_SPEC.md §8.3): pointers sounding each note, notes lit by inbound, shift.
    std::array<std::uint8_t, 128> held{};
    std::bitset<128> inbound;
    // HOLD latch (MIDI_SPEC.md §8.3): a note sounds while held or latched. Session state.
    bool hold = false;
    std::bitset<128> latched;
    int octave = 0;
    // padGrid beat repeat (MIDI_SPEC.md §8.3). Session state.
    bool repeat = false;
    std::uint8_t rate = kDefaultRepeatRate;
    std::int64_t lastGrid = 0;  // the grid tick of the last hit
    // Keyboard arpeggiator (MIDI_SPEC.md §8.3). Session state. While on, the sounding set (held or
    // latched) is played by the arp instead of sounding.
    bool arp = false;
    bool arpRunning = false;             // the arp has started on the current non-empty set
    int arpNote = -1;                    // the arp note on now; -1 none
    std::uint64_t arpStep = 0;           // steps played since the set became non-empty
    std::int64_t arpNext = 0;            // tick of the next step
    std::int64_t arpGrid = 0;            // grid tick of the last step
    std::int64_t arpOffAt = -1;          // tick of the gate note off; -1 none
    std::vector<std::uint8_t> arpOrder;  // the set in press order
    bool shownSynced = false;  // `synced` as the UI last saw it (marks the control changed)
};

struct BindingState {
    std::int32_t lastRaw = -1;  // -1: unknown
    bool noteOn = false;
};

struct Held {
    PointerId pointer = 0;
    std::size_t control = 0;
    PointerState state;
    std::optional<foundation::TimePoint> tapDown;  // set while the press can still be a tap
    foundation::Point tapAt;                       // where it went down
    int sounding = -1;                             // noteEvents: the note it sounds; -1 none
    std::int64_t repeatFrom = 0;  // repeat: the first grid tick this pointer may retrigger on
};

std::int64_t floorDiv(std::int64_t a, std::int64_t b) {
    const auto q = a / b;
    return ((a % b != 0) && ((a < 0) != (b < 0))) ? q - 1 : q;
}

double distance(foundation::Point a, foundation::Point b) {
    return std::hypot(static_cast<double>(a.x - b.x), static_cast<double>(a.y - b.y));
}

void collect(const std::vector<model::Control>& controls, std::vector<const model::Control*>& out) {
    for (const auto& c : controls) {
        out.push_back(&c);
        collect(c.children, out);
    }
}

// The receiving binding's kind for an inbound event; nullopt for kinds no MVP binding receives.
std::optional<mapping::TargetKind> targetKindOf(midi::MessageKind kind) {
    switch (kind) {
    case midi::MessageKind::noteOn:
    case midi::MessageKind::noteOff:
        return mapping::TargetKind::note;
    case midi::MessageKind::controlChange:
        return mapping::TargetKind::cc;
    case midi::MessageKind::programChange:
        return mapping::TargetKind::programValue;
    case midi::MessageKind::pitchBend:
        return mapping::TargetKind::pitchBend;
    case midi::MessageKind::channelPressure:
        return mapping::TargetKind::channelPressure;
    case midi::MessageKind::polyPressure:
    case midi::MessageKind::controlChange14:
    case midi::MessageKind::nrpn:
    case midi::MessageKind::rpn:
    case midi::MessageKind::sysEx:
    case midi::MessageKind::realtime:
        break;
    }
    return std::nullopt;
}

}  // namespace

struct Engine::Impl {
    MidiEventSink& sink;
    const BehaviorRegistry& behaviors;
    const registry::ControlTypeRegistry& types;
    const foundation::Clock& clock;

    EngineSnapshot snapshot;
    std::unique_ptr<ValueStore> values = std::make_unique<ValueStore>(0);
    std::vector<ControlEntry> controls;
    std::vector<std::size_t> owner;  // channel → control entry
    std::vector<BindingState> bindings;
    std::vector<Held> held;
    std::vector<bool> touchChanged;  // by control entry, until the next pullFrame
    TickSource ticks;
    std::mt19937 arpRng{std::random_device{}()};  // Engine::seedArp makes it deterministic (tests)

    Impl(MidiEventSink& s, const BehaviorRegistry& b, const registry::ControlTypeRegistry& t,
         const foundation::Clock& c)
        : sink(s), behaviors(b), types(t), clock(c) {}

    [[nodiscard]] const mapping::CompiledSurface* compiled() const {
        return snapshot.compiled.get();
    }

    // ponytail: linear scans over controls and bindings; a map when projects reach thousands.
    [[nodiscard]] std::size_t find(const model::ControlId& id) const {
        for (std::size_t i = 0; i < controls.size(); ++i) {
            if (controls[i].control->id == id) {
                return i;
            }
        }
        return kNoControl;
    }

    // False for a channel its type keeps out of scenes (the sceneMorph crossfader).
    [[nodiscard]] bool inScene(std::size_t channel) const {
        const auto e = find(compiled()->channels[channel].control);
        return e == kNoControl ||
               controls[e].type->channels.at(channel - controls[e].first).inScene;
    }

    [[nodiscard]] BehaviorContext context(std::size_t index, std::size_t otherPointers) const {
        const auto& e = controls[index];
        BehaviorContext ctx{*e.type, *e.control, {}, otherPointers};
        ctx.octave = e.octave;
        ctx.rate = e.rate;
        for (std::size_t c = 0; c < e.count; ++c) {
            ctx.positions[c] = values->value(e.first + c);
            ctx.defaults[c] = compiled()->channels[e.first + c].defaultValue;
        }
        return ctx;
    }

    void send(const mapping::OutgoingBinding& b, const midi::MidiEvent::Made& made,
              foundation::TimePoint cause) {
        if (made.ok()) {
            sink.send(OutgoingMidi{b.port, made.value(), cause, b.binding, compiled()->generation});
        }
    }

    void sendNoteOff(const mapping::OutgoingBinding& b, foundation::TimePoint cause) {
        sendNoteOff(b, cause, b.number);
    }
    void sendNoteOff(const mapping::OutgoingBinding& b, foundation::TimePoint cause,
                     std::uint8_t note) {
        send(b, midi::MidiEvent::noteOff(midi::Channel{b.midiChannel}, note, kNoteOffVelocity),
             cause);
    }

    // Every noteStream binding of the control's channel, in array order (MIDI_SPEC.md §8.3);
    // velocity range.max.
    // With the arp on, the keys do not sound: only emitNote (the arp itself) sends.
    void sendNote(const ControlEntry& e, std::uint8_t note, bool on, foundation::TimePoint cause) {
        if (!e.arp) {
            emitNote(e, note, on, cause);
        }
    }
    void emitNote(const ControlEntry& e, std::uint8_t note, bool on, foundation::TimePoint cause) {
        for (const auto& b : compiled()->outgoing) {
            if (b.channel != e.first || b.kind != mapping::TargetKind::noteStream) {
                continue;
            }
            if (on) {
                send(b,
                     midi::MidiEvent::noteOn(midi::Channel{b.midiChannel}, note,
                                             b.range.noteVelocity(1.0)),
                     cause);
            } else {
                sendNoteOff(b, cause, note);
            }
        }
    }

    // ---- arpeggiator

    [[nodiscard]] static std::bitset<128> soundingSet(const ControlEntry& e) {
        std::bitset<128> set = e.latched;
        for (std::size_t n = 0; n < e.held.size(); ++n) {
            if (e.held.at(n) > 0) {
                set.set(n);
            }
        }
        return set;
    }

    [[nodiscard]] static int arpRateTicks(const ControlEntry& e) {
        const auto label = registry::effectiveString(*e.type, e.control->props, "arpRate");
        for (const auto& r : kRepeatRates) {
            if (label == r.label) {
                return r.ticks;
            }
        }
        return kRepeatRates.at(kDefaultRepeatRate).ticks;
    }

    // The pattern for the current set: expanded over the octaves, in the mode's order.
    [[nodiscard]] std::vector<int> arpPattern(const ControlEntry& e) {
        const auto mode = registry::effectiveString(*e.type, e.control->props, "arpMode");
        const int octaves = static_cast<int>(std::clamp(
            registry::effectiveNumber(*e.type, e.control->props, "arpOctaves"), 1.0, 4.0));
        std::vector<int> list;
        for (int o = 0; o < octaves; ++o) {
            for (const auto n : e.arpOrder) {
                if (n + (12 * o) <= 127) {
                    list.push_back(n + (12 * o));
                }
            }
        }
        if (mode == "asPlayed" || mode == "random") {
            return list;
        }
        std::sort(list.begin(), list.end());
        list.erase(std::unique(list.begin(), list.end()), list.end());
        if (mode == "down") {
            std::reverse(list.begin(), list.end());
        } else if (mode == "upDown") {  // up then down, the top and bottom not repeated
            for (auto i = static_cast<std::ptrdiff_t>(list.size()) - 2; i >= 1; --i) {
                list.push_back(list.at(static_cast<std::size_t>(i)));
            }
        }
        return list;
    }

    void arpOff(ControlEntry& e, foundation::TimePoint now) {
        if (e.arpNote >= 0) {
            emitNote(e, static_cast<std::uint8_t>(e.arpNote), false, now);
            e.arpNote = -1;
        }
        e.arpOffAt = -1;
    }

    // Step: the previous arp note off, the next on; `at` is the tick the gate counts from.
    void arpPlay(ControlEntry& e, foundation::TimePoint now, std::int64_t at) {
        const auto pattern = arpPattern(e);
        arpOff(e, now);
        if (pattern.empty()) {
            return;
        }
        const auto len = pattern.size();
        const auto mode = registry::effectiveString(*e.type, e.control->props, "arpMode");
        const auto i = mode == "random" ? static_cast<std::size_t>(arpRng() % len)
                                        : static_cast<std::size_t>(e.arpStep % len);
        ++e.arpStep;
        e.arpNote = pattern.at(i);
        emitNote(e, static_cast<std::uint8_t>(e.arpNote), true, now);
        const double gate = std::clamp(
            registry::effectiveNumber(*e.type, e.control->props, "arpGate"), 10.0, 100.0);
        const auto k = arpRateTicks(e);
        // 100 %: legato, the off comes with the next step
        e.arpOffAt =
            gate >= 100 ? -1 : at + std::max<std::int64_t>(1, std::llround(k * gate / 100));
    }

    // After any change of the set: keeps the press order, starts the arp on the first note (played
    // at once), ends it when the set is empty.
    void arpUpdate(std::size_t index, foundation::TimePoint now) {
        auto& e = controls[index];
        if (e.type == nullptr || e.type->id != "keyboard") {
            return;
        }
        const auto set = soundingSet(e);
        std::erase_if(e.arpOrder, [&](std::uint8_t n) { return !set.test(n); });
        for (std::size_t n = 0; n < set.size(); ++n) {
            if (set.test(n) &&
                std::find(e.arpOrder.begin(), e.arpOrder.end(), n) == e.arpOrder.end()) {
                e.arpOrder.push_back(static_cast<std::uint8_t>(n));
            }
        }
        if (!e.arp) {
            return;
        }
        if (set.none()) {
            arpOff(e, now);
            e.arpRunning = false;
            e.arpStep = 0;
            return;
        }
        if (e.arpRunning) {
            return;
        }
        e.arpRunning = true;
        e.arpStep = 0;
        // the shared grid is realigned only when nothing else (arp or repeating pad) runs on it
        const bool other =
            std::any_of(controls.begin(), controls.end(),
                        [&](const ControlEntry& c) { return &c != &e && c.arpRunning; }) ||
            std::any_of(held.begin(), held.end(),
                        [&](const Held& h) { return h.sounding >= 0 && active(h.control); });
        if (!other) {
            ticks.align(now);  // internal tempo: the grid starts at the first note
        }
        const auto pos = ticks.position(now);
        const auto k = arpRateTicks(e);
        e.arpGrid = floorDiv(pos, k) * k;
        // like beat repeat: the next step is the first grid tick more than half a step after the
        // first note, so a grid tick right after it does not flam
        e.arpNext = floorDiv(pos + (k / 2) + k, k) * k;
        arpPlay(e, now, pos);
    }

    // ponytail: arp steps fire on the display frame after their grid tick (jitter <= 1 frame), like
    // repeat hits; the gate is counted in ticks (1/24 beat resolution).
    void arpFrame(std::size_t index, foundation::TimePoint now) {
        auto& e = controls[index];
        if (!e.arp || !e.arpRunning) {
            return;
        }
        const auto pos = ticks.position(now);
        const auto k = arpRateTicks(e);
        if (pos < e.arpGrid) {  // the position went back (Start): tick 0 is the next step
            e.arpGrid = floorDiv(pos, k) * k;
            e.arpNext = std::max<std::int64_t>(0, e.arpGrid);
        }
        if (pos >= e.arpNext) {  // a stall gives one step, never a burst
            e.arpGrid = floorDiv(pos, k) * k;
            e.arpNext = e.arpGrid + k;
            arpPlay(e, now, e.arpGrid);
        }
        if (e.arpNote >= 0 && e.arpOffAt >= 0 && pos >= e.arpOffAt) {
            arpOff(e, now);
        }
    }

    void setArp(std::size_t index, bool on, foundation::TimePoint cause) {
        auto& e = controls[index];
        if (e.arp == on) {
            return;
        }
        const auto set = soundingSet(e);
        if (on) {  // what sounds goes off; the arp takes the set
            for (std::size_t n = 0; n < set.size(); ++n) {
                if (set.test(n)) {
                    emitNote(e, static_cast<std::uint8_t>(n), false, cause);
                }
            }
            e.arp = true;
            arpUpdate(index, cause);
        } else {  // the arp note goes off; the set sounds as without the arp
            arpOff(e, cause);
            e.arp = false;
            e.arpRunning = false;
            e.arpStep = 0;
            for (std::size_t n = 0; n < set.size(); ++n) {
                if (set.test(n)) {
                    emitNote(e, static_cast<std::uint8_t>(n), true, cause);
                }
            }
        }
        touchChanged[index] = true;
    }

    // A key held by two pointers sounds once and stops when the last one leaves it.
    // `down`: the touch just landed; on a latched key it unlatches instead (silent for the rest).
    // Returns true when the touch unlatched a key instead of playing it.
    bool pressNote(std::size_t index, Held& pointer, std::uint8_t key, foundation::TimePoint cause,
                   bool down) {
        auto& e = controls[index];
        const int n = static_cast<int>(key) + (e.behavior->shiftStep() * e.octave);
        if (n < 0 || n > 127) {
            return false;
        }
        const auto un = static_cast<std::size_t>(n);
        if (down && e.latched.test(un)) {
            e.latched.reset(un);
            if (e.held.at(un) == 0) {
                sendNote(e, static_cast<std::uint8_t>(n), false, cause);
            }
            pointer.state.ignore = true;
            pointer.state.key = -1;
            touchChanged[index] = true;
            return true;
        }
        pointer.sounding = n;
        if (e.held.at(un)++ == 0 && !e.latched.test(un)) {
            sendNote(e, static_cast<std::uint8_t>(n), true, cause);
        }
        if (active(index)) {
            armRepeat(index, pointer);
        }
        touchChanged[index] = true;
        return false;
    }

    [[nodiscard]] static int rateTicks(const ControlEntry& e) {
        return kRepeatRates.at(e.rate).ticks;
    }

    // The press itself sounded as a normal note on. The grid takes over from half a step later, so
    // a grid tick right after the press does not flam. With no repeating pointer anywhere and no
    // MIDI clock, the grid is aligned to this press.
    void armRepeat(std::size_t index, Held& pointer) {
        auto& e = controls[index];
        const auto now = clock.now();
        const bool other = std::any_of(held.begin(), held.end(), [&](const Held& h) {
            return &h != &pointer && h.sounding >= 0 && active(h.control);
        });
        if (!other) {
            const bool arpRuns = std::any_of(controls.begin(), controls.end(),
                                             [](const ControlEntry& c) { return c.arpRunning; });
            if (!arpRuns) {
                ticks.align(now);
            }
            e.lastGrid = floorDiv(ticks.position(now), rateTicks(e)) * rateTicks(e);
        }
        // floored position: +1 keeps at least half a step to the next grid tick
        pointer.repeatFrom = ticks.position(now) + (rateTicks(e) / 2) + 1;
    }

    // Repeating: latched on, or a finger rests on the rate strip (momentary).
    [[nodiscard]] bool active(std::size_t index) const {
        return controls[index].repeat || std::any_of(held.begin(), held.end(), [&](const Held& h) {
                   return h.control == index && h.state.strip;
               });
    }

    // Repeat just became active: no instant hit, held pointers join from now.
    void arm(std::size_t index) {
        auto& e = controls[index];
        const auto pos = ticks.position(clock.now());
        e.lastGrid = floorDiv(pos, rateTicks(e)) * rateTicks(e);
        for (auto& h : held) {
            if (h.control == index) {
                h.repeatFrom = pos;
            }
        }
    }

    void setRepeat(std::size_t index, bool on) {
        auto& e = controls[index];
        const bool was = active(index);
        e.repeat = on;
        if (on && !was) {
            arm(index);
        }
        touchChanged[index] = true;
    }

    // The first finger on the strip starts a momentary repeat unless one is already running.
    void stripDown(std::size_t index, const Held& pointer) {
        const bool other = std::any_of(held.begin(), held.end(), [&](const Held& h) {
            return &h != &pointer && h.control == index && h.state.strip;
        });
        if (!controls[index].repeat && !other) {
            arm(index);
        }
        touchChanged[index] = true;
    }

    // A rate change keeps the grid: no instant hit, the new spacing from the next grid tick.
    void setRate(std::size_t index, std::uint8_t rate) {
        auto& e = controls[index];
        if (rate == e.rate || rate >= kRepeatRates.size()) {
            return;
        }
        e.rate = rate;
        e.lastGrid = floorDiv(ticks.position(clock.now()), rateTicks(e)) * rateTicks(e);
        touchChanged[index] = true;
    }

    // One retrigger per distinct note sounded by a repeating pointer, on the latest grid tick
    // reached: a stall gives one hit, never a burst. A tick below lastGrid is a Start reset.
    // ponytail: repeat hits fire on the display frame after their grid tick (jitter <= 1 frame,
    // 8-17 ms); upgrade: lookahead + CoreMIDI-timestamped sends (MidiSender gains a time) if the
    // device test hears it.
    // ponytail: 100 % gate (off right before the next on); add a gate length if a synth needs gaps.
    void repeatHits(std::size_t index, foundation::TimePoint now) {
        auto& e = controls[index];
        const auto k = rateTicks(e);
        const auto grid = floorDiv(ticks.position(now), k) * k;
        if (grid < e.lastGrid) {  // the position went back: every pointer is armed again
            e.lastGrid = grid;
            for (auto& h : held) {
                h.repeatFrom = std::min(h.repeatFrom, grid);
            }
            return;
        }
        if (grid == e.lastGrid) {
            return;
        }
        e.lastGrid = grid;
        std::bitset<128> done;
        for (const auto& h : held) {
            if (h.control != index || h.sounding < 0 || h.repeatFrom > grid ||
                done.test(static_cast<std::size_t>(h.sounding))) {
                continue;
            }
            done.set(static_cast<std::size_t>(h.sounding));
            sendNote(e, static_cast<std::uint8_t>(h.sounding), false, now);
            sendNote(e, static_cast<std::uint8_t>(h.sounding), true, now);
        }
    }

    void releaseNote(std::size_t index, Held& pointer, foundation::TimePoint cause) {
        if (pointer.sounding < 0) {
            return;
        }
        auto& e = controls[index];
        auto& count = e.held.at(static_cast<std::size_t>(pointer.sounding));
        if (count > 0 && --count == 0) {
            if (e.hold) {
                e.latched.set(static_cast<std::size_t>(pointer.sounding));
            } else {
                sendNote(e, static_cast<std::uint8_t>(pointer.sounding), false, cause);
            }
        }
        pointer.sounding = -1;
        touchChanged[index] = true;
    }

    // Note off for every held note; the pointers keep their keys but sound nothing.
    void allNotesOff(std::size_t index, foundation::TimePoint cause) {
        auto& e = controls[index];
        for (std::size_t n = 0; n < e.held.size(); ++n) {
            if (e.held.at(n) > 0) {
                sendNote(e, static_cast<std::uint8_t>(n), false, cause);
            }
        }
        e.held.fill(0);
        for (auto& h : held) {
            if (h.control == index) {
                h.sounding = -1;
            }
        }
        touchChanged[index] = true;
    }

    void shiftOctave(std::size_t index, int shift, foundation::TimePoint cause) {
        auto& e = controls[index];
        const int clamped = e.behavior->clampOctave(context(index, e.pointers), shift);
        if (clamped == e.octave) {
            return;
        }
        if (e.hold) {  // latched notes are absolute: pointer-held ones join them, no note off
            for (std::size_t n = 0; n < e.held.size(); ++n) {
                if (e.held.at(n) > 0) {
                    e.latched.set(n);
                }
            }
            e.held.fill(0);
            for (auto& h : held) {
                if (h.control == index) {
                    h.sounding = -1;
                }
            }
            touchChanged[index] = true;
        } else {
            allNotesOff(index, cause);
        }
        e.octave = clamped;
    }

    // HOLD off releases every latched note no pointer holds; those still held end at their up.
    void setHold(std::size_t index, bool on, foundation::TimePoint cause) {
        auto& e = controls[index];
        e.hold = on;
        if (!on) {
            for (std::size_t n = 0; n < e.latched.size(); ++n) {
                if (e.latched.test(n) && e.held.at(n) == 0) {
                    sendNote(e, static_cast<std::uint8_t>(n), false, cause);
                }
            }
            e.latched.reset();
        }
        touchChanged[index] = true;
    }

    // The outgoing pipeline of one channel (MIDI_SPEC.md §6.1): every out binding in array order.
    void runOutgoing(std::size_t channel, double previous, double position,
                     foundation::TimePoint cause) {
        const auto& info = compiled()->channels[channel];
        const double v = mapping::forward(info, position);
        const double before = mapping::forward(info, previous);
        for (const auto& b : compiled()->outgoing) {
            if (b.channel != channel) {
                continue;
            }
            if (b.kind == mapping::TargetKind::noteStream) {
                continue;  // notes come from keys, not from the channel value
            }
            auto& state = bindings[b.binding];
            const midi::Channel ch{b.midiChannel};
            if (b.kind == mapping::TargetKind::note) {
                if (v > 0 && !state.noteOn) {
                    state.noteOn = true;
                    send(b, midi::MidiEvent::noteOn(ch, b.number, b.range.noteVelocity(v)), cause);
                } else if (v <= 0 && state.noteOn) {
                    state.noteOn = false;
                    sendNoteOff(b, cause);
                }
                continue;
            }
            if (b.kind == mapping::TargetKind::programEvent) {
                if (before <= 0 && v > 0) {
                    send(b, midi::MidiEvent::programChange(ch, b.number), cause);
                }
                continue;
            }
            const auto raw = b.range.toRaw(v);
            if (std::cmp_equal(raw, state.lastRaw)) {
                continue;  // dedup (MIDI_SPEC.md §10.1)
            }
            state.lastRaw = raw;
            if (b.kind == mapping::TargetKind::cc) {
                send(b, midi::MidiEvent::controlChange(ch, b.number, raw), cause);
            } else if (b.kind == mapping::TargetKind::programValue) {
                send(b, midi::MidiEvent::programChange(ch, raw), cause);
            } else if (b.kind == mapping::TargetKind::pitchBend) {
                send(b, midi::MidiEvent::pitchBend(ch, raw), cause);
            } else {
                send(b, midi::MidiEvent::channelPressure(ch, raw), cause);
            }
        }
    }

    // Returns `step` when a continuous channel crosses or lands on its default inside (0, 1), or
    // reaches 0 or 1 from inside (the detent and the end stops).
    Feel setGesture(std::size_t channel, double position, foundation::TimePoint cause) {
        const double previous = values->value(channel);
        values->set(channel, position, ValueOrigin::gesture());
        const double now = values->value(channel);
        runOutgoing(channel, previous, now, cause);
        if (compiled()->channels[channel].kind != registry::ChannelKind::continuous ||
            previous == now) {
            return Feel::none;
        }
        const double def = compiled()->channels[channel].defaultValue;
        const bool detent = def > 0 && def < 1 && previous != def &&
                            (now == def || (previous - def) * (now - def) < 0);
        const bool stop = (now <= 0 && previous > 0) || (now >= 1 && previous < 1);
        return detent || stop ? Feel::step : Feel::none;
    }

    void endPulse(ControlEntry& e, foundation::TimePoint cause) {
        if (e.pulseUntil && e.count > 0) {
            e.pulseUntil.reset();
            setGesture(e.first, 0, cause);
        }
    }

    // `pointer`: the pointer the output came from (none for wheel). Returns the output's Feel;
    // the wheel plays nothing.
    Feel apply(std::size_t index, const BehaviorOutput& out, foundation::TimePoint cause,
               Held* pointer = nullptr, bool down = false) {
        Feel feel = out.feel;
        if (pointer != nullptr && (out.note || out.noteRelease)) {
            releaseNote(index, *pointer, cause);
            if (out.note && pressNote(index, *pointer, *out.note, cause, down)) {
                feel = Feel::step;  // a tap that unlatches a key
            }
        }
        if (out.toggleHold) {
            setHold(index, !controls[index].hold, cause);
        }
        if (out.toggleArp) {
            setArp(index, !controls[index].arp, cause);
        }
        if (out.toggleRepeat) {
            setRepeat(index, !controls[index].repeat);
        }
        if (out.rate) {
            setRate(index, *out.rate);
        }
        if (out.stripDown && pointer != nullptr) {
            stripDown(index, *pointer);
        }
        if (out.octave) {
            shiftOctave(index, *out.octave, cause);
        }
        arpUpdate(index, cause);
        auto& e = controls[index];
        if (out.endPulse || out.pulse) {
            endPulse(e, cause);
        }
        if (out.pulse) {
            e.pulseUntil = clock.now() + kTriggerPulse;
        }
        for (std::size_t c = 0; c < e.count; ++c) {
            if (const auto& position = out.positions[c]; position) {
                feel = std::max(feel, setGesture(e.first + c, *position, cause));
            }
        }
        return pointer != nullptr ? feel : Feel::none;
    }

    void setTouched(std::size_t index, bool touched) {
        const auto& e = controls[index];
        for (std::size_t c = 0; c < e.count; ++c) {
            values->setTouched(e.first + c, touched);
        }
        touchChanged[index] = true;
    }

    // Ends one held pointer: up or cancel. `heldIndex` is into `held`.
    Feel release(std::size_t heldIndex, const PointerEvent* up, foundation::TimePoint cause) {
        Held h = held[heldIndex];
        held.erase(held.begin() + static_cast<std::ptrdiff_t>(heldIndex));
        auto& e = controls[h.control];
        const auto ctx = context(h.control, e.pointers - 1);
        const auto out = up != nullptr ? e.behavior->onPointer(*up, ctx, h.state)
                                       : e.behavior->onCancel(ctx, h.state);
        const auto feel = apply(h.control, out, cause, &h);
        if (h.state.strip) {
            touchChanged[h.control] = true;  // the momentary repeat ends
        }
        if (--e.pointers == 0) {
            setTouched(h.control, false);
        }
        return feel;
    }

    // The new outgoing binding with `old`'s binding id and an unchanged target, if any.
    [[nodiscard]] const mapping::OutgoingBinding*
    sameTarget(const mapping::OutgoingBinding& old, const mapping::CompiledSurface& next) const {
        const auto& id = compiled()->bindings[old.binding];
        for (const auto& b : next.outgoing) {
            if (next.bindings[b.binding] == id && b.port == old.port && b.kind == old.kind &&
                b.midiChannel == old.midiChannel && b.number == old.number &&
                b.range == old.range) {
                return &b;
            }
        }
        return nullptr;
    }

    // Silenced: one pass reconciling old and new state by control and channel
    // NOLINTNEXTLINE(readability-function-cognitive-complexity)
    void publish(EngineSnapshot next) {
        const bool sameProject =
            snapshot.project && next.project && snapshot.project->id == next.project->id;
        const auto* oldCompiled = compiled();

        // A binding's state carries over only to the same binding id with the same outgoing
        // target; everything else starts fresh, and a note it left on gets its note off
        // (MIDI_SPEC.md §13): project close or switch, binding deleted or retargeted.
        std::vector<BindingState> states(next.compiled ? next.compiled->bindings.size() : 0);
        if (oldCompiled != nullptr) {
            const auto now = clock.now();
            for (const auto& b : oldCompiled->outgoing) {
                const auto* carried =
                    sameProject && next.compiled ? sameTarget(b, *next.compiled) : nullptr;
                if (carried != nullptr) {
                    states[carried->binding] = bindings[b.binding];
                } else if (b.kind == mapping::TargetKind::note && bindings[b.binding].noteOn) {
                    bindings[b.binding].noteOn = false;
                    sendNoteOff(b, now);
                } else if (b.kind == mapping::TargetKind::noteStream &&
                           owner[b.channel] != kNoControl) {
                    const auto& keys = controls[owner[b.channel]].held;
                    const auto& latch = controls[owner[b.channel]].latched;
                    for (std::size_t n = 0; n < keys.size(); ++n) {
                        // with the arp on the set does not sound: only the arp note does
                        if (!controls[owner[b.channel]].arp && (keys.at(n) > 0 || latch.test(n))) {
                            sendNoteOff(b, now, static_cast<std::uint8_t>(n));
                        }
                    }
                    if (const int arpNote = controls[owner[b.channel]].arpNote; arpNote >= 0) {
                        sendNoteOff(b, now, static_cast<std::uint8_t>(arpNote));
                    }
                }
            }
        }

        std::vector<const model::Control*> all;
        if (next.project) {
            for (const auto& page : next.project->pages) {
                collect(page.controls, all);
            }
        }
        const std::size_t channelCount = next.compiled ? next.compiled->channels.size() : 0;

        std::vector<ControlEntry> entries;
        std::vector<std::size_t> owners(channelCount, kNoControl);
        for (const auto* c : all) {
            ControlEntry e;
            e.control = c;
            e.type = types.find(c->type);
            if (e.type == nullptr) {
                continue;
            }
            e.behavior = e.type->touch ? behaviors.find(c->type) : nullptr;
            for (std::size_t i = 0; i < channelCount; ++i) {
                if (next.compiled->channels[i].control == c->id) {
                    if (e.count == 0) {
                        e.first = i;
                    }
                    if (e.count < 2) {
                        owners[i] = entries.size();
                        ++e.count;
                    }
                }
            }
            if (const auto old = find(c->id); old != kNoControl) {
                e.lastInbound = controls[old].lastInbound;
                e.pulseUntil = controls[old].pulseUntil;
                e.lastTap = controls[old].lastTap;
                e.lastTapAt = controls[old].lastTapAt;
                e.held = controls[old].held;
                e.inbound = controls[old].inbound;
                if (sameProject) {
                    e.hold = controls[old].hold;
                    e.latched = controls[old].latched;
                    e.repeat = controls[old].repeat;
                    e.rate = controls[old].rate;
                    e.lastGrid = controls[old].lastGrid;
                    e.arp = controls[old].arp;
                    e.arpRunning = controls[old].arpRunning;
                    e.arpNote = controls[old].arpNote;
                    e.arpStep = controls[old].arpStep;
                    e.arpNext = controls[old].arpNext;
                    e.arpGrid = controls[old].arpGrid;
                    e.arpOffAt = controls[old].arpOffAt;
                    e.arpOrder = controls[old].arpOrder;
                }
                // ponytail: a key range edited below the shift is clamped without note offs;
                // edits happen with every pointer cancelled.
                if (e.behavior != nullptr) {
                    BehaviorContext ctx{*e.type, *e.control};
                    e.octave = e.behavior->clampOctave(ctx, controls[old].octave);
                }
            }
            entries.push_back(e);
        }

        auto store = std::make_unique<ValueStore>(channelCount);
        for (std::size_t i = 0; i < channelCount; ++i) {
            const auto& info = next.compiled->channels[i];
            std::optional<mapping::ChannelIndex> old;
            if (oldCompiled != nullptr) {
                old = oldCompiled->channelOf(info.control, info.channel);
            }
            if (old) {
                store->set(i, values->value(*old), values->origin(*old));
            } else {
                store->set(i, info.defaultValue, ValueOrigin::preset());
            }
        }

        // Held pointers stay with their control if it still exists.
        std::vector<Held> keep;
        for (const auto& h : held) {
            const auto id = controls[h.control].control->id;
            for (std::size_t i = 0; i < entries.size(); ++i) {
                if (entries[i].control->id == id && entries[i].behavior != nullptr) {
                    Held moved = h;
                    moved.control = i;
                    keep.push_back(moved);
                    ++entries[i].pointers;
                }
            }
        }

        snapshot = std::move(next);
        values = std::move(store);
        controls = std::move(entries);
        owner = std::move(owners);
        bindings = std::move(states);
        held = std::move(keep);
        touchChanged.assign(controls.size(), false);
        for (std::size_t i = 0; i < controls.size(); ++i) {
            if (controls[i].pointers > 0) {
                setTouched(i, true);
            }
        }
    }

    Feel pointer(const model::ControlId& id, const PointerEvent& ev) {
        const auto index = find(id);
        if (index == kNoControl) {
            return Feel::none;
        }
        auto& e = controls[index];
        const auto heldIt = std::find_if(held.begin(), held.end(), [&](const Held& h) {
            return h.pointer == ev.pointerId && h.control == index;
        });
        if (ev.phase == PointerPhase::down) {
            if (e.behavior == nullptr || heldIt != held.end() ||
                (e.pointers > 0 && !e.behavior->multiTouch())) {
                return Feel::none;
            }
            if (e.pointers++ == 0) {
                setTouched(index, true);
            }
            auto ctx = context(index, e.pointers - 1);
            ctx.doubleTap = e.lastTap && ev.timestamp - *e.lastTap <= kDoubleTapTime &&
                            distance(ev.position, e.lastTapAt) <= kDoubleTapDistance;
            // Only a finished tap pairs (recorded at `up`); a double-tap consumes both taps, so a
            // third tap starts a new pair.
            e.lastTap.reset();
            held.push_back(Held{
                ev.pointerId, index, PointerState{.last = ev.position, .start = {}, .downTime = {}},
                ctx.doubleTap ? std::nullopt : std::optional{ev.timestamp}, ev.position});
            const auto out = e.behavior->onPointer(ev, ctx, held.back().state);
            return apply(index, out, ev.timestamp, &held.back(), true);
        }
        if (heldIt == held.end()) {
            return Feel::none;
        }
        const auto heldIndex = static_cast<std::size_t>(heldIt - held.begin());
        const double slop = ev.kind == PointerKind::touch ? kTouchSlop : kPointerSlop;
        if (ev.phase != PointerPhase::cancel && distance(ev.position, heldIt->tapAt) > slop) {
            heldIt->tapDown.reset();  // a drag, not a tap
        }
        if (ev.phase == PointerPhase::up && heldIt->tapDown) {
            e.lastTap = heldIt->tapDown;
            e.lastTapAt = heldIt->tapAt;
        }
        if (ev.phase == PointerPhase::move) {
            const auto out =
                e.behavior->onPointer(ev, context(index, e.pointers - 1), heldIt->state);
            heldIt->state.last = ev.position;
            return apply(index, out, ev.timestamp, &*heldIt);
        }
        return release(heldIndex, ev.phase == PointerPhase::up ? &ev : nullptr, ev.timestamp);
    }

    void cancelAll() {
        const auto now = clock.now();
        while (!held.empty()) {
            release(held.size() - 1, nullptr, now);
        }
        for (auto& e : controls) {
            endPulse(e, now);
        }
    }

    void applyIncoming(const InboundEvent& in) {
        if (in.event.kind == midi::MessageKind::realtime) {
            // ponytail: clock from two inputs at once ("All devices" + own port) counts twice;
            // track per source if it shows up. Song Position is not decoded, so the phase after
            // a Continue is not bar-aligned.
            constexpr std::uint16_t kClock = 0xF8;
            constexpr std::uint16_t kStart = 0xFA;
            if (in.event.index == kClock) {
                ticks.clock(clock.now());
            } else if (in.event.index == kStart) {
                ticks.start(clock.now());
                // Held pads sound on the new bar's downbeat: grid tick 0 is above lastGrid.
                for (auto& e : controls) {
                    e.lastGrid = -rateTicks(e);
                    if (e.arpRunning) {  // tick 0 of the new bar is the next arp step
                        e.arpGrid = -arpRateTicks(e);
                        e.arpNext = 0;
                    }
                }
                for (auto& h : held) {
                    h.repeatFrom = std::min<std::int64_t>(h.repeatFrom, 0);
                }
            }
            return;
        }
        const auto* surface = compiled();
        const auto kind = targetKindOf(in.event.kind);
        if (surface == nullptr || !kind) {
            return;
        }
        const bool numbered =
            *kind == mapping::TargetKind::note || *kind == mapping::TargetKind::cc;
        const auto raw = static_cast<std::int32_t>(
            *kind == mapping::TargetKind::programValue ? in.event.index : in.event.value);
        for (const auto& m : surface->incoming) {
            // A keyboard binding receives every note of its channel (MIDI_SPEC.md §8.3).
            const bool stream =
                m.kind == mapping::TargetKind::noteStream && *kind == mapping::TargetKind::note;
            if ((m.kind != *kind && !stream) || m.midiChannel != in.event.channel.number ||
                !(m.port == in.port) || (numbered && !stream && m.number != in.event.index)) {
                continue;
            }
            if (stream) {
                // Display only, whatever the touch (MIDI_SPEC.md §9.1 rule 3): lights the key.
                if (owner[m.channel] != kNoControl && in.event.index < 128) {
                    auto& e = controls[owner[m.channel]];
                    e.inbound.set(in.event.index,
                                  in.event.kind == midi::MessageKind::noteOn && raw > 0);
                    e.lastInbound = clock.now();
                    touchChanged[owner[m.channel]] = true;
                }
                continue;
            }
            if (values->touched(m.channel)) {
                continue;  // touch priority: dropped and discarded (MIDI_SPEC.md §9.1 rule 3)
            }
            const auto& info = surface->channels[m.channel];
            double v = 0;
            if (*kind == mapping::TargetKind::note) {
                if (in.event.kind == midi::MessageKind::noteOn && raw > 0) {
                    v = m.range.toNormalised(static_cast<std::uint16_t>(raw));
                }
                bindings[m.binding].noteOn = v > 0;  // the note follows v (MIDI_SPEC.md §6.1)
            } else {
                v = m.range.toNormalised(static_cast<std::uint16_t>(raw));
                bindings[m.binding].lastRaw = raw;
            }
            if (info.kind == registry::ChannelKind::binary) {
                v = v > 0 ? 1 : 0;
            }
            values->set(m.channel, mapping::inverse(info, v), ValueOrigin::inbound(m.binding));
            if (owner[m.channel] != kNoControl) {
                controls[owner[m.channel]].lastInbound = clock.now();
            }
        }
    }

    void wheel(const model::ControlId& id, const WheelEvent& ev) {
        const auto index = find(id);
        if (index == kNoControl || controls[index].behavior == nullptr) {
            return;
        }
        const auto& e = controls[index];
        apply(index, e.behavior->onWheel(ev, context(index, e.pointers)), ev.timestamp);
    }

    void resetSentState() {
        // Note states go off without a note off (MIDI_SPEC.md §9.2, §13: the endpoint is new).
        for (auto& b : bindings) {
            b = BindingState{};
        }
        for (auto& e : controls) {
            e.held.fill(0);
            e.latched.reset();
            e.arpNote = -1;  // forgotten, not sent: the endpoint is new
            e.arpRunning = false;
            e.arpOffAt = -1;
            e.arpOrder.clear();
        }
        for (auto& h : held) {
            h.sounding = -1;
        }
    }

    FrameChanges pullFrame() {
        const auto now = clock.now();
        for (auto& e : controls) {
            if (e.pulseUntil && now >= *e.pulseUntil) {
                endPulse(e, now);
            }
        }
        const bool synced = ticks.synced(now);
        for (std::size_t i = 0; i < controls.size(); ++i) {
            arpFrame(i, now);
            auto& e = controls[i];
            if (!active(i)) {
                continue;
            }
            if (e.pointers > 0) {
                repeatHits(i, now);
            }
            if (e.shownSynced != synced) {
                e.shownSynced = synced;
                touchChanged[i] = true;
            }
        }
        std::vector<bool> changed = touchChanged;
        changed.resize(controls.size(), false);
        values->drainDirty([&](std::size_t channel, double, ValueOrigin) {
            if (owner[channel] != kNoControl) {
                changed[owner[channel]] = true;
            }
        });
        touchChanged.assign(controls.size(), false);
        FrameChanges frame;
        for (std::size_t i = 0; i < controls.size(); ++i) {
            if (changed[i]) {
                frame.changed.push_back(controls[i].control->id);
            }
        }
        return frame;
    }
};

Engine::Engine(MidiEventSink& sink, const BehaviorRegistry& behaviors,
               const registry::ControlTypeRegistry& types, const foundation::Clock& clock)
    : impl_(std::make_unique<Impl>(sink, behaviors, types, clock)) {}

Engine::~Engine() = default;

void Engine::publish(EngineSnapshot snapshot) { impl_->publish(std::move(snapshot)); }

Feel Engine::pointer(const model::ControlId& control, const PointerEvent& event) {
    return impl_->pointer(control, event);
}

void Engine::cancelAllPointers() { impl_->cancelAll(); }

void Engine::applyIncoming(const InboundEvent& event) { impl_->applyIncoming(event); }

FrameChanges Engine::pullFrame() { return impl_->pullFrame(); }

ControlLive Engine::live(const model::ControlId& control) const {
    const auto index = impl_->find(control);
    if (index == kNoControl) {
        return {};
    }
    const auto& e = impl_->controls[index];
    ControlLive live;
    live.channelCount = static_cast<std::uint8_t>(e.count);
    for (std::size_t c = 0; c < e.count; ++c) {
        live.positions[c] = impl_->values->value(e.first + c);
    }
    live.touched = e.pointers > 0;
    live.lastInbound = e.lastInbound;
    live.notes = e.inbound;
    for (std::size_t n = 0; n < e.held.size(); ++n) {
        if (e.held.at(n) > 0) {
            live.notes.set(n);
        }
    }
    live.notes |= e.latched;
    live.octave = e.octave;
    live.hold = e.hold;
    live.arp = e.arp;
    live.repeat = e.repeat;
    live.rate = e.rate;
    live.repeating = impl_->active(index);
    live.synced = live.repeating && impl_->ticks.synced(impl_->clock.now());
    return live;
}

void Engine::setOctave(const model::ControlId& control, int shift) {
    const auto index = impl_->find(control);
    if (index == kNoControl || impl_->controls[index].behavior == nullptr) {
        return;
    }
    impl_->shiftOctave(index, shift, impl_->clock.now());
    impl_->arpUpdate(index, impl_->clock.now());
}

void Engine::seedArp(std::uint32_t seed) { impl_->arpRng.seed(seed); }

void Engine::setPosition(const model::ControlId& control, std::string_view channel,
                         double position) {
    const auto* surface = impl_->compiled();
    if (surface == nullptr) {
        return;
    }
    if (const auto index = surface->channelOf(control, channel)) {
        impl_->values->set(*index, position, ValueOrigin::preset());
    }
}

void Engine::recall(std::span<const model::PresetEntry> values) {
    const auto* surface = impl_->compiled();
    if (surface == nullptr) {
        return;
    }
    const auto cause = impl_->clock.now();
    for (const auto& entry : values) {
        const auto owner = impl_->find(entry.control);
        for (const auto& [name, position] : entry.values) {
            // ponytail: O(entries x channels) per call (the morph calls it per frame); resolve the
            // indices once per scene pair or index control -> channel at publish when it shows.
            const auto index = surface->channelOf(entry.control, name);
            if (!index || owner == kNoControl || impl_->values->touched(*index) ||
                !impl_->inScene(*index)) {
                continue;
            }
            const auto kind = surface->channels[*index].kind;
            double v = position;
            if (kind == registry::ChannelKind::binary) {
                v = v > 0 ? 1 : 0;  // as applyIncoming
            } else if (kind != registry::ChannelKind::continuous) {
                continue;  // gate and note channels hold no scene value
            } else if (const auto* b = impl_->controls[owner].behavior; b != nullptr) {
                v = b->quantize(impl_->context(owner, 0), v);
            }
            const double previous = impl_->values->value(*index);
            impl_->values->set(*index, v, ValueOrigin::preset());
            impl_->runOutgoing(*index, previous, impl_->values->value(*index), cause);
        }
    }
}

std::vector<model::PresetEntry> Engine::snapshot() const {
    std::vector<model::PresetEntry> out;
    const auto* surface = impl_->compiled();
    if (surface == nullptr) {
        return out;
    }
    for (std::size_t i = 0; i < surface->channels.size(); ++i) {
        const auto& info = surface->channels[i];
        if (info.kind != registry::ChannelKind::continuous) {
            continue;
        }
        if (!impl_->inScene(i)) {
            continue;
        }
        if (out.empty() || out.back().control != info.control) {
            out.push_back({info.control, {}});
        }
        out.back().values.emplace_back(info.channel, impl_->values->value(i));
    }
    return out;
}

void Engine::wheel(const model::ControlId& control, const WheelEvent& event) {
    impl_->wheel(control, event);
}

void Engine::resetSentState() { impl_->resetSentState(); }

void Engine::setTempo(int bpm) {
    impl_->ticks.setBpm(std::clamp(bpm, 20, 300), impl_->clock.now());
}

}  // namespace ms::control_engine
