#include "NoteControls.h"

#include "ms/control_engine/ControlBehavior.h"
#include "ms/control_engine/Repeat.h"
#include "ms/controls/NoteGeometry.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace ms::controls {

namespace {

using control_engine::BehaviorContext;
using control_engine::BehaviorOutput;
using control_engine::ControlBehavior;
using control_engine::Feel;
using control_engine::PointerEvent;
using control_engine::PointerPhase;
using control_engine::PointerState;
using registry::ChannelKind;
using registry::PropertyDescriptor;
using registry::PropertyType;

constexpr std::int64_t kLowNote = 60;  // one octave C3-C4 (owner, fast track)
constexpr std::int64_t kHighNote = 72;
constexpr std::int64_t kBaseNote = 36;  // C1, General MIDI kick
constexpr int kPads = kPadColumns * kPadRows;

PropertyDescriptor integer(std::string key, std::string label, std::int64_t def, double max) {
    PropertyDescriptor d;
    d.key = std::move(key);
    d.label = std::move(label);
    d.type = PropertyType::integer;
    d.defaultValue = def;
    d.min = 0;
    d.max = max;
    return d;
}

int note(const BehaviorContext& ctx, std::string_view key) {
    return static_cast<int>(registry::effectiveNumber(ctx.type, ctx.control.props, key));
}

// The bag's integer, else `fallback` (the descriptor default); validation runs before.
int propInt(const model::Control& c, std::string_view key, std::int64_t fallback) {
    if (const auto* v = c.props.find(key)) {
        if (const auto* i = std::get_if<std::int64_t>(v)) {
            return static_cast<int>(*i);
        }
        if (const auto* d = std::get_if<double>(v)) {
            return static_cast<int>(*d);
        }
    }
    return static_cast<int>(fallback);
}

// DATA_MODEL.md §4.8: both ends white keys, highNote above lowNote.
void keyboardConstraints(const model::Control& c, const std::string& path,
                         std::vector<foundation::ValidationIssue>& out) {
    const int low = propInt(c, "lowNote", kLowNote);
    const int high = propInt(c, "highNote", kHighNote);
    const auto error = [&](const char* key, const char* message) {
        out.push_back({foundation::IssueSeverity::error, "E_PROP_CONSTRAINT",
                       path + "/props/" + key, message});
    };
    if (!isWhiteKey(low)) {
        error("lowNote", "the lowest key must be a white key");
    }
    if (!isWhiteKey(high)) {
        error("highNote", "the highest key must be a white key");
    }
    if (high <= low) {
        error("highNote", "the highest key must be above the lowest");
    }
}

// Arpeggiator props (MIDI_SPEC.md §8.3); the Engine reads them at every step.
PropertyDescriptor arpChoice(std::string key, std::string label, std::string def,
                             std::vector<std::string> allowed,
                             std::vector<std::string> labels = {}) {
    PropertyDescriptor d;
    d.key = std::move(key);
    d.label = std::move(label);
    d.type = PropertyType::enumeration;
    d.defaultValue = std::move(def);
    d.allowedValues = std::move(allowed);
    d.allowedLabels = std::move(labels);
    return d;
}
PropertyDescriptor arpRange(std::string key, std::string label, std::int64_t def, double min,
                            double max) {
    auto d = integer(std::move(key), std::move(label), def, max);
    d.min = min;
    return d;
}
std::vector<std::string> rateLabels() {
    std::vector<std::string> out;
    for (const auto& r : control_engine::kRepeatRates) {
        out.emplace_back(r.label);
    }
    return out;
}

registry::ControlTypeDefinition keyboardType() {
    return {"keyboard",
            "Keyboard",
            {{"notes", ChannelKind::noteEvents}},
            {integer("lowNote", "Low note", kLowNote, 127),
             integer("highNote", "High note", kHighNote, 127),
             arpChoice("arpMode", "Arp mode", "up", {"up", "down", "upDown", "asPlayed", "random"},
                       {"Up", "Down", "Up-Down", "As played", "Random"}),
             arpChoice("arpRate", "Arp rate", "1/16", rateLabels()),
             arpRange("arpOctaves", "Arp octaves", 1, 1, 4),
             arpRange("arpGate", "Arp gate", 50, 10, 100)},
            {"color"},
            {384, 200},
            {332, 120},
            true,
            false,
            &keyboardConstraints};
}

registry::ControlTypeDefinition padGridType() {
    // A pad stays at least 44 pt: (224 - the 32 pt bank row) / 4 = 48 high, (232 - the 56 pt
    // repeat strip) / 4 = 44 wide.
    return {"padGrid",
            "Drum grid 4\u00D7"
            "4",
            {{"notes", ChannelKind::noteEvents}},
            {integer("baseNote", "Base note", kBaseNote, 127 - kPads + 1)},
            {"color"},
            {272, 272},
            {232, 224},
            true,
            false};
}

BehaviorOutput press(PointerState& st, int key) {
    st.key = key;
    BehaviorOutput out;
    out.note = static_cast<std::uint8_t>(key);
    out.feel = Feel::press;
    return out;
}

BehaviorOutput release(const PointerState& st) {
    BehaviorOutput out;
    out.noteRelease = st.key >= 0;
    return out;
}

// UI_UX_SPEC.md §7.8 and the owner's octave buttons: every touch plays the key under it and slides
// to the key it moves onto (glissando); outside the keys it keeps its key. − and + shift by 12.
class KeyboardBehavior final : public ControlBehavior {
public:
    [[nodiscard]] bool multiTouch() const override { return true; }

