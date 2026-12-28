#include "LiveSetTemplate.h"

#include "TemplateBuilder.h"

#include <cstdint>
#include <string>
#include <utility>

namespace ms::application {

namespace {

using tpl::Builder;

// Function colours (Night Desk U1): level and neutral transport white, play green, record and
// arm red, macros amber, mute yellow, solo blue, sends violet, notes orange.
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
    // Launch and Navigate share one grid: 4 columns of 110 pt, 8 pt gaps, rows of 44 pt.
    b.legend("Launch", {536, 128, 464, 24});
    for (int i = 0; i < 8; ++i) {
        const auto n = std::to_string(i + 1);
        b.button("Scene " + n, n, 110 + i, {536 + ((i % 4) * 118), 156 + ((i / 4) * 52), 110, 44},
                 "palette.green");
    }
    b.button("Stop clips", "Stop clips", 39, {536, 260, 464, 44}, "palette.white");
    // Navigate: bundled Barlow has no triangles, so single angle quotes.
    b.legend("Navigate", {536, 312, 464, 24});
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
                 {536 + ((i % 4) * 118), 340 + ((i / 4) * 52), 110, 44}, kNavColour[i]);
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

}  // namespace

model::Project createLiveSetTemplate(std::string name) {
    return tpl::buildProject(std::move(name),
                             {{"Perform", &perform}, {"Tracks", &tracks}, {"Play", &tpl::play}});
}

}  // namespace ms::application
