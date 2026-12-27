#pragma once

#include "ms/control_engine/InputEvents.h"
#include "ms/foundation/Geometry.h"
#include "ms/foundation/TimePoint.h"
#include "ms/model/Project.h"
#include "ms/registry/ControlTypeRegistry.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace ms::control_engine {

// What the Engine tells a behaviour about the control it is operating.
struct BehaviorContext {
    const registry::ControlTypeDefinition& type;
    const model::Control& control;
    std::array<double, 2> positions{};  // current positions 0-1, by channel declaration order
    std::size_t otherPointers = 0;      // pointers holding the control besides this one
    std::array<double, 2> defaults{};   // default positions, by channel declaration order
    bool doubleTap = false;  // on a `down`: the second tap of a double-tap (UI_UX_SPEC.md §1.1)
    int octave = 0;          // noteEvents: the control's octave or bank shift (runtime state)
    std::uint8_t rate = 0;   // padGrid: the current repeat rate index (runtime state)
};

// Per-pointer state, owned by the Engine from `down` to `up` or `cancel`.
struct PointerState {
    foundation::Point last;  // position of the previous event
    // Free for the behaviour, set at `down` (fine adjustment, reset).
    foundation::Point start;
    foundation::TimePoint downTime;
    bool decided = false;  // the touch has left the fine-hold radius
    bool fine = false;     // fine adjustment for the rest of the gesture (UX-CTL-04)
    bool ignore = false;   // the rest of the gesture does nothing (after a reset)
    int key = -1;          // noteEvents: the key (unshifted note) this pointer holds; -1 none
    double raw = 0;       // knob, fader with steps: the unquantized position during a relative drag
    bool hasRaw = false;  // `raw` is set
    bool strip = false;   // padGrid: this pointer rests on the rate strip (momentary repeat)
};

// How an input event should feel under the finger (haptics), ordered by strength. The Engine
// returns the strongest of an event from `Engine::pointer`; inbound MIDI and repeat never feel.
enum class Feel : std::uint8_t { none, step, press, toggle };

// A behaviour's answer: new positions by channel, and the trigger pulse.
struct BehaviorOutput {
    std::array<std::optional<double>, 2> positions;
    bool pulse = false;     // start the automatic 0 (MIDI_SPEC.md §8.2); an active one ends first
    bool endPulse = false;  // an active pulse applies its 0 now
    // noteEvents (MIDI_SPEC.md §8.3): this pointer now holds key `note` (unshifted; the note it
    // held is released first), or releases the note it holds; `octave`: the new octave shift.
    std::optional<std::uint8_t> note;
    bool noteRelease = false;
    std::optional<int> octave;
    bool toggleHold = false;           // keyboard: the HOLD cell was pressed (MIDI_SPEC.md §8.3)
    bool toggleArp = false;            // keyboard: the ARP cell was pressed (MIDI_SPEC.md §8.3)
    bool toggleRepeat = false;         // padGrid: the REPEAT cell was pressed
    std::optional<std::uint8_t> rate;  // padGrid: select this rate (index into kRepeatRates)
    bool stripDown = false;  // padGrid: a touch went down on the rate strip (momentary repeat)
    Feel feel = Feel::none;  // button, pad or key press, toggle, octave/HOLD/RPT/rate step
};

// Gestures → value changes and events, one implementation per control type (ARCHITECTURE.md §7.4).
// Internal to WP-05 (control_engine and controls); nobody else implements it. Stateless:
// per-pointer state lives in PointerState. Thread: main. The defaults do nothing.
class ControlBehavior {
public:
    ControlBehavior() = default;
    ControlBehavior(const ControlBehavior&) = delete;
    ControlBehavior& operator=(const ControlBehavior&) = delete;
    ControlBehavior(ControlBehavior&&) = delete;
    ControlBehavior& operator=(ControlBehavior&&) = delete;
    virtual ~ControlBehavior() = default;

    // false: touches that begin while the control is held are ignored (UX-TOUCH-05).
    [[nodiscard]] virtual bool multiTouch() const { return false; }
    // down, move and up.
    [[nodiscard]] virtual BehaviorOutput onPointer(const PointerEvent& /*event*/,
                                                   const BehaviorContext& /*context*/,
                                                   PointerState& /*state*/) const {
        return {};
    }
    [[nodiscard]] virtual BehaviorOutput onCancel(const BehaviorContext& /*context*/,
                                                  PointerState& /*state*/) const {
        return {};
    }
    // noteEvents: the notes one shift step moves the control by (octave 12, a drum bank 16).
    [[nodiscard]] virtual int shiftStep() const { return 12; }
    // noteEvents: `shift` limited to the shifts the control allows; 0 when it has no octave shift.
    [[nodiscard]] virtual int clampOctave(const BehaviorContext& /*context*/, int /*shift*/) const {
        return 0;
    }
    // Scene recall: `position` as a gesture leaves it (a stepped knob or fader snaps to a step).
    [[nodiscard]] virtual double quantize(const BehaviorContext& /*context*/,
                                          double position) const {
        return position;
    }
    // Wheel or trackpad scroll (UX-CTL-07); no pointer state, no touched flag.
    [[nodiscard]] virtual BehaviorOutput onWheel(const WheelEvent& /*event*/,
                                                 const BehaviorContext& /*context*/) const {
        return {};
    }
};

}  // namespace ms::control_engine
