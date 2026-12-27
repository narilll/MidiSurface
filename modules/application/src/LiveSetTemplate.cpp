#include "LiveSetTemplate.h"

#include "ms/application/AppFacade.h"
#include "ms/model/Operations.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace ms::application {

namespace {

using model::Direction;

constexpr std::uint8_t kChannel = 2;
constexpr double kZeroDb = 108.0 / 127.0;  // Live's 0 dB is CC 108
constexpr double kCentre = 64.0 / 127.0;   // the bipolar centre sends CC 64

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

    // A printed legend in the gutter or at a fader's end (U6): a label in `palette.gray`.
    void label(const std::string& text, model::Placement at, const char* size = "xs",
               const char* colour = "palette.gray") {
        auto& c = add("label", text, at, model::PropertyBag{}.with("text", text));
        c.style.color = colour;
        c.style.font =
            model::FontStyle{std::string{"type.size."} + size, "type.weight.semibold", {}};
        c.style.align = "center";
    }
    // A section legend: a childless group, drawn as legend + printed rule (variant ruled).
    void legend(const std::string& text, model::Placement at) {
        add("group", text, at, model::PropertyBag{}.with("label", text));
    }
    // `shown` is the caption on the control ("" = none); the name is unique across the project.
    // `colour` is the function colour (Night Desk U1).
    void knob(const std::string& name, const std::string& shown, int controller,
              model::Placement at, const char* colour, bool bipolar = false,
              const char* scale = nullptr) {
        auto props = model::PropertyBag{};
        if (scale != nullptr) {
            props = props.with("scale", std::string{scale});
            if (std::string_view{scale} == "liveVolume") {
                props = props.with("defaultValue", kZeroDb);
            }
        }
        if (!shown.empty()) {
            props = props.with("label", shown);
        }
        if (bipolar) {
            props = props.with("defaultValue", kCentre)
                        .with("displayMin", -64.0)
                        .with("displayMax", 63.0);
        }
        auto& c = add("knob", name, at, std::move(props));
        c.style.color = colour;
        if (bipolar) {
            c.style.fillOrigin = "center";
        }
        bind(c, "value", cc(controller));
    }
    void button(const std::string& name, const std::string& shown, int controller,
                model::Placement at, const char* colour, bool toggle = false) {
        auto& c = add("button", name, at,
                      model::PropertyBag{}
                          .with("label", shown)
                          .with("behavior", std::string{toggle ? "toggle" : "momentary"}));
        c.style.color = colour;
        bind(c, "value", cc(controller));
    }
    model::Control& fader(const std::string& name, const std::string& shown,
                          model::BindingTarget message, model::Placement at,
                          bool horizontal = false, bool bipolar = false,
                          const char* scale = nullptr) {
        auto props = model::PropertyBag{};
        if (scale != nullptr) {
            props = props.with("scale", std::string{scale});
        }
        if (std::string_view{scale != nullptr ? scale : ""} == "liveVolume") {
            props = props.with("defaultValue", kZeroDb).with("doubleTapReset", true);
        }
        if (!shown.empty()) {
            props = props.with("label", shown);
        }
        if (horizontal) {
            props = props.with("orientation", std::string{"horizontal"});
        }
        if (bipolar) {
            props = props.with("defaultValue", kCentre)
                        .with("displayMin", -64.0)
                        .with("displayMax", 63.0);
        }
        auto& c = add("fader", name, at, std::move(props));
        c.style.color = "palette.white";
        if (bipolar) {
            c.props = c.props.with("doubleTapReset", true);
            c.style.fillOrigin = "center";
        }
        bind(c, "value", message);
        return c;
    }
};