    BehaviorOutput onPointer(const PointerEvent& ev, const BehaviorContext& ctx,
                             PointerState& st) const override {
        if (ev.phase == PointerPhase::up) {
            return st.ignore ? BehaviorOutput{} : release(st);
        }
        if (st.ignore) {
            return {};
        }
        const auto layout = keyboardLayout(ev.controlSize);
        if (ev.phase == PointerPhase::down) {
            const int step = layout.octaveDown.contains(ev.position) ? -1
                             : layout.octaveUp.contains(ev.position) ? 1
                                                                     : 0;
            if (layout.more.contains(ev.position)) {
                st.ignore = true;  // the view opens the arpeggiator panel (PerformanceSurfaceModel)
                return {};
            }
            if (layout.hold.contains(ev.position) || layout.arp.contains(ev.position)) {
                st.ignore = true;
                BehaviorOutput out;
                out.toggleHold = layout.hold.contains(ev.position);
                out.toggleArp = !out.toggleHold;
                out.feel = Feel::step;
                return out;
            }
            const auto key =
                keyAt(layout.keys, note(ctx, "lowNote"), note(ctx, "highNote"), ev.position);
            if (step != 0 || !key) {
                st.ignore = true;  // a button press, or the readout: no key for this touch
                BehaviorOutput out;
                if (step != 0) {
                    out.octave = clampOctave(ctx, ctx.octave + step);
                    out.feel = *out.octave != ctx.octave ? Feel::step : Feel::none;
                }
                return out;
            }
            return press(st, *key);
        }
        const auto key =
            keyAt(layout.keys, note(ctx, "lowNote"), note(ctx, "highNote"), ev.position);
        if (key && *key != st.key) {
            return press(st, *key);
        }
        return {};
    }

    BehaviorOutput onCancel(const BehaviorContext& /*ctx*/, PointerState& st) const override {
        return st.ignore ? BehaviorOutput{} : release(st);
    }

    // Every key stays within 0-127.
    [[nodiscard]] int clampOctave(const BehaviorContext& ctx, int shift) const override {
        const int low = note(ctx, "lowNote");
        const int high = note(ctx, "highNote");
        const int lowest = -(low / 12);
        const int highest = (127 - high) / 12;
        return std::clamp(shift, std::min(lowest, 0), std::max(highest, 0));
    }
};

// Each pad independent: note on at down, note off at up; a touch stays on its pad. The row on top
// shifts the grid by one bank of 16 notes.
class PadGridBehavior final : public ControlBehavior {
public:
    [[nodiscard]] bool multiTouch() const override { return true; }
    [[nodiscard]] int shiftStep() const override { return kPads; }

    BehaviorOutput onPointer(const PointerEvent& ev, const BehaviorContext& ctx,
                             PointerState& st) const override {
        if (st.strip) {  // a finger on the rate strip slides between the rates
            BehaviorOutput out;
            const auto layout = padGridLayout(ev.controlSize);
            if (ev.phase != PointerPhase::up && ev.position.x >= layout.rates.x &&
                ev.position.x < layout.rates.right()) {  // sideways out of the strip: last rate
                const int rate = rateAt(ev.controlSize, ev.position.y);
                if (rate != ctx.rate) {
                    out.rate = static_cast<std::uint8_t>(rate);
                    out.feel = Feel::step;
                }
            }
            return out;
        }
        if (ev.phase == PointerPhase::up) {
            return st.ignore ? BehaviorOutput{} : release(st);
        }
        if (st.ignore || ev.phase != PointerPhase::down) {
            return {};
        }
        const auto layout = padGridLayout(ev.controlSize);
        if (layout.rates.contains(ev.position)) {
            st.strip = true;  // its own pointer: slides the rate, repeats while it rests here
            BehaviorOutput out;
            out.stripDown = true;
            out.rate = static_cast<std::uint8_t>(rateAt(ev.controlSize, ev.position.y));
            out.feel = Feel::step;
            return out;
        }
        const int step = layout.octaveDown.contains(ev.position) ? -1
                         : layout.octaveUp.contains(ev.position) ? 1
                                                                 : 0;
        if (step != 0 || !layout.keys.contains(ev.position)) {
            st.ignore = true;  // a button press, or the readout: no pad for this touch
            BehaviorOutput out;
            out.toggleRepeat = layout.repeat.contains(ev.position);
            if (out.toggleRepeat) {
                out.feel = Feel::step;
            }
            if (step != 0) {
                out.octave = clampOctave(ctx, ctx.octave + step);
                out.feel = *out.octave != ctx.octave ? Feel::step : Feel::none;
            }
            return out;
        }
        return press(st, note(ctx, "baseNote") + padAt(ev.controlSize, ev.position));
    }

    BehaviorOutput onCancel(const BehaviorContext& /*ctx*/, PointerState& st) const override {
        return st.ignore ? BehaviorOutput{} : release(st);
    }

    // Every pad stays within 0-127.
    [[nodiscard]] int clampOctave(const BehaviorContext& ctx, int shift) const override {
        const int base = note(ctx, "baseNote");
        const int lowest = -(base / kPads);
        const int highest = (127 - (kPads - 1) - base) / kPads;
        return std::clamp(shift, std::min(lowest, 0), std::max(highest, 0));
    }
};

template <class Behavior>
void add(registry::ControlTypeRegistry& types, control_engine::BehaviorRegistry& behaviors,
         registry::ControlTypeDefinition definition) {
    behaviors.add(definition.id, std::make_unique<Behavior>());
    (void)types.add(std::move(definition));
}

}  // namespace

void registerNoteControls(registry::ControlTypeRegistry& types,
                          control_engine::BehaviorRegistry& behaviors) {
    add<KeyboardBehavior>(types, behaviors, keyboardType());
    add<PadGridBehavior>(types, behaviors, padGridType());
}

}  // namespace ms::controls
