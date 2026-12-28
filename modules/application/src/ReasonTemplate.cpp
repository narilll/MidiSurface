#include "ReasonTemplate.h"

#include "TemplateBuilder.h"

#include <cstdint>
#include <string>
#include <utility>

namespace ms::application {

namespace {

using tpl::Builder;

// Same function colours as the Live Set: transport white, play green, record red, device knobs
// amber, mute yellow, solo blue, sends violet, notes orange.
void perform(Builder& b) {
    b.legend("Transport", {24, 12, 976, 24});
    constexpr const char* kTransport[]{"Play",  "Stop", "Rec",     "Precount", "Loop",
                                       "Click", "Tap",  "Tempo -", "Tempo +"};
    constexpr const char* kColour[]{"palette.green", "palette.white", "palette.red",
                                    "palette.white", "palette.white", "palette.white",
                                    "palette.white", "palette.white", "palette.white"};
    for (int i = 0; i < 9; ++i) {
        const std::string_view name = kTransport[i];  // states Reason reports back: toggle
        b.button(kTransport[i], kTransport[i], 14 + i, {24 + (i * 109), 40, 104, 72}, kColour[i],
                 name == "Rec" || name == "Precount" || name == "Loop" || name == "Click");
    }
    // The selected track's device: 4 knob pages of 8 knobs and 8 buttons (CC 23-30, 110-117).
    b.legend("Device", {24, 128, 488, 24});
    for (int i = 0; i < 8; ++i) {
        const auto n = std::to_string(i + 1);
        b.knob("Device " + n, "Knob " + n, 23 + i,
               {24 + ((i % 4) * 124), 156 + ((i / 4) * 124), 112, 118}, "palette.amber");
    }
    b.legend("Device buttons", {24, 408, 488, 24});
    for (int i = 0; i < 8; ++i) {
        const auto n = std::to_string(i + 1);
        b.button("Device button " + n, n, 110 + i,
                 {24 + ((i % 4) * 124), 436 + ((i / 4) * 52), 112, 44}, "palette.amber", true);
    }
    // One pad on device knobs 1 and 2: x shares CC 23, y CC 24 with them.
    b.legend("XY pad", {536, 128, 464, 24});
    auto& pad = b.add("xyPad", "XY pad", {536, 156, 464, 240});
    pad.style.color = "palette.amber";
    Builder::bind(pad, "x", Builder::cc(23));
    Builder::bind(pad, "y", Builder::cc(24));
    // Bundled Barlow has no triangles, so single angle quotes.
    b.legend("Navigate", {536, 408, 464, 24});
    constexpr const char* kNav[]{"\xE2\x80\xB9 Track",
                                 "Track \xE2\x80\xBA",
                                 "\xE2\x80\xB9 Patch",
                                 "Patch \xE2\x80\xBA",
                                 "\xE2\x80\xB9 Page",
                                 "Page \xE2\x80\xBA",
                                 "Undo",
                                 "Redo",
                                 "\xE2\x80\xB9 Bar",
                                 "Bar \xE2\x80\xBA",
                                 "New Dub",
                                 "New Alt"};
    constexpr const char* kNavName[]{"Track prev", "Track next", "Patch prev", "Patch next",
                                     "Page prev",  "Page next",  "Undo",       "Redo",
                                     "Bar prev",   "Bar next",   "New Dub",    "New Alt"};
    constexpr int kNavCc[]{31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 58, 59};
    for (int i = 0; i < 12; ++i) {
        const bool device = i >= 2 && i < 6;  // patch and page move through the device
        b.button(kNavName[i], kNav[i], kNavCc[i],
                 {536 + ((i % 4) * 118), 436 + ((i / 4) * 52), 110, 44},
                 device ? "palette.amber" : "palette.white");
    }
    // The wheels of the Master Keyboard Input; Pitch also lives on the Play page.
    b.legend("Perform Pitch", {24, 592, 488, 24});
    tpl::pitchFader(b, "Perform Pitch", {24, 620, 488, 112});
    b.legend("Perform Mod", {536, 592, 464, 24});
    b.fader("Perform Mod", "", Builder::cc(1), {536, 620, 464, 112}, true);
}

// Eight channels of the Master Section (bank of 8), same strip grid as the Live Set's Tracks.
void mixer(Builder& b) {
    constexpr std::int32_t kGutter = 24;
    constexpr std::int32_t kLeft = 96;
    constexpr std::int32_t kPitch = 113;
    constexpr std::int32_t kWidth = 105;
    const std::pair<const char*, model::Placement> rows[]{
        {"CHANNEL", {kGutter, 12, 64, 28}}, {"PAN", {kGutter, 44, 64, 68}},
        {"FX 1", {kGutter, 132, 64, 68}},   {"FX 2", {kGutter, 220, 64, 68}},
        {"LEVEL", {kGutter, 324, 64, 200}}, {"MUTE", {kGutter, 536, 64, 44}},
        {"SOLO", {kGutter, 584, 64, 44}},   {"BANK", {kGutter, 648, 64, 112}}};
    for (const auto& [text, at] : rows) {
        b.label(text, at, "2xs");
    }
    for (int i = 0; i < 8; ++i) {
        const auto n = std::to_string(i + 1);
        const std::int32_t x = kLeft + (i * kPitch);
        b.label(n, {x, 8, kWidth, 28}, "xl", "palette.white");
        b.add("group", "Channel " + n + " rule", {x, 36, kWidth, 4});
        b.knob("Pan " + n, "", 50 + i, {x, 44, kWidth, 84}, "palette.white", true, "pan");
        b.knob("FX1 " + n, "", 70 + i, {x, 132, kWidth, 84}, "palette.violet");
        b.knob("FX2 " + n, "", 78 + i, {x, 220, kWidth, 84}, "palette.violet");
        b.fader("Level " + n, "", Builder::cc(42 + i), {x, 324, kWidth, 200});
        b.button("Mute " + n, "Mute", 86 + i, {x, 536, kWidth, 44}, "palette.yellow", true);
        b.button("Solo " + n, "Solo", 94 + i, {x, 584, kWidth, 44}, "palette.blue", true);
    }
    constexpr std::int32_t kRow = 648;
    b.button("Bank prev", "\xE2\x80\xB9 Bank", 102, {kLeft, kRow, kWidth, 112}, "palette.white");
    b.button("Bank next", "Bank \xE2\x80\xBA", 103, {kLeft + kPitch, kRow, kWidth, 112},
             "palette.white");
    b.button("All Mutes Off", "All Mutes Off", 105, {kLeft + (2 * kPitch), kRow, 218, 112},
             "palette.yellow");
    b.button("All Solo Off", "All Solo Off", 106, {kLeft + (4 * kPitch), kRow, 218, 112},
             "palette.blue");
    b.fader("Master", "Master", Builder::cc(104), {kLeft + (6 * kPitch), kRow, 218, 112}, true);
}

}  // namespace

model::Project createReasonTemplate(std::string name) {
    return tpl::buildProject(std::move(name),
                             {{"Perform", &perform}, {"Mixer", &mixer}, {"Play", &tpl::play}});
}

}  // namespace ms::application
