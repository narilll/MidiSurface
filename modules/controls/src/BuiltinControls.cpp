#include "ms/controls/BuiltinControls.h"

#include "NoteControls.h"

#include "ms/control_engine/ControlBehavior.h"
#include "ms/foundation/Numeric.h"

#include <algorithm>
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
                          std::vector<std::string> allowed) {
    auto d =
        descriptor(std::move(key), std::move(label), PropertyType::enumeration, std::move(def));
    d.allowedValues = std::move(allowed);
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
    return choice("touchMode", "Touch mode", def, {"absolute", "relative"});
}

registry::ControlTypeDefinition knobType() {
    return {"knob",
            "Knob",
            {{"value", ChannelKind::continuous}},
            {label(), displayMin(), displayMax(), decimals(), unit(), defaultValue(), sensitivity(),
             touchMode("relative"), boolean("invert", "Invert"), doubleTapReset(true),
             springReturn()},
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
            {label(), choice("orientation", "Orientation", "vertical", {"vertical", "horizontal"}),
             displayMin(), displayMax(), decimals(), unit(), defaultValue(), sensitivity(),
             touchMode("absolute"), boolean("invert", "Invert"), doubleTapReset(false),
             springReturn()},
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
             choice("behavior", "Behaviour", "momentary", {"momentary", "toggle", "trigger"}),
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
double wheelDelta(const WheelEvent& ev, const BehaviorContext& ctx, double delta) {
    const double fine = ev.modifiers.shift ? kFineFactor : 1;
    return delta * sens(ctx) * fine * (ev.precise ? 1 / kKnobDragDistance : kWheelStep);
}
// Up and right increase.
double wheelBoth(const WheelEvent& ev) {
    return static_cast<double>(ev.deltaX) - static_cast<double>(ev.deltaY);
}

class KnobBehavior final : public ControlBehavior {
public:
    BehaviorOutput onPointer(const PointerEvent& ev, const BehaviorContext& ctx,
                             PointerState& st) const override {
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
            return one(ctx.positions[0] + ((g.dx - g.dy) * sens(ctx) * fine / kKnobDragDistance));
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
            return one(p);  // in the gap: the nearer end
        }
        const double prev = ctx.positions[0];
        if (p < 0 || p > 1 || std::abs(p - prev) > 0.5) {
            return one(prev > 0.5 ? 1 : 0);  // never through the gap
        }
        return one(p);
    }
    BehaviorOutput onWheel(const WheelEvent& ev, const BehaviorContext& ctx) const override {
        return one(ctx.positions[0] + wheelDelta(ev, ctx, wheelBoth(ev)));
    }
    BehaviorOutput onCancel(const BehaviorContext& ctx, PointerState& st) const override {
        return springBack(ctx, st, 1);
    }
};

class FaderBehavior final : public ControlBehavior {
public:
    BehaviorOutput onPointer(const PointerEvent& ev, const BehaviorContext& ctx,
                             PointerState& st) const override {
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
        const bool vertical = prop(ctx, "orientation") != "horizontal";
        const double length = vertical ? g.height : g.width;  // track = frame length
        if (ev.modifiers.shift || prop(ctx, "touchMode") == "relative") {
            if (ev.phase == PointerPhase::down) {
                return {};
            }
            const double along = vertical ? -g.dy : g.dx;
            return one(ctx.positions[0] + (along * sens(ctx) * fine / length));
        }
        return one(vertical ? 1.0 - (g.y / length) : g.x / length);
    }
    BehaviorOutput onWheel(const WheelEvent& ev, const BehaviorContext& ctx) const override {
        return one(ctx.positions[0] + wheelDelta(ev, ctx, wheelBoth(ev)));
    }
    BehaviorOutput onCancel(const BehaviorContext& ctx, PointerState& st) const override {
        return springBack(ctx, st, 1);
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
        out.positions[0] = foundation::clamp01(ctx.positions[0] +
                                               wheelDelta(ev, ctx, static_cast<double>(ev.deltaX)));
        out.positions[1] = foundation::clamp01(ctx.positions[1] -
                                               wheelDelta(ev, ctx, static_cast<double>(ev.deltaY)));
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
}

}  // namespace ms::controls
