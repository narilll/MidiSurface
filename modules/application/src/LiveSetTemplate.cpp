#include "LiveSetTemplate.h"

#include "ms/model/Operations.h"

#include <cstdint>
#include <utility>
#include <vector>

namespace ms::application {

namespace {

using model::Direction;

constexpr std::uint8_t kChannel = 2;
constexpr double kCentre = 64.0 / 127.0;  // the bipolar centre sends CC 64

struct Builder {
    std::string prefix;  // keeps control ids unique across pages
    std::vector<std::pair<model::Control, model::Placement>> items;
    int count = 0;

    model::Control& add(std::string type, std::string name, model::Placement at,
                        model::PropertyBag props = {}) {
        const auto id = prefix + type + "-" + std::to_string(++count);
        items.push_back({model::Control{model::ControlId{id},
                                        std::move(type),
                                        std::move(name),
                                        std::move(props),
                                        {},
                                        {},
                                        {}},
                         at});
        return items.back().first;
    }
    static void bind(model::Control& c, std::string source, model::BindingTarget message) {
        c.bindings.push_back(
            model::Binding{model::BindingId{"binding-" + std::to_string(c.bindings.size() + 1)},
                           std::move(source),
                           Direction::inout,
                           message,
                           {}});
    }
    static model::CcSpec cc(int controller) {
        return model::CcSpec{kChannel, static_cast<std::uint8_t>(controller)};
    }