// Function colours (Night Desk U1): level and neutral transport white, play green, record and
// arm red, macros amber, effects teal, mute yellow, solo blue, sends violet, notes orange.
void perform(Builder& b) {
    b.legend("Transport", {24, 12, 976, 24});
    constexpr const char* kTransport[]{"Play",      "Stop", "Rec",     "Overdub", "Loop",
                                       "Metronome", "Tap",  "Tempo -", "Tempo +"};
    constexpr const char* kColour[]{"palette.green", "palette.white", "palette.red",
                                    "palette.red",   "palette.white", "palette.white",
                                    "palette.white", "palette.white", "palette.white"};
    for (int i = 0; i < 9; ++i) {
        const std::string_view name = kTransport[i];  // states that stay on: toggle
        b.button(kTransport[i], kTransport[i], 14 + i, {24 + (i * 109), 40, 104, 72}, kColour[i],
                 name == "Rec" || name == "Overdub" || name == "Loop" || name == "Metronome");
    }
    b.legend("Macros", {24, 128, 488, 24});
    for (int i = 0; i < 8; ++i) {
        const auto n = std::to_string(i + 1);
        b.knob("Macro " + n, "Macro " + n, 23 + i,
               {24 + ((i % 4) * 124), 156 + ((i / 4) * 124), 112, 118}, "palette.amber");
    }
    // The selected track (cursor track in Bitwig, selected track in Live); CC 58-61.
    b.legend("Selected track", {24, 408, 488, 24});
    b.knob("Sel Volume", "Volume", 58, {24, 436, 112, 116}, "palette.white", false, "liveVolume");
    b.knob("Sel Pan", "Pan", 59, {148, 436, 112, 116}, "palette.white", true, "pan");
    b.knob("Sel Send A", "Send A", 60, {272, 436, 112, 116}, "palette.violet", false, "liveSend");
    b.knob("Sel Send B", "Send B", 61, {396, 436, 112, 116}, "palette.violet", false, "liveSend");
    // Launch: scenes 1-4 / 5-8 in two rows and a tall Stop clips cell (5 columns, 88 pt + 6 gap).
    b.legend("Launch", {536, 128, 464, 24});
    for (int i = 0; i < 8; ++i) {
        const auto n = std::to_string(i + 1);
        b.button("Scene " + n, n, 110 + i, {536 + ((i % 4) * 94), 156 + ((i / 4) * 60), 88, 52},
                 "palette.green");
    }
    b.button("Stop clips", "Stop clips", 39, {912, 156, 88, 112}, "palette.white");
    // Navigate: bundled Barlow has no triangles, so single angle quotes.
    b.legend("Navigate", {536, 280, 464, 24});
    constexpr const char* kNav[]{"\xE2\x80\xB9 Track",
                                 "Track \xE2\x80\xBA",
                                 "\xE2\x80\xB9 Device",
                                 "Device \xE2\x80\xBA",
                                 "\xE2\x80\xB9 Page",
                                 "Page \xE2\x80\xBA",
                                 "Undo",
                                 "Redo"};
    constexpr const char* kNavName[]{"Track prev", "Track next", "Device prev", "Device next",
                                     "Page prev",  "Page next",  "Undo",        "Redo"};
    constexpr int kNavCc[]{31, 32, 33, 34, 35, 36, 37, 38};
    constexpr const char* kNavColour[]{"palette.white", "palette.white", "palette.amber",
                                       "palette.amber", "palette.amber", "palette.amber",
                                       "palette.white", "palette.white"};
    for (int i = 0; i < 8; ++i) {
        b.button(kNavName[i], kNav[i], kNavCc[i],
                 {536 + ((i % 4) * 118), 308 + ((i / 4) * 64), 110, 56}, kNavColour[i]);
    }
    b.legend("Scenes", {536, 444, 464, 24});
    // 8 slots over the crossfader row; 92 pt = 48 pt slot cells + the 44 pt crossfader row. The
    // morph crossfader carries no MIDI binding: scenes are a snapshot of the whole project.
    b.add("sceneMorph", "Scenes", {536, 472, 464, 92}).style.color = "palette.amber";
    b.legend("Crossfader", {24, 572, 976, 24});
    // End legends A and B printed outside the travel.
    b.label("A", {24, 618, 32, 94}, "md");
    b.fader("Crossfader", "", Builder::cc(41), {56, 600, 912, 112}, true, true);
    b.label("B", {968, 618, 32, 94}, "md");
}

