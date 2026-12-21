#include "ms/presentation/chrome/Chrome.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace ms::presentation {

ScreenFrame screenFrame(foundation::Size window, Insets platform,
                        const design::ResolvedTheme& theme) {
    const auto n = [&theme](const char* token) { return theme.number(token); };
    const float w = window.width;
    const float h = window.height;
    const float top = std::max(platform.top, n("component.chrome.safeTopMin"));
    const float bottom = std::max(platform.bottom, n("component.chrome.safeBottomMin"));
    const float inset = n("component.chrome.panelInset");
    const float corner = n("component.chrome.cornerZone");

    ScreenFrame f;
    const float barLeft = std::max(n("component.chrome.barLeading"), platform.left + inset);
    const float barRight = w - std::max(n("component.chrome.barTrailing"), platform.right + inset);
    f.topBar = {barLeft, top + n("space.2"), std::max(0.F, barRight - barLeft),
                n("component.chrome.toolbarHeight")};

    const float capsule = n("component.chrome.capsuleHeight");
    const float bottomBarY = h - bottom - n("space.3") - capsule;
    f.bottomBar = {corner, bottomBarY, std::max(0.F, w - (2 * corner)), capsule};

    const float bodyLeft = platform.left + inset;
    const float bodyTop = f.topBar.bottom() + n("space.4");
    f.body = {bodyLeft, bodyTop, std::max(0.F, w - platform.right - inset - bodyLeft),
              std::max(0.F, bottomBarY - n("space.3") - bodyTop)};

    f.strip = {barLeft, platform.top, f.topBar.width, n("component.chrome.stripHeight")};
    const float surfaceTop = f.strip.bottom();
    f.surface = {platform.left, surfaceTop, std::max(0.F, w - platform.left - platform.right),
                 std::max(0.F, h - platform.bottom - surfaceTop)};
    return f;
}

std::array<foundation::Rect, 3> cornerZones(foundation::Size window,
                                            const design::ResolvedTheme& theme) {
    const float c = theme.number("component.chrome.cornerZone");
    return {
        {{0, 0, c, c}, {0, window.height - c, c, c}, {window.width - c, window.height - c, c, c}}};
}

CardGrid cardGrid(float width, const design::ResolvedTheme& theme) {
    const float minCard = theme.number("component.chrome.cardMinWidth");
    const float gap = theme.number("space.4");
    const auto columns =
        static_cast<std::size_t>(std::max(1.F, std::floor((width + gap) / (minCard + gap))));
    const auto cols = static_cast<float>(columns);
    return {columns, std::max(0.F, (width - (gap * (cols - 1))) / cols), gap};
}

std::vector<bool> toolbarFit(const std::vector<float>& widths, const std::vector<int>& priorities,
                             float available, float gap, float moreWidth) {
    std::vector<bool> shown(widths.size(), true);
    const auto total = [&] {
        float sum = moreWidth;
        for (std::size_t i = 0; i < widths.size(); ++i) {
            sum += shown[i] ? widths[i] + gap : 0.F;
        }
        return sum;
    };
    while (total() > available) {
        std::optional<std::size_t> drop;
        for (std::size_t i = 0; i < widths.size(); ++i) {
            if (shown[i] && priorities[i] > 1 && (!drop || priorities[i] >= priorities[*drop])) {
                drop = i;
            }
        }
        if (!drop) {
            break;
        }
        shown[*drop] = false;
    }
    return shown;
}

foundation::Rect selectionBarRect(foundation::Rect selection, foundation::Size bar,
                                  foundation::Rect bounds, float gap) {
    float y = selection.y - gap - bar.height;
    if (y < bounds.y) {
        y = selection.bottom() + gap;
    }
    y = std::clamp(y, bounds.y, std::max(bounds.y, bounds.bottom() - bar.height));
    const float x = std::clamp(selection.x + ((selection.width - bar.width) / 2), bounds.x,
                               std::max(bounds.x, bounds.right() - bar.width));
    return {x, y, bar.width, bar.height};
}

LinkState linkState(routing::PortStatus input, routing::PortStatus output) {
    using routing::PortStatus;
    const bool missing = input == PortStatus::missing || output == PortStatus::missing;
    const bool connected = input == PortStatus::connected || output == PortStatus::connected;
    if (missing) {
        return connected ? LinkState::partial : LinkState::missing;
    }
    return connected ? LinkState::connected : LinkState::none;
}

const char* linkColourToken(LinkState state) {
    switch (state) {
    case LinkState::connected:
        return "color.state.success";
    case LinkState::partial:
    case LinkState::missing:
        return "color.state.warning";
    case LinkState::none:
        break;
    }
    return "color.text.tertiary";
}

const char* portStatusText(routing::PortStatus status) {
    switch (status) {
    case routing::PortStatus::connected:
        return "Connected";
    case routing::PortStatus::missing:
        return "Not connected";
    case routing::PortStatus::unmapped:
        break;
    }
    return "Not set";
}

std::string shortPortText(const std::optional<routing::EndpointRef>& input,
                          const std::optional<routing::EndpointRef>& output) {
    if (output) {
        return output->name;
    }
    return input ? input->name : "No MIDI port";
}

std::vector<PortChoice> portChoices(const std::vector<routing::EndpointInfo>& endpoints,
                                    routing::Direction direction,
                                    const std::optional<routing::EndpointRef>& selected) {
    std::vector<routing::EndpointInfo> listed;
    for (const auto& e : endpoints) {
        if (e.direction == direction) {
            listed.push_back(e);
        }
    }
    std::stable_sort(listed.begin(), listed.end(), [](const auto& a, const auto& b) {
        return a.ownVirtual != b.ownVirtual ? b.ownVirtual : a.ref.name < b.ref.name;
    });
    const auto isSelected = [&selected](const routing::EndpointRef& r) {
        return selected && selected->identifier == r.identifier;
    };
    const bool all = selected && routing::isAllDevices(*selected);
    std::vector<PortChoice> out{{std::nullopt, "None", !selected},
                                {routing::allDevices(), "All devices", all}};
    if (selected && !all && std::none_of(listed.begin(), listed.end(), [&](const auto& e) {
            return isSelected(e.ref);
        })) {
        out.push_back({selected, selected->name + " (not connected)", true});
    }
    for (const auto& e : listed) {
        out.push_back(
            {e.ref, e.ownVirtual ? "MidiSurface (this app)" : e.ref.name, isSelected(e.ref)});
    }
    return out;
}

SaveState saveState(bool unsaved, bool failing) {
    if (failing) {
        return {"Not saved", "color.state.error"};
    }
    if (unsaved) {
        return {"Saving\xE2\x80\xA6", "color.text.tertiary"};
    }
    return {"Saved", "color.state.success"};
}

}  // namespace ms::presentation