    void label(const std::string& text, model::Placement at) {
        add("label", text, at, model::PropertyBag{}.with("text", text));
    }
    // `shown` is the caption on the control; the name is unique across the project.
    void knob(const std::string& name, const std::string& shown, int controller,
              model::Placement at, bool bipolar = false) {
        auto props = model::PropertyBag{}.with("label", shown);
        if (bipolar) {
            props = props.with("defaultValue", kCentre)
                        .with("displayMin", -64.0)
                        .with("displayMax", 63.0);
        }
        auto& c = add("knob", name, at, std::move(props));
        if (bipolar) {
            c.style.fillOrigin = "center";
        }
        bind(c, "value", cc(controller));
    }
    void button(const std::string& name, const std::string& shown, int controller,
                model::Placement at) {
        auto& c = add(
            "button", name, at,
            model::PropertyBag{}.with("label", shown).with("behavior", std::string{"momentary"}));
        bind(c, "value", cc(controller));
    }
    model::Control& fader(const std::string& name, const std::string& shown,
                          model::BindingTarget message, model::Placement at,
                          bool horizontal = false, bool bipolar = false) {
        auto props = model::PropertyBag{}.with("label", shown);
        if (horizontal) {
            props = props.with("orientation", std::string{"horizontal"});
        }
        if (bipolar) {
            props = props.with("defaultValue", kCentre)
                        .with("displayMin", -64.0)
                        .with("displayMax", 63.0);
        }
        auto& c = add("fader", name, at, std::move(props));
        if (bipolar) {
            c.props = c.props.with("doubleTapReset", true);
            c.style.fillOrigin = "center";
        }
        bind(c, "value", message);
        return c;
    }
};

void perform(Builder& b) {
    b.label("TRANSPORT", {24, 12, 400, 24});
    constexpr const char* kTransport[]{"Play",      "Stop", "Rec",     "Overdub", "Loop",
                                       "Metronome", "Tap",  "Tempo -", "Tempo +"};
    for (int i = 0; i < 9; ++i) {
        b.button(kTransport[i], kTransport[i], 14 + i, {24 + (i * 109), 40, 104, 72});
    }
    b.label("MACROS", {24, 128, 400, 24});
    for (int i = 0; i < 8; ++i) {
        const auto n = std::to_string(i + 1);
        b.knob("Macro " + n, "Macro " + n, 23 + i,
               {24 + ((i % 4) * 124), 156 + ((i / 4) * 140), 112, 136});
    }
    b.label("FX", {24, 444, 400, 24});
    constexpr const char* kFx[]{"Reverb", "Delay", "Repeat", "Filter"};
    for (int i = 0; i < 4; ++i) {
        b.button(kFx[i], kFx[i], 33 + i, {24 + (i * 124), 472, 112, 80});
    }
    b.label("FILTER", {536, 128, 224, 24});
    {
        auto& xy = b.add("xyPad", "Filter pad", {536, 156, 224, 396},
                         model::PropertyBag{}.with("label", std::string{"Filter"}));
        Builder::bind(xy, "x", Builder::cc(31));
        Builder::bind(xy, "y", Builder::cc(32));
    }
    b.label("RETURNS / MASTER", {784, 128, 216, 24});
    constexpr const char* kReturns[]{"Return A", "Return B", "Cue", "Master"};
    constexpr const char* kShown[]{"Ret A", "Ret B", "Cue", "Master"};  // the strip is narrow
    for (int i = 0; i < 4; ++i) {
        b.fader(kReturns[i], kShown[i], Builder::cc(37 + i), {784 + (i * 55), 156, 50, 396});
    }
    b.label("CROSSFADER", {24, 572, 400, 24});
    b.fader("Crossfader", "Crossfader", Builder::cc(41), {24, 600, 976, 112}, true, true);
}

void tracks(Builder& b) {
    for (int i = 0; i < 8; ++i) {
        const auto n = std::to_string(i + 1);
        const std::int32_t x = 24 + (i * 122);
        b.knob("Pan " + n, "Pan", 50 + i, {x, 24, 110, 92}, true);
        b.knob("Send A " + n, "A", 70 + i, {x, 120, 110, 92});
        b.knob("Send B " + n, "B", 78 + i, {x, 216, 110, 92});
        b.fader("Volume " + n, n, Builder::cc(42 + i), {x, 316, 110, 276});
        b.button("Mute " + n, "Mute", 86 + i, {x, 604, 110, 44});
        b.button("Solo " + n, "Solo", 94 + i, {x, 652, 110, 44});
        b.button("Arm " + n, "Arm", 102 + i, {x, 700, 110, 44});
    }
}

void play(Builder& b) {
    Builder::bind(b.add("keyboard", "Keys", {24, 24, 976, 248}), "notes",
                  model::NoteSpec{kChannel, {}});
    Builder::bind(b.add("padGrid", "Drums", {24, 304, 440, 440},
                        model::PropertyBag{}.with("baseNote", std::int64_t{36})),
                  "notes", model::NoteSpec{kChannel, {}});
    b.label("PITCH", {496, 304, 504, 24});
    // 14-bit centre 8192 of 0..16383; the readout runs -8192..8191 and reads 0 at the centre.
    auto& pitch =
        b.fader("Pitch", "Pitch", model::PitchBendSpec{kChannel}, {496, 336, 504, 112}, true);
    pitch.props = pitch.props.with("defaultValue", 8192.0 / 16383.0)
                      .with("displayMin", -8192.0)
                      .with("displayMax", 8191.0);
    pitch.props = pitch.props.with("doubleTapReset", true);
    pitch.style.fillOrigin = "center";
    b.label("MOD", {496, 472, 504, 24});
    b.fader("Mod", "Mod", Builder::cc(1), {496, 504, 504, 112}, true);
}

}  // namespace

model::Project createLiveSetTemplate(std::string name) {
    model::Project project = model::newProject(std::move(name));
    const auto variant = project.layoutVariants.front().id;
    project.pages.clear();
    const std::pair<const char*, void (*)(Builder&)> pages[]{
        {"Perform", &perform}, {"Tracks", &tracks}, {"Play", &play}};
    int n = 0;
    for (const auto& [pageName, fill] : pages) {
        Builder b;
        b.prefix = "p" + std::to_string(n + 1) + "-";
        fill(b);
        auto& page = project.pages.emplace_back(
            model::Page{model::PageId{"page-" + std::to_string(++n)}, pageName, {}, {}});
        model::PageLayout layout;
        for (auto& [c, placement] : b.items) {
            layout.placements.emplace_back(c.id, placement);
            page.controls.push_back(std::move(c));
        }
        page.layouts = {{variant, std::move(layout)}};
    }
    project.defaults.channel = kChannel;
    return project;
}

}  // namespace ms::application