// U6: strip numbers on top, row legends once in the left gutter; knobs and faders carry no
// caption (their names stay for the editor and VoiceOver), buttons keep their legend.
void tracks(Builder& b) {
    constexpr std::int32_t kGutter = 24;
    constexpr std::int32_t kLeft = 96;
    constexpr std::int32_t kPitch = 113;
    constexpr std::int32_t kWidth = 105;
    const std::pair<const char*, model::Placement> rows[]{
        {"TRACK", {kGutter, 12, 64, 28}},    {"PAN", {kGutter, 44, 64, 68}},
        {"SEND A", {kGutter, 132, 64, 68}},  {"SEND B", {kGutter, 220, 64, 68}},
        {"VOLUME", {kGutter, 324, 64, 268}}, {"MUTE", {kGutter, 604, 64, 44}},
        {"SOLO", {kGutter, 652, 64, 44}},    {"ARM", {kGutter, 700, 64, 44}}};
    for (const auto& [text, at] : rows) {
        b.label(text, at, "2xs");
    }
    for (int i = 0; i < 8; ++i) {
        const auto n = std::to_string(i + 1);
        const std::int32_t x = kLeft + (i * kPitch);
        b.label(n, {x, 8, kWidth, 28}, "xl", "palette.white");
        b.add("group", "Track " + n + " rule", {x, 36, kWidth, 4});  // the printed underline
        b.knob("Pan " + n, "", 50 + i, {x, 44, kWidth, 84}, "palette.white", true, "pan");
        b.knob("Send A " + n, "", 70 + i, {x, 132, kWidth, 84}, "palette.violet", false,
               "liveSend");
        b.knob("Send B " + n, "", 78 + i, {x, 220, kWidth, 84}, "palette.violet", false,
               "liveSend");
        // 20 pt below Send B: the fader's value row reads apart from Send B's.
        b.fader("Volume " + n, "", Builder::cc(42 + i), {x, 324, kWidth, 268}, false, false,
                "liveVolume");
        b.button("Mute " + n, "Mute", 86 + i, {x, 604, kWidth, 44}, "palette.yellow", true);
        b.button("Solo " + n, "Solo", 94 + i, {x, 652, kWidth, 44}, "palette.blue", true);
        b.button("Arm " + n, "Arm", 102 + i, {x, 700, kWidth, 44}, "palette.red", true);
    }
}

void play(Builder& b) {
    auto& keys = b.add("keyboard", "Keys", {24, 24, 976, 248});
    keys.style.color = "palette.orange";
    Builder::bind(keys, "notes", model::NoteSpec{kChannel, {}});
    auto& drums = b.add("padGrid", "Drums", {24, 304, 440, 440},
                        model::PropertyBag{}.with("baseNote", std::int64_t{36}));
    drums.style.color = "palette.orange";
    Builder::bind(drums, "notes", model::NoteSpec{kChannel, {}});
    b.legend("Pitch", {496, 304, 504, 24});
    // 14-bit centre 8192 of 0..16383; the readout runs -8192..8191 and reads 0 at the centre.
    auto& pitch = b.fader("Pitch", "", model::PitchBendSpec{kChannel}, {496, 336, 504, 112}, true);
    pitch.props = pitch.props.with("defaultValue", 8192.0 / 16383.0)
                      .with("displayMin", -8192.0)
                      .with("displayMax", 8191.0);
    pitch.props = pitch.props.with("doubleTapReset", true).with("springReturn", true);
    pitch.style.fillOrigin = "center";
    b.legend("Mod", {496, 472, 504, 24});
    b.fader("Mod", "", Builder::cc(1), {496, 504, 504, 112}, true);
}

}  // namespace

model::Project createLiveSetTemplate(std::string name) {
    model::Project project = model::newProject(std::move(name));
    project.meta.author = kBuiltinAuthor;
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
            model::Page{model::PageId{"page-" + std::to_string(++n)}, pageName, {}, {}, {}});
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
