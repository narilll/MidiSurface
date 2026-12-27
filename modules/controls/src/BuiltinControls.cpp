#include "ms/controls/BuiltinControls.h"

#include "NoteControls.h"

#include "ms/control_engine/ControlBehavior.h"
#include "ms/controls/SceneGeometry.h"
#include "ms/controls/StepLabels.h"
#include "ms/foundation/Numeric.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace ms::controls {

namespace {

using control_engine::BehaviorContext;
using control_engine::BehaviorOutput;
using control_engine::ControlBehavior;
using control_engine::Feel;
using control_engine::PointerEvent;
using control_engine::PointerKind;
using control_engine::PointerPhase;
using control_engine::PointerState;
using control_engine::WheelEvent;
using registry::ChannelKind;
using registry::PropertyDescriptor;
using registry::PropertyType;

constexpr double kKnobDragDistance = 200;            // UI_UX_SPEC.md §1.1, pt
constexpr double kKnobSweep = 270;                   // component.knob.sweepDegrees
constexpr double kKnobDeadRadius = 8;                // UI_UX_SPEC.md §7.2, pt
constexpr double kLabelRow = 18;                     // component.control.labelRowHeight, pt
constexpr double kKnobValueRow = 16;                 // component.knob.valueRowHeight, pt
constexpr double kWheelStep = 0.01;                  // UI_UX_SPEC.md §1.1, of range per wheel line
constexpr double kFineFactor = 0.1;                  // UI_UX_SPEC.md §1.1
constexpr std::chrono::milliseconds kFineHold{500};  // UI_UX_SPEC.md §1.1
constexpr double kFineSlop = 4;                      // kFineHold movement limit, pt

// ---- descriptors (DATA_MODEL.md §4) ----

PropertyDescriptor descriptor(std::string key, std::string label, PropertyType type,
                              model::PropertyValue def) {
    PropertyDescriptor d;
    d.key = std::move(key);
    d.label = std::move(label);
    d.type = type;
    d.defaultValue = std::move(def);
    return d;
}
PropertyDescriptor text(std::string key, std::string label, std::string def, std::size_t maxLen) {
    auto d = descriptor(std::move(key), std::move(label), PropertyType::string, std::move(def));
    d.maxLength = maxLen;
    return d;
}
PropertyDescriptor number(std::string key, std::string label, double def, double min, double max) {
    auto d = descriptor(std::move(key), std::move(label), PropertyType::number, def);
    d.min = min;
    d.max = max;
    return d;
}
PropertyDescriptor integer(std::string key, std::string label, std::int64_t def, double min,
                           double max) {
    auto d = descriptor(std::move(key), std::move(label), PropertyType::integer, def);
    d.min = min;
    d.max = max;
    return d;
}
PropertyDescriptor boolean(std::string key, std::string label) {
    return descriptor(std::move(key), std::move(label), PropertyType::boolean, false);
}
PropertyDescriptor doubleTapReset(bool def) {
    return descriptor("doubleTapReset", "Double-tap to reset", PropertyType::boolean, def);
}
PropertyDescriptor springReturn() {
    return descriptor("springReturn", "Return on release", PropertyType::boolean, false);
}
PropertyDescriptor choice(std::string key, std::string label, std::string def,
                          std::vector<std::string> allowed, std::vector<std::string> labels = {}) {
    auto d =
        descriptor(std::move(key), std::move(label), PropertyType::enumeration, std::move(def));
    d.allowedValues = std::move(allowed);
    d.allowedLabels = std::move(labels);
    return d;
}

constexpr double kDisplayLimit = 1'000'000;

PropertyDescriptor label() { return text("label", "Label", "", 64); }
PropertyDescriptor displayMin(const std::string& key = "displayMin") {
    return number(key, "Display min", 0, -kDisplayLimit, kDisplayLimit);
}
PropertyDescriptor displayMax(const std::string& key = "displayMax") {
    return number(key, "Display max", 127, -kDisplayLimit, kDisplayLimit);
}
PropertyDescriptor decimals() { return integer("decimals", "Decimals", 0, 0, 4); }
PropertyDescriptor unit() { return text("unit", "Unit", "", 8); }
PropertyDescriptor defaultValue(const std::string& key = "defaultValue", double def = 0) {
    return number(key, "Default value", def, 0, 1);
}
PropertyDescriptor sensitivity() { return number("sensitivity", "Sensitivity", 1, 0.1, 10); }
PropertyDescriptor touchMode(const std::string& def) {
    return choice("touchMode", "Touch mode", def, {"absolute", "relative"},
                  {"Absolute", "Relative"});
}
// Value scale (DATA_MODEL.md §4): how a knob or fader shows its value; `custom` is displayMin..Max.
PropertyDescriptor scale() {
    return choice("scale", "Scale", "custom",
                  {"custom", "percent", "liveVolume", "liveSend", "pan", "hz", "ms", "semitones",
                   "note", "steps"},
                  {"Custom", "Percent", "dB (Live volume)", "dB (Live send)", "Pan", "Hz (log)",
                   "Time (log)", "Semitones", "Note name", "Steps"});
}
PropertyDescriptor stepLabels() { return text("stepLabels", "Step labels", "", 256); }

registry::ControlTypeDefinition knobType() {
    return {"knob",
            "Knob",
            {{"value", ChannelKind::continuous}},
            {label(), displayMin(), displayMax(), decimals(), unit(), scale(), stepLabels(),
             defaultValue(), sensitivity(), touchMode("relative"), boolean("invert", "Invert"),
             doubleTapReset(true), springReturn()},
            {"color", "showValue", "font", "fillOrigin"},
            {88, 106},
            {56, 74},
            true,
            false};
}
registry::ControlTypeDefinition faderType() {
    return {"fader",
            "Fader",
            {{"value", ChannelKind::continuous}},
            {label(),
             choice("orientation", "Orientation", "vertical", {"vertical", "horizontal"},
                    {"Vertical", "Horizontal"}),
             displayMin(), displayMax(), decimals(), unit(), scale(), stepLabels(), defaultValue(),
             sensitivity(), touchMode("absolute"), boolean("invert", "Invert"),
             doubleTapReset(false), springReturn()},
            {"color", "showValue", "font", "fillOrigin"},
            {64, 240},
            {44, 44},
            true,
            false};
}
registry::ControlTypeDefinition buttonType() {
    return {"button",
            "Button",
            {{"value", ChannelKind::binary}},
            {label(),
             choice("behavior", "Behaviour", "momentary", {"momentary", "toggle", "trigger"},
                    {"Momentary", "Toggle", "Trigger"}),
             integer("defaultValue", "Default value", 0, 0, 1)},
            {"color", "font"},
            {88, 56},
            {44, 44},
            true,
            false};
}
registry::ControlTypeDefinition xyPadType() {
    return {"xyPad",
            "XY pad",
            {{"x", ChannelKind::continuous}, {"y", ChannelKind::continuous}},
            {label(), displayMin("displayMinX"), displayMax("displayMaxX"),
             displayMin("displayMinY"), displayMax("displayMaxY"), decimals(), unit(),
             defaultValue("defaultX", 0.5), defaultValue("defaultY", 0.5), sensitivity(),
             touchMode("absolute"), boolean("invertX", "Invert X"), boolean("invertY", "Invert Y"),
             doubleTapReset(true), springReturn()},
            {"color", "showValue", "font"},
            {240, 258},
            {120, 138},
            true,
            false};
}
registry::ControlTypeDefinition drumPadType() {
    return {"drumPad",
            "Drum pad",
            {{"value", ChannelKind::gate}},
            {label()},
            {"color", "showValue", "font"},
            {96, 96},
            {56, 56},
            true,
            false};
}
// sceneA, sceneB and selected: empty or a preset id (the id pattern of the schema, at most 32
// characters).
void sceneMorphConstraints(const model::Control& control, const std::string& path,
                           std::vector<foundation::ValidationIssue>& out) {
    for (const char* key : {"sceneA", "sceneB", "selected"}) {
        const auto* v = control.props.find(key);
        const auto* s = v != nullptr ? std::get_if<std::string>(v) : nullptr;
        if (s != nullptr && !std::all_of(s->begin(), s->end(), [](char c) {
                return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_' || c == '-';
            })) {
            out.push_back({foundation::IssueSeverity::error, "E_PATTERN", path + "/props/" + key,
                           "a preset id or empty"});
        }
    }
}
registry::ControlTypeDefinition sceneMorphType() {
    auto sceneA = text("sceneA", "Scene A", "preset-1", 32);
    auto sceneB = text("sceneB", "Scene B", "preset-2", 32);
    auto selected = text("selected", "Selected scene", "", 32);
    sceneA.hidden = sceneB.hidden = selected.hidden = true;  // set by taps, not in the inspector
    return {"sceneMorph",
            "Scene morph",
            {{"crossfader", ChannelKind::continuous, false}},
            {integer("slots", "Slots", 8, 2, 16), std::move(sceneA), std::move(sceneB),
             std::move(selected)},
            {"color", "font"},
            {360, 120},
            {220, 100},
            true,
            false,
            &sceneMorphConstraints};
}
registry::ControlTypeDefinition labelType() {
    return {"label",
            "Label",
            {},
            {text("text", "Text", "Label", 1000)},
            {"color", "font", "align"},
            {120, 24},
            {24, 16},
            false,
            false};
}
registry::ControlTypeDefinition groupType() {
    return {"group",    "Group",  {},    {label()}, {"font", "variant"},
            {320, 240}, {64, 64}, false, true};
}

// ---- behaviours (UI_UX_SPEC.md §7) ----

std::string prop(const BehaviorContext& ctx, std::string_view key) {
    return registry::effectiveString(ctx.type, ctx.control.props, key);
}
double sens(const BehaviorContext& ctx) {
    return registry::effectiveNumber(ctx.type, ctx.control.props, "sensitivity");
}

// Pointer geometry in double.
struct Geometry {
    double x, y, dx, dy, width, height;  // position, movement since the last event, frame size
};
Geometry geometry(const PointerEvent& ev, const PointerState& st) {
    const auto d = [](float f) { return static_cast<double>(f); };
    return {d(ev.position.x),
            d(ev.position.y),
            d(ev.position.x) - d(st.last.x),
            d(ev.position.y) - d(st.last.y),
            std::max(1.0, d(ev.controlSize.width)),
            std::max(1.0, d(ev.controlSize.height))};
}
// Height of the body above the label row; the row exists only with a label.
double bodyHeight(const BehaviorContext& ctx, const Geometry& g) {
    const double row = prop(ctx, "label").empty() ? 0 : kLabelRow;
    return std::max(1.0, g.height - row);
}

BehaviorOutput one(double p) {
    BehaviorOutput out;
    out.positions[0] = foundation::clamp01(p);
    return out;
}

// Scale `steps` (DATA_MODEL.md §4): the number of steps, 0 when the control is not stepped.
std::size_t stepCount(const BehaviorContext& ctx) {
    if (prop(ctx, "scale") != "steps") {
        return 0;
    }
    return parseStepLabels(prop(ctx, "stepLabels")).size();
}
double snap(double p, std::size_t n) {
    const auto last = static_cast<double>(n - 1);
    return std::round(foundation::clamp01(p) * last) / last;
}
// Every answer of a stepped knob or fader lands on a step (MIDI_SPEC.md §8.1).
BehaviorOutput stepped(const BehaviorContext& ctx, BehaviorOutput out) {
    if (const auto n = stepCount(ctx); n >= 2 && out.positions[0]) {
        out.positions[0] = snap(*out.positions[0], n);
    }
    return out;
}
// The start of a relative move: a stepped control keeps the unquantized position for the gesture,
// so that small moves add up to a step.
double relativeBase(const BehaviorContext& ctx, const PointerState& st) {
    return stepCount(ctx) >= 2 && st.hasRaw ? st.raw : ctx.positions[0];
}
BehaviorOutput relativeTo(const BehaviorContext& ctx, PointerState& st, double p) {
    if (stepCount(ctx) >= 2) {
        st.raw = foundation::clamp01(p);
        st.hasRaw = true;
    }
    return one(p);
}
// Factor of a relative movement (UX-CTL-04): Shift is fine; a touch that stays within kFineSlop
// for kFineHold before it moves is fine for the rest of the gesture.
double fineFactor(const PointerEvent& ev, PointerState& st) {
    if (ev.phase == PointerPhase::down) {
        st.start = ev.position;
        st.downTime = ev.timestamp;
        return 1;
    }
    if (ev.kind != PointerKind::mouse && !st.decided) {
        st.fine = ev.timestamp - st.downTime >= kFineHold;
        st.decided = std::hypot(static_cast<double>(ev.position.x - st.start.x),
                                static_cast<double>(ev.position.y - st.start.y)) > kFineSlop;
    }
    return ev.modifiers.shift || st.fine ? kFineFactor : 1;
}

// Reset to default (UX-CTL-08) on a `down` that is ⌥-click or, when `doubleTapReset` is on, a
// double-tap; the rest of that gesture does nothing.
std::optional<BehaviorOutput> reset(const PointerEvent& ev, const BehaviorContext& ctx,
                                    PointerState& st, std::size_t channels) {
    const bool onDoubleTap = registry::effectiveBool(ctx.type, ctx.control.props, "doubleTapReset");
    if (ev.phase != PointerPhase::down || !(ev.modifiers.alt || (onDoubleTap && ctx.doubleTap))) {
        return std::nullopt;
    }
    st.ignore = true;
    BehaviorOutput out;
    for (std::size_t c = 0; c < channels; ++c) {
        out.positions[c] = ctx.defaults[c];
    }
    return out;
}

// The end of a gesture (`up`, `cancel`): with `springReturn` on, every channel jumps to its
// default and the value is sent like any change. A reset gesture (`st.ignore`) has done its own.
BehaviorOutput springBack(const BehaviorContext& ctx, const PointerState& st,
                          std::size_t channels) {
    BehaviorOutput out;
    if (st.ignore || !registry::effectiveBool(ctx.type, ctx.control.props, "springReturn")) {
        return out;
    }
    for (std::size_t c = 0; c < channels; ++c) {
        out.positions[c] = ctx.defaults[c];
    }
    return out;
}

// Wheel change of p (UX-CTL-07): `delta` in lines, or in points when precise.
double wheelDelta(const WheelEvent& ev, double sensitivity, double delta) {
    const double fine = ev.modifiers.shift ? kFineFactor : 1;
    return delta * sensitivity * fine * (ev.precise ? 1 / kKnobDragDistance : kWheelStep);
}
// Up and right increase.
double wheelBoth(const WheelEvent& ev) {
    return static_cast<double>(ev.deltaX) - static_cast<double>(ev.deltaY);
}

// Wheel on a stepped control: one step per event, up and right increase.
BehaviorOutput wheelStep(const WheelEvent& ev, const BehaviorContext& ctx, std::size_t n) {
    const double d = wheelBoth(ev);
    if (d == 0) {
        return {};
    }
    const double now =
        std::round(foundation::clamp01(ctx.positions[0]) * static_cast<double>(n - 1));
    return one((now + (d > 0 ? 1 : -1)) / static_cast<double>(n - 1));
}

class KnobBehavior final : public ControlBehavior {
public:
    double quantize(const BehaviorContext& ctx, double position) const override {
        const auto n = stepCount(ctx);
        return n >= 2 ? snap(position, n) : position;
    }
    BehaviorOutput onPointer(const PointerEvent& ev, const BehaviorContext& ctx,
                             PointerState& st) const override {
        return stepped(ctx, pointer(ev, ctx, st));
    }
    BehaviorOutput onWheel(const WheelEvent& ev, const BehaviorContext& ctx) const override {
        if (const auto n = stepCount(ctx); n >= 2) {
            return wheelStep(ev, ctx, n);
        }
        return one(ctx.positions[0] + wheelDelta(ev, sens(ctx), wheelBoth(ev)));
    }
    BehaviorOutput onCancel(const BehaviorContext& ctx, PointerState& st) const override {
        return stepped(ctx, springBack(ctx, st, 1));
    }

private:
    static BehaviorOutput pointer(const PointerEvent& ev, const BehaviorContext& ctx,
                                  PointerState& st) {
        if (auto r = reset(ev, ctx, st, 1)) {
            return *r;
        }
        if (ev.phase == PointerPhase::up) {
            return springBack(ctx, st, 1);
        }
        if (st.ignore) {
            return {};
        }
        const auto g = geometry(ev, st);
        const double fine = fineFactor(ev, st);
        // The mouse always drags relatively (UI_UX_SPEC.md §7.2); Shift too (UX-CTL-04).
        if (ev.kind == PointerKind::mouse || ev.modifiers.shift ||
            prop(ctx, "touchMode") != "absolute") {
            if (ev.phase == PointerPhase::down) {
                return {};
            }
            return relativeTo(ctx, st,
                              relativeBase(ctx, st) +
                                  ((g.dx - g.dy) * sens(ctx) * fine / kKnobDragDistance));
        }
        // Absolute: the angle around the dial (DESIGN_SYSTEM §11.1: centred between the legend
        // row on top, present with a label, and the value row below), 0° at 12 o'clock, clockwise.
        const double top = g.height - bodyHeight(ctx, g);
        const double cx = g.width / 2;
        const double cy = top + (std::max(1.0, g.height - top - kKnobValueRow) / 2);
        if (std::hypot(g.x - cx, g.y - cy) < kKnobDeadRadius) {
            return {};
        }
        const double theta = std::atan2(g.x - cx, cy - g.y) * 180.0 / std::numbers::pi;
        const double p = (theta + (kKnobSweep / 2)) / kKnobSweep;
        if (ev.phase == PointerPhase::down) {
            return relativeTo(ctx, st, p);  // in the gap: the nearer end
        }
        // A stepped control compares with the unsnapped angle, else two steps never cross.
        const double prev = stepCount(ctx) >= 2 && st.hasRaw ? st.raw : ctx.positions[0];
        if (p < 0 || p > 1 || std::abs(p - prev) > 0.5) {
            return relativeTo(ctx, st, prev > 0.5 ? 1 : 0);  // never through the gap
        }
        return relativeTo(ctx, st, p);
    }
};

class FaderBehavior final : public ControlBehavior {
public:
    double quantize(const BehaviorContext& ctx, double position) const override {
        const auto n = stepCount(ctx);
        return n >= 2 ? snap(position, n) : position;
    }
    BehaviorOutput onPointer(const PointerEvent& ev, const BehaviorContext& ctx,
                             PointerState& st) const override {
        return stepped(ctx, pointer(ev, ctx, st, prop(ctx, "orientation") != "horizontal",
                                    prop(ctx, "touchMode") == "relative", sens(ctx)));
    }
    BehaviorOutput onWheel(const WheelEvent& ev, const BehaviorContext& ctx) const override {
        if (const auto n = stepCount(ctx); n >= 2) {
            return wheelStep(ev, ctx, n);
        }
        return one(ctx.positions[0] + wheelDelta(ev, sens(ctx), wheelBoth(ev)));
    }
    BehaviorOutput onCancel(const BehaviorContext& ctx, PointerState& st) const override {
        return stepped(ctx, springBack(ctx, st, 1));
    }

