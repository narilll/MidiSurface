#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace ms::controls {

// The `stepLabels` property of knob and fader (DATA_MODEL.md §4): comma-separated, each label
// trimmed, empty ones dropped. Fewer than 2 or more than 16 labels: empty (the control then
// behaves as scale `custom`). Thread: any.
[[nodiscard]] inline std::vector<std::string> parseStepLabels(std::string_view text) {
    std::vector<std::string> out;
    while (true) {
        const auto comma = text.find(',');
        auto part = text.substr(0, comma);
        const auto first = part.find_first_not_of(" \t");
        if (first != std::string_view::npos) {
            out.emplace_back(part.substr(first, part.find_last_not_of(" \t") - first + 1));
        }
        if (comma == std::string_view::npos) {
            break;
        }
        text.remove_prefix(comma + 1);
    }
    constexpr std::size_t kMin = 2;
    constexpr std::size_t kMax = 16;
    if (out.size() < kMin || out.size() > kMax) {
        out.clear();
    }
    return out;
}

}  // namespace ms::controls
