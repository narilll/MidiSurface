#include "ms/controls/NoteGeometry.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace ms::controls {

namespace {

int whiteCount(int lowNote, int highNote) {
    int n = 0;
    for (int note = lowNote; note <= highNote; ++note) {
        n += isWhiteKey(note) ? 1 : 0;
    }
    return n;
}

int cell(float at, float length, int cells) {
    const auto i =
        static_cast<int>(std::floor(at / std::max(1.F, length) * static_cast<float>(cells)));
    return std::clamp(i, 0, cells - 1);
}

}  // namespace

std::string noteName(int note) {
    static constexpr std::array<const char*, 12> kNames{"C",  "C#", "D",  "D#", "E",  "F",
                                                        "F#", "G",  "G#", "A",  "A#", "B"};
    const int octave = (note / 12) - 2;
    return std::string{kNames.at(static_cast<std::size_t>(((note % 12) + 12) % 12))} +
           std::to_string(octave);
}

bool isWhiteKey(int note) {
    const int pc = ((note % 12) + 12) % 12;
    return pc != 1 && pc != 3 && pc != 6 && pc != 8 && pc != 10;
}

namespace {

// `holdWidth` 0: no ARP, ⋯ and HOLD cells (padGrid).
KeyboardLayout rowLayout(foundation::Size size, float holdWidth) {
    const float row = std::min(kOctaveRowHeight, size.height / 2);
    const float button = std::min(kOctaveButtonWidth, size.width / 3);
    const float hold = std::min(holdWidth, size.width / 5);
    KeyboardLayout l;
    l.octaveDown = {0, 0, button, row};
    const float more = holdWidth > 0 ? std::min(kMoreButtonWidth, size.width / 6) : 0;
    const float cells = (2 * hold) + more;
    l.octaveUp = {size.width - cells - button, 0, button, row};
    l.arp = {size.width - cells, 0, hold, row};
    l.more = {size.width - hold - more, 0, more, row};
    l.hold = {size.width - hold, 0, hold, row};
    l.readout = {button, 0, std::max(0.F, size.width - cells - (2 * button)), row};
    l.keys = {0, row, size.width, std::max(0.F, size.height - row)};
    return l;
}

}  // namespace

KeyboardLayout keyboardLayout(foundation::Size size) { return rowLayout(size, kHoldButtonWidth); }

std::vector<Key> keyboardKeys(foundation::Rect area, int lowNote, int highNote) {
    std::vector<Key> keys;
    const int whites = whiteCount(lowNote, highNote);
    if (whites == 0) {
        return keys;
    }
    const float w = area.width / static_cast<float>(whites);
    int index = 0;  // white keys so far
    for (int note = lowNote; note <= highNote; ++note) {
        if (isWhiteKey(note)) {
            keys.push_back(
                {note, {area.x + (static_cast<float>(index) * w), area.y, w, area.height}, false});
            ++index;
        }
    }
    index = 0;
    for (int note = lowNote; note <= highNote; ++note) {
        if (isWhiteKey(note)) {
            ++index;
            continue;
        }
        // Centred on the boundary before the next white key.
        const float bw = w * kBlackKeyWidthRatio;
        const float centre = area.x + (static_cast<float>(index) * w);
        keys.push_back(
            {note, {centre - (bw / 2), area.y, bw, area.height * kBlackKeyHeightRatio}, true});
    }
    return keys;
}

std::optional<int> keyAt(foundation::Rect area, int lowNote, int highNote, foundation::Point p) {
    if (!area.contains(p)) {
        return std::nullopt;
    }
    const auto keys = keyboardKeys(area, lowNote, highNote);
    for (auto it = keys.rbegin(); it != keys.rend(); ++it) {  // black keys are last
        if (it->rect.contains(p)) {
            return it->note;
        }
    }
    return std::nullopt;
}

PadGridLayout padGridLayout(foundation::Size size) {
    const float strip = std::min(kRateStripWidth, size.width / 4);
    PadGridLayout l{rowLayout(size, 0), {}, {}};
    const float top = l.keys.y;
    const float cellH = l.keys.height / static_cast<float>(kRateCells + 1);
    l.keys.width = size.width - strip;
    l.repeat = {l.keys.width, top, strip, cellH};
    l.rates = {l.keys.width, top + cellH, strip, cellH * static_cast<float>(kRateCells)};
    return l;
}

foundation::Rect rateRect(foundation::Size size, int rate) {
    const auto r = padGridLayout(size).rates;
    const float h = r.height / static_cast<float>(kRateCells);
    return {r.x, r.y + (static_cast<float>(kRateCells - 1 - rate) * h), r.width, h};
}

int rateAt(foundation::Size size, float y) {
    const auto r = padGridLayout(size).rates;
    return kRateCells - 1 - cell(y - r.y, r.height, kRateCells);
}

foundation::Rect padRect(foundation::Size size, int pad) {
    const auto area = padGridLayout(size).keys;
    const float w = area.width / static_cast<float>(kPadColumns);
    const float h = area.height / static_cast<float>(kPadRows);
    const int column = pad % kPadColumns;
    const int rowFromTop = kPadRows - 1 - (pad / kPadColumns);
    return {area.x + (static_cast<float>(column) * w),
            area.y + (static_cast<float>(rowFromTop) * h), w, h};
}

int padAt(foundation::Size size, foundation::Point p) {
    const auto area = padGridLayout(size).keys;
    const int column = cell(p.x - area.x, area.width, kPadColumns);
    const int rowFromTop = cell(p.y - area.y, area.height, kPadRows);
    return ((kPadRows - 1 - rowFromTop) * kPadColumns) + column;
}

}  // namespace ms::controls