    // The drag of a fader; SceneMorphBehavior reuses it for its crossfader.
    static BehaviorOutput pointer(const PointerEvent& ev, const BehaviorContext& ctx,
                                  PointerState& st, bool vertical, bool relative,
                                  double sensitivity) {
        if (auto r = reset(ev, ctx, st, 1)) {
            return *r;
        }
        if (ev.phase == PointerPhase::up) {
            return springBack(ctx, st, 1);
        }
        if (st.ignore) {
            return {};
        }
        const auto g = geometry(ev, st);
        const double fine = fineFactor(ev, st);
        const double length = vertical ? g.height : g.width;  // track = frame length
        if (ev.modifiers.shift || relative) {
            if (ev.phase == PointerPhase::down) {
                return {};
            }
            const double along = vertical ? -g.dy : g.dx;
            return relativeTo(ctx, st,
                              relativeBase(ctx, st) + (along * sensitivity * fine / length));
        }
        return one(vertical ? 1.0 - (g.y / length) : g.x / length);
    }
};

// The crossfader: the track of the bottom row is an absolute horizontal fader; a gesture that
// starts anywhere else (the slot row) does nothing here, the UI routes slot taps to the facade.
class SceneMorphBehavior final : public ControlBehavior {
public:
    BehaviorOutput onPointer(const PointerEvent& ev, const BehaviorContext& ctx,
                             PointerState& st) const override {
        const auto layout = sceneMorphLayout(ev.controlSize);
        const auto track = layout.crossfader;  // the travel of the thumb
        if (ev.phase == PointerPhase::down && !layout.track.contains(ev.position)) {
            st.ignore = true;
        }
        if (st.ignore) {
            return {};
        }
        // The fader works in its own frame: the track. st.last is in control coordinates.
        PointerEvent local = ev;
        local.position = {ev.position.x - track.x, ev.position.y - track.y};
        local.controlSize = {track.width, track.height};
        st.last = {st.last.x - track.x, st.last.y - track.y};
        const auto out = FaderBehavior::pointer(local, ctx, st, false, false, 1.0);
        st.last = {st.last.x + track.x, st.last.y + track.y};
        return out;
    }
    BehaviorOutput onWheel(const WheelEvent& ev, const BehaviorContext& ctx) const override {
        return one(ctx.positions[0] + wheelDelta(ev, 1.0, wheelBoth(ev)));
    }
};

class XyPadBehavior final : public ControlBehavior {
public:
    BehaviorOutput onPointer(const PointerEvent& ev, const BehaviorContext& ctx,
                             PointerState& st) const override {
        if (auto r = reset(ev, ctx, st, 2)) {
            return *r;
        }
        if (ev.phase == PointerPhase::up) {
            return springBack(ctx, st, 2);
        }
        if (st.ignore) {
            return {};
        }
        const auto g = geometry(ev, st);
        const double fine = fineFactor(ev, st);
        const double h = bodyHeight(ctx, g);  // the field: frame minus the label row
        BehaviorOutput out;
        if (ev.modifiers.shift || prop(ctx, "touchMode") == "relative") {
            if (ev.phase == PointerPhase::down) {
                return {};
            }
            const double s = sens(ctx) * fine;
            out.positions[0] = foundation::clamp01(ctx.positions[0] + (g.dx * s / g.width));
            out.positions[1] = foundation::clamp01(ctx.positions[1] - (g.dy * s / h));
            return out;
        }
        out.positions[0] = foundation::clamp01(g.x / g.width);
        out.positions[1] = foundation::clamp01((h - g.y) / h);  // y up
        return out;
    }
    // Horizontal drives X, vertical drives Y.
    BehaviorOutput onWheel(const WheelEvent& ev, const BehaviorContext& ctx) const override {
        BehaviorOutput out;
        out.positions[0] = foundation::clamp01(
            ctx.positions[0] + wheelDelta(ev, sens(ctx), static_cast<double>(ev.deltaX)));
        out.positions[1] = foundation::clamp01(
            ctx.positions[1] - wheelDelta(ev, sens(ctx), static_cast<double>(ev.deltaY)));
        return out;
    }
    BehaviorOutput onCancel(const BehaviorContext& ctx, PointerState& st) const override {
        return springBack(ctx, st, 2);
    }
};

// Several touches: on at the first down, off at the last up (MIDI_SPEC.md §8.1, §8.2).
class ButtonBehavior final : public ControlBehavior {
public:
    [[nodiscard]] bool multiTouch() const override { return true; }
    BehaviorOutput onPointer(const PointerEvent& ev, const BehaviorContext& ctx,
                             PointerState& /*st*/) const override {
        const auto behavior = prop(ctx, "behavior");
        if (ev.phase == PointerPhase::down) {
            if (behavior == "toggle") {
                auto out = one(ctx.positions[0] > 0 ? 0 : 1);
                out.feel = Feel::toggle;
                return out;
            }
            auto out = one(1);
            out.pulse = behavior == "trigger";
            out.feel = Feel::press;
            return out;
        }
        if (ev.phase == PointerPhase::up && behavior == "momentary" && ctx.otherPointers == 0) {
            return one(0);
        }
        return {};
    }
    BehaviorOutput onCancel(const BehaviorContext& ctx, PointerState& /*st*/) const override {
        const auto behavior = prop(ctx, "behavior");
        if (behavior == "trigger") {
            BehaviorOutput out;
            out.endPulse = true;
            return out;
        }
        if (behavior == "momentary" && ctx.otherPointers == 0) {
            return one(0);
        }
        return {};
    }
};

class DrumPadBehavior final : public ControlBehavior {
public:
    [[nodiscard]] bool multiTouch() const override { return true; }
    BehaviorOutput onPointer(const PointerEvent& ev, const BehaviorContext& ctx,
                             PointerState& /*st*/) const override {
        if (ev.phase == PointerPhase::down) {
            auto out = one(1);
            out.feel = Feel::press;
            return out;
        }
        if (ev.phase == PointerPhase::up && ctx.otherPointers == 0) {
            return one(0);
        }
        return {};
    }
    BehaviorOutput onCancel(const BehaviorContext& ctx, PointerState& /*st*/) const override {
        return ctx.otherPointers == 0 ? one(0) : BehaviorOutput{};
    }
};

template <class Behavior>
void add(registry::ControlTypeRegistry& types, control_engine::BehaviorRegistry& behaviors,
         registry::ControlTypeDefinition definition) {
    behaviors.add(definition.id, std::make_unique<Behavior>());
    (void)types.add(std::move(definition));  // a second registration keeps the first definition
}

}  // namespace

void registerBuiltinControls(registry::ControlTypeRegistry& types,
                             control_engine::BehaviorRegistry& behaviors) {
    add<KnobBehavior>(types, behaviors, knobType());
    add<FaderBehavior>(types, behaviors, faderType());
    add<ButtonBehavior>(types, behaviors, buttonType());
    add<XyPadBehavior>(types, behaviors, xyPadType());
    add<DrumPadBehavior>(types, behaviors, drumPadType());
    (void)types.add(labelType());
    (void)types.add(groupType());
    registerNoteControls(types, behaviors);
    add<SceneMorphBehavior>(types, behaviors, sceneMorphType());
}

}  // namespace ms::controls
