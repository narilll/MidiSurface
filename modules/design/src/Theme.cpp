#include "ms/design/Theme.h"

#include <array>
#include <cassert>
#include <utility>

namespace ms::design {

namespace {
constexpr std::array<std::string_view, 14> kSlotOrder{
    "red",  "orange", "amber",  "yellow", "lime",    "green", "teal",
    "cyan", "blue",   "indigo", "violet", "magenta", "white", "gray"};
constexpr std::string_view kPalettePrefix = "palette.";
}  // namespace

ResolvedTheme::ResolvedTheme(std::map<std::string, Rgba, std::less<>> colours,
                             std::map<std::string, float, std::less<>> numbers)
    : colours_(std::move(colours)), numbers_(std::move(numbers)) {}

Rgba ResolvedTheme::colour(std::string_view token) const {
    if (const auto it = colours_.find(token); it != colours_.end()) {
        return it->second;
    }
    assert(false && "unknown colour token");
    return Rgba{255, 0, 255, 255};
}

float ResolvedTheme::number(std::string_view token) const {
    if (const auto it = numbers_.find(token); it != numbers_.end()) {
        return it->second;
    }
    assert(false && "unknown number token");
    return 0;
}

bool ResolvedTheme::hasColour(std::string_view token) const { return colours_.contains(token); }

bool ResolvedTheme::hasNumber(std::string_view token) const { return numbers_.contains(token); }

SlotColours ResolvedTheme::slot(std::string_view paletteRef) const {
    if (paletteRef.starts_with(kPalettePrefix)) {
        paletteRef.remove_prefix(kPalettePrefix.size());
    }
    std::string name{kPalettePrefix};
    name += paletteRef;
    if (!hasColour(name + ".base")) {
        name = "palette.amber";
    }
    return SlotColours{colour(name + ".base"), colour(name + ".dim"), colour(name + ".bright"),
                       colour(name + ".onColor")};
}

std::vector<std::string> ResolvedTheme::paletteSlots() const {
    std::vector<std::string> slots;
    for (const auto s : kSlotOrder) {
        std::string token{kPalettePrefix};
        token += s;
        token += ".base";
        if (hasColour(token)) {
            slots.emplace_back(s);
        }
    }
    return slots;
}

}  // namespace ms::design
