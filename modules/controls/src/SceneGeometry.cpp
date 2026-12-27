#include "ms/controls/SceneGeometry.h"

#include <algorithm>
#include <cmath>

namespace ms::controls {

SceneMorphLayout sceneMorphLayout(foundation::Size size) {
    const float row = std::min(kCrossfaderRowHeight, size.height / 2);
    const float label = std::min(kEndLabelWidth, size.width / 4);
    const float top = size.height - row;
    const float between = std::max(0.F, size.width - (2 * label));
    const float inset = std::min(kThumbWidth / 2, between / 2);  // the thumb stays off the labels
    return {{0, 0, size.width, top},
            {0, top, label, row},
            {label, top, between, row},
            {label + inset, top, between - (2 * inset), row},
            {size.width - label, top, label, row}};
}

foundation::Rect sceneSlotRect(foundation::Size size, int count, int index) {
    const auto row = sceneMorphLayout(size).slots;
    const float w = row.width / static_cast<float>(std::max(1, count));
    return {row.x + (static_cast<float>(index) * w), row.y, w, row.height};
}

std::optional<int> sceneSlotAt(foundation::Size size, int count, foundation::Point p) {
    const auto row = sceneMorphLayout(size).slots;
    if (!row.contains(p) || count < 1) {
        return std::nullopt;
    }
    const auto i =
        static_cast<int>(std::floor((p.x - row.x) / row.width * static_cast<float>(count)));
    return std::clamp(i, 0, count - 1);
}

std::optional<bool> sceneEndAt(foundation::Size size, foundation::Point p) {
    const auto layout = sceneMorphLayout(size);
    if (layout.endLeft.contains(p)) {
        return false;
    }
    if (layout.endRight.contains(p)) {
        return true;
    }
    return std::nullopt;
}

}  // namespace ms::controls
