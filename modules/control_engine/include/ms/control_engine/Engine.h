#pragma once

#include "ms/control_engine/BehaviorRegistry.h"
#include "ms/control_engine/InputEvents.h"
#include "ms/control_engine/MidiEventSink.h"
#include "ms/control_engine/Repeat.h"
#include "ms/foundation/Clock.h"
#include "ms/foundation/TimePoint.h"
#include "ms/mapping/CompiledSurface.h"
#include "ms/midi/MidiEvent.h"
#include "ms/model/Project.h"
#include "ms/registry/ControlTypeRegistry.h"

#include <array>
#include <bitset>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace ms::control_engine {

// No operator==: midi::MidiEvent has none.
struct InboundEvent {
    midi::MidiEvent event;
    model::LogicalPortId port;
};

struct EngineSnapshot {
    std::shared_ptr<const model::Project> project;
    std::shared_ptr<const mapping::CompiledSurface> compiled;
    friend bool operator==(const EngineSnapshot&, const EngineSnapshot&) = default;
};

// What the UI reads of one control once per frame. Positions 0-1 by channel declaration order.
struct ControlLive {
    std::array<double, 2> positions{};
    std::uint8_t channelCount = 0;
    bool touched = false;                              // any pointer holds the control
    std::optional<foundation::TimePoint> lastInbound;  // last applied inbound value (feedback tick)
    std::bitset<128>
        notes;          // noteEvents: sounding notes, held by a pointer, latched or lit by inbound
    int octave = 0;     // noteEvents: octave shift
    bool hold = false;  // keyboard: HOLD latch on (session state)
    bool arp = false;   // keyboard: arpeggiator on (session state)
    bool repeat = false;                     // padGrid: beat repeat latched on (session state)
    bool repeating = false;                  // padGrid: repeat latched or a finger on the strip
    std::uint8_t rate = kDefaultRepeatRate;  // padGrid: index into kRepeatRates
    bool synced = false;                     // padGrid: the repeat grid follows a MIDI clock
    friend bool operator==(const ControlLive&, const ControlLive&) = default;
};

struct FrameChanges {
    std::vector<model::ControlId> changed;  // controls whose value changed since the last pull
    friend bool operator==(const FrameChanges&, const FrameChanges&) = default;
};

// Gesture → value → outgoing MIDI, inbound MIDI → value (WP-05). Fast track: everything on main,
// inbound applied once per frame (DEP §8(b)). Every operation: Thread: main.
class Engine {
public:
    // The references outlive the Engine.
    Engine(MidiEventSink& sink, const BehaviorRegistry& behaviors,
           const registry::ControlTypeRegistry& types, const foundation::Clock& clock);
    ~Engine();
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;
    Engine(Engine&&) = delete;
    Engine& operator=(Engine&&) = delete;

    // Keeps values by (control, channel); new channels start at their default.
    void publish(EngineSnapshot snapshot);
    // `event` is control-local (InputEvents.h). An unknown control is ignored.
    // Returns the strongest Feel of the event (haptics); a continuous channel moved by the
    // pointer adds `step` at its default and at its end stops.
    Feel pointer(const model::ControlId& control, const PointerEvent& event);
    // Releases every pointer: momentary off, note off.
    void cancelAllPointers();
    // Match table, touch priority, inverse pipeline; sends nothing back.
    void applyIncoming(const InboundEvent& event);
    // Once per frame: trigger pulses, then drains the changed controls.
    [[nodiscard]] FrameChanges pullFrame();
    // Default ControlLive for an unknown control.
    [[nodiscard]] ControlLive live(const model::ControlId& control) const;
    // Origin preset; sends nothing. An unknown control or channel is ignored.
    void setPosition(const model::ControlId& control, std::string_view channel, double position);
    // Scene recall (MIDI_SPEC FB-12): origin preset, sent through the out bindings like a gesture
    // (dedup by lastRaw). A touched channel is neither written nor sent; unknown ids are ignored.
    void recall(std::span<const model::PresetEntry> values);
    // Current values of every continuous channel, in the shape of Preset::values.
    // ponytail: continuous only; persistent toggle buttons (DATA_MODEL §8) are left out.
    [[nodiscard]] std::vector<model::PresetEntry> snapshot() const;
    // Wheel or trackpad scroll (UX-CTL-07, R2-02); `event` is control-local. Sets no touched flag;
    // sends like a gesture. An unknown control is ignored.
    void wheel(const model::ControlId& control, const WheelEvent& event);
    // noteEvents: sets the octave shift (clamped by the behaviour); held notes get note off first.
    // Sends nothing else. An unknown control is ignored.
    void setOctave(const model::ControlId& control, int shift);
    // Forgets the last sent value (lastRaw) of every binding: the next value of each is sent even
    // when equal (MIDI_SPEC §9.2, reconnect).
    void resetSentState();
    // Seeds the arpeggiator's random mode (tests); random_device otherwise.
    void seedArp(std::uint32_t seed);
    // Beat repeat tempo without a MIDI clock, clamped to 20-300 (default 120). Rebases the grid.
    void setTempo(int bpm);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ms::control_engine
