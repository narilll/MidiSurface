#include "ms/presentation/paint/Scene.h"

#include "ms/controls/StepLabels.h"
#include "ms/presentation/paint/Painters.h"
#include "ms/presentation/paint/ValueScale.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <variant>

namespace ms::presentation {

namespace {

using model::Control;

struct Entry {
    const Control* control = nullptr;
};

void collect(const std::vector<Control>& controls, std::map<std::string, Entry, std::less<>>& out) {
    for (const auto& c : controls) {
        out[c.id.value()] = Entry{&c};
        collect(c.children, out);
    }
}

// Token name or bare suffix: "type.size.md" or "md".
float sizeFromToken(const design::ResolvedTheme& t, const std::string& token, float fallback) {
    const std::string full = token.starts_with("type.size.") ? token : "type.size." + token;
    return t.hasNumber(full) ? t.number(full) : fallback;
}

FontWeight weightFromToken(const std::string& token, FontWeight fallback) {
    const auto dot = token.rfind('.');
    const std::string name = dot == std::string::npos ? token : token.substr(dot + 1);
    if (name == "regular") {
        return FontWeight::regular;
    }
    if (name == "medium") {
        return FontWeight::medium;
    }
    if (name == "semibold") {
        return FontWeight::semibold;
    }
    return fallback;
}

FontSpec withStyle(const design::ResolvedTheme& t, const Control& c, FontSpec base) {
    if (c.style.font) {
        if (c.style.font->size) {
            base.size = sizeFromToken(t, *c.style.font->size, base.size);
        }
        if (c.style.font->weight) {
            base.weight = weightFromToken(*c.style.font->weight, base.weight);
        }
    }
    return base;
}

bool hasProp(const registry::ControlTypeDefinition& def, std::string_view key) {
    return registry::descriptor(def, key) != nullptr;
}

double number(const registry::ControlTypeDefinition& def, const Control& c, std::string_view key,
              double fallback) {
    return hasProp(def, key) ? registry::effectiveNumber(def, c.props, key) : fallback;
}

std::string text(const registry::ControlTypeDefinition& def, const Control& c,
                 std::string_view key) {
    return hasProp(def, key) ? registry::effectiveString(def, c.props, key) : std::string{};
}

TextAlign alignFrom(const std::optional<std::string>& a) {
    if (a && *a == "center") {
        return TextAlign::center;
    }
    if (a && *a == "right") {
        return TextAlign::right;
    }
    return TextAlign::left;
}

LiveInput defaultsOf(const registry::ControlTypeDefinition& def, const Control& c) {
    LiveInput in;
    if (c.type == "xyPad") {
        in.position = {static_cast<float>(number(def, c, "defaultX", 0.5)),
                       static_cast<float>(number(def, c, "defaultY", 0.5))};
    } else {
        in.position[0] = static_cast<float>(number(def, c, "defaultValue", 0));
    }
    return in;
}

// DESIGN_SYSTEM.md §11.5: "X64 Y100", percentages when a display bound needs over 4 glyphs.
std::string xyReadout(const registry::ControlTypeDefinition& def, const Control& c,
                      const std::array<float, 2>& pos) {
    const int decimals = static_cast<int>(number(def, c, "decimals", 0));
    const double minX = number(def, c, "displayMinX", 0);
    const double maxX = number(def, c, "displayMaxX", 127);
    const double minY = number(def, c, "displayMinY", 0);
    const double maxY = number(def, c, "displayMaxY", 127);
    const auto fits = [decimals](double a, double b) {
        return formatValue(0, a, b, decimals, "").size() <= 4 &&
               formatValue(1, a, b, decimals, "").size() <= 4;
    };
    if (fits(minX, maxX) && fits(minY, maxY)) {
        return "X" + formatValue(static_cast<double>(pos[0]), minX, maxX, decimals, "") + " Y" +
               formatValue(static_cast<double>(pos[1]), minY, maxY, decimals, "");
    }
    return "X" + formatValue(static_cast<double>(pos[0]), 0, 100, 0, "") + " Y" +
           formatValue(static_cast<double>(pos[1]), 0, 100, 0, "");
}

// "X · CC31": the axis and the message of the first binding of the value channel `source`.
std::string axisLegend(const Control& c, const char* source, const char* axis) {
    for (const auto& b : c.bindings) {
        if (b.source != source) {
            continue;
        }
        std::string message;
        if (const auto* cc = std::get_if<model::CcSpec>(&b.message)) {
            message = "CC" + std::to_string(cc->controller);
        } else if (std::holds_alternative<model::PitchBendSpec>(b.message)) {
            message = "PB";
        } else if (std::holds_alternative<model::ChannelPressureSpec>(b.message)) {
            message = "AT";
        } else {
            continue;
        }
        return std::string{axis} + " \xC2\xB7 " + message;
    }
    return {};
}

bool defaultShowValue(std::string_view type) {
    return type == "knob" || type == "fader" || type == "xyPad";
}

}  // namespace

std::string valueText(const registry::ControlTypeDefinition& def, const model::Control& c,
                      const std::array<float, 2>& position) {
    if (c.type == "xyPad") {
        return xyReadout(def, c, position);
    }
    if (c.type == "drumPad") {
        return formatValue(static_cast<double>(position[0]), 0, 127, 0, "");
    }
    if (c.type == "knob" || c.type == "fader") {
        if (auto scaled = scaledText(text(def, c, "scale"), c, static_cast<double>(position[0]),
                                     number(def, c, "displayMin", 0),
                                     number(def, c, "displayMax", 127), text(def, c, "stepLabels"));
            !scaled.empty()) {
            return scaled;
        }
        return formatValue(static_cast<double>(position[0]), number(def, c, "displayMin", 0),
                           number(def, c, "displayMax", 127),
                           static_cast<int>(number(def, c, "decimals", 0)), text(def, c, "unit"));
    }
    return {};
}

// Silenced: one pass over the control tree emitting each painter's shapes
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
SurfaceScene buildScene(const SceneRequest& request) {
    SurfaceScene scene;
    if (request.project == nullptr || request.types == nullptr || request.theme == nullptr ||
        request.painters == nullptr) {
        return scene;
    }
    const auto& project = *request.project;
    const auto& theme = *request.theme;
    scene.background = theme.colour("color.surface.base");
    if (request.page >= project.pages.size() || project.layoutVariants.empty()) {
        return scene;
    }
    const auto& bg = project.pages[request.page].background;
    if (bg.color && bg.color->size() == 7) {  // "#RRGGBB", validated on load and in the command
        const auto channel = [&](std::size_t at) {
            return static_cast<std::uint8_t>(std::stoi(bg.color->substr(at, 2), nullptr, 16));
        };
        scene.background = {channel(1), channel(3), channel(5), 255};
    }
    if (bg.image != nullptr && !bg.image->empty()) {
        scene.backdrop.image = bg.image;
        scene.backdrop.fit = bg.fit;
        scene.backdrop.dimColour = theme.colour("color.surface.sunken");
        scene.backdrop.dimColour.a = static_cast<std::uint8_t>(std::lround(bg.dim * 255.0));
    }
    scene.layout = layout::resolvePage(project, request.page, project.layoutVariants.front().id,
                                       request.viewport);
    if (request.scaleDrawing) {
        const float scale = std::min(scene.layout.scaleX, scene.layout.scaleY);
        scene.drawScale = scale > 0 ? scale : 1.F;
    }
    scene.bleed = (theme.number("component.button.heldRingWidth") +
                   theme.number("component.button.heldRingOffset")) *
                  scene.drawScale;

    std::map<std::string, Entry, std::less<>> byId;
    collect(project.pages[request.page].controls, byId);

    for (const auto& rc : scene.layout.controls) {
        const auto it = byId.find(rc.id.value());
        if (it == byId.end()) {
            continue;
        }
        const Control& c = *it->second.control;
        const auto* def = request.types->find(c.type);
        const auto* painter = request.painters->find(c.type);
        if (def == nullptr || painter == nullptr) {
            continue;
        }

        LiveInput live = defaultsOf(*def, c);
        if (request.live) {
            live = request.live(c.id);
        }

        StaticPaintInput s;
        s.size = {rc.frame.width / scene.drawScale, rc.frame.height / scene.drawScale};
        s.theme = &theme;
        s.slot = theme.slot(c.style.color.value_or("palette.amber"));
        const bool isLabel = c.type == "label";
        s.textColour = isLabel && c.style.color ? s.slot.base : theme.colour("color.text.primary");
        s.label = text(*def, c, isLabel ? "text" : "label");
        // Size class of §6.4 from the smaller side of the body (the frame minus the label row).
        const float body = std::min(s.size.width, s.size.height - 18.F);
        const auto cls = static_cast<std::size_t>(body < 72.F ? 0 : (body < 160.F ? 1 : 2));
        constexpr std::array<float, 3> kLabelSize{11.F, 12.F, 13.F};
        constexpr std::array<float, 3> kButtonSize{12.F, 13.F, 15.F};  // on the type scale
        constexpr std::array<float, 3> kValueSize{12.F, 13.F, 15.F};
        const float caps = theme.number("type.tracking.caps");
        if (isLabel) {
            s.labelFont = withStyle(theme, c, {theme.number("type.size.md"), FontWeight::medium});
        } else if (c.type == "group") {
            s.labelFont = withStyle(
                theme, c,
                {theme.number("type.size.xs"), FontWeight::semibold, FontFamily::legend, caps});
        } else {
            const float size = c.type == "button" ? kButtonSize.at(cls) : kLabelSize.at(cls);
            s.labelFont =
                withStyle(theme, c, {size, FontWeight::semibold, FontFamily::legend, caps});
        }
        s.valueFont =
            withStyle(theme, c, {kValueSize.at(cls), FontWeight::medium, FontFamily::value, 0});
        s.align = isLabel ? alignFrom(c.style.align) : TextAlign::left;
        s.variant = c.style.variant.value_or("");
        if (!painter->anatomyProperty.empty() && hasProp(*def, painter->anatomyProperty)) {
            s.anatomy = text(*def, c, painter->anatomyProperty);
        }
        s.fillCentre = (c.type == "fader" || c.type == "knob") && c.style.fillOrigin == "center";
        s.showValue = c.style.showValue.value_or(defaultShowValue(c.type));
        if (c.type == "xyPad") {
            s.axisX = axisLegend(c, "x", "X");
            s.axisY = axisLegend(c, "y", "Y");
        }
        if (hasProp(*def, "lowNote")) {
            s.lowNote = static_cast<int>(number(*def, c, "lowNote", 0));
            s.highNote = static_cast<int>(number(*def, c, "highNote", 0));
        } else if (hasProp(*def, "baseNote")) {
            s.lowNote = static_cast<int>(number(*def, c, "baseNote", 0));
            s.highNote = s.lowNote + 15;
        }
        if (c.type == "fader" && text(*def, c, "scale") == "steps") {
            const auto n = controls::parseStepLabels(text(*def, c, "stepLabels")).size();
            s.stepTicks = n >= 2 ? static_cast<int>(n) : 0;
        }
        if (c.type == "sceneMorph") {
            s.slots = static_cast<int>(number(*def, c, "slots", 8));
            const auto slotOf = [&](std::string_view key) {  // "preset-k" -> k, else 0
                const auto id = text(*def, c, key);
                int k = 0;
                const auto* end = id.data() + id.size();
                const auto r = id.starts_with("preset-")
                                   ? std::from_chars(id.data() + 7, end, k)
                                   : std::from_chars_result{id.data(), std::errc::invalid_argument};
                return r.ec == std::errc{} && r.ptr == end ? k : 0;
            };
            s.sceneA = slotOf("sceneA");
            s.sceneB = slotOf("sceneB");
            s.selected = slotOf("selected");
            for (int k = 1; k <= s.slots; ++k) {
                const auto id = "preset-" + std::to_string(k);
                if (std::any_of(project.presets.begin(), project.presets.end(),
                                [&](const auto& p) { return p.id == id; })) {
                    s.filledSlots |= 1U << (k - 1);
                }
            }
        }
        s.hasInboundBinding =
            std::any_of(c.bindings.begin(), c.bindings.end(), [](const model::Binding& b) {
                return b.direction == model::Direction::in ||
                       b.direction == model::Direction::inout;
            });

        DynamicPaintInput d;
        d.control = &s;
        d.position = live.position;
        d.state = live.state;
        if (s.showValue) {
            d.valueText = valueText(*def, c, live.position);
            // A numeric scale that does not fit loses its unit before the painter would cut it;
            // custom texts and step labels keep the painter's ellipsis.
            const auto scale = text(*def, c, "scale");
            if (scale == "liveVolume" || scale == "liveSend" || scale == "percent" ||
                scale == "hz" || scale == "ms" || scale == "semitones") {
                const bool half = c.type == "fader" && text(*def, c, "orientation") == "horizontal";
                d.valueText =
                    fitValue(d.valueText, half ? s.size.width / 2 : s.size.width, s.valueFont.size);
            }
        }
        d.pressHighlight = c.type == "button" ? live.position[0] : 0.F;
        d.padLevel = c.type == "drumPad" ? live.position[0] : 0.F;
        d.notes = live.notes;
        d.octave = live.octave;
        d.hold = live.hold;
        d.arp = live.arp;
        d.more = live.more;
        d.repeat = live.repeat;
        d.repeating = live.repeating;
        d.rate = live.rate;
        d.synced = live.synced;

        ControlVisual visual;
        visual.id = c.id;
        visual.frame = rc.frame;
        if (painter->paintStatic != nullptr) {
            painter->paintStatic(s, visual.drawList);
        }
        if (painter->paintDynamic != nullptr) {
            painter->paintDynamic(d, visual.drawList);
        }
        scene.controls.push_back(std::move(visual));
    }
    return scene;
}

}  // namespace ms::presentation
