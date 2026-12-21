#include "ms/design/Theme.h"
#include "ms/presentation/chrome/Chrome.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using namespace ms;
using namespace ms::presentation;

namespace {
const design::ResolvedTheme& theme() {
    static const auto t = design::builtinDark();
    return t;
}
}  // namespace

TEST_CASE("chrome: iPad landscape frame matches the safe-zone design", "[unit][presentation]") {
    const auto f = screenFrame({1180, 820}, {24, 0, 20, 0}, theme());
    CHECK(f.topBar == foundation::Rect{96, 32, 1180 - 96 - 32, 52});
    CHECK(f.body.x == 16.F);
    CHECK(f.body.y == 100.F);
    CHECK(f.body.right() == 1164.F);
    CHECK(f.bottomBar == foundation::Rect{72, 820 - 24 - 12 - 48, 1180 - 144, 48});
    CHECK(f.body.bottom() == f.bottomBar.y - 12);
    CHECK(f.strip == foundation::Rect{96, 24, 1180 - 96 - 32, 56});
    CHECK(f.surface == foundation::Rect{0, 80, 1180, 820 - 20 - 80});  // right under the strip
}

TEST_CASE("chrome: larger platform insets push the chrome inwards", "[unit][presentation]") {
    const auto f = screenFrame({1000, 700}, {40, 120, 34, 50}, theme());
    CHECK(f.topBar.x == 136.F);        // left inset + panel inset beats the 96 pt leading
    CHECK(f.topBar.right() == 934.F);  // right inset + panel inset beats the 32 pt trailing
    CHECK(f.topBar.y == 48.F);
    CHECK(f.body.x == 136.F);
    CHECK(f.body.right() == 934.F);
    CHECK(f.bottomBar.bottom() == 654.F);
    CHECK(f.surface.x == 120.F);
    CHECK(f.surface.right() == 950.F);
    CHECK(f.surface.bottom() == 666.F);
}

TEST_CASE("chrome: no chrome row lies in a system corner, at any window size",
          "[unit][presentation]") {
    for (const foundation::Size s : {foundation::Size{1180, 820}, foundation::Size{820, 1180},
                                     foundation::Size{507, 700}, foundation::Size{720, 480}}) {
        for (const Insets in : {Insets{}, Insets{24, 0, 20, 0}, Insets{0, 0, 0, 0}}) {
            const auto f = screenFrame(s, in, theme());
            for (const auto& corner : cornerZones(s, theme())) {
                CHECK_FALSE(f.topBar.intersects(corner));
                CHECK_FALSE(f.body.intersects(corner));
                CHECK_FALSE(f.bottomBar.intersects(corner));
                CHECK_FALSE(f.strip.intersects(corner));
            }
            CHECK(f.topBar.x >= 96.F);
            CHECK(f.topBar.right() <= s.width - 32.F);
            CHECK(f.topBar.y >= 24.F);
            CHECK(f.bottomBar.bottom() <= s.height - 24.F);
        }
    }
}

TEST_CASE("chrome: card grid fits columns of at least the minimum width", "[unit][presentation]") {
    const auto g = cardGrid(1052, theme());  // 1180 - 96 - 32
    CHECK(g.columns == 4);
    CHECK(g.cardWidth >= 240.F);
    CHECK(cardGrid(200, theme()).columns == 1);
    CHECK(cardGrid(200, theme()).cardWidth == 200.F);
    CHECK(cardGrid(496, theme()).columns == 2);
    CHECK(cardGrid(495, theme()).columns == 1);
}

TEST_CASE("chrome: toolbar overflow drops the highest priority first, right to left",
          "[unit][presentation]") {
    const std::vector<float> w{100, 50, 50, 80, 80};
    const std::vector<int> p{1, 2, 2, 4, 1};
    // All: 360 + 5 gaps of 10 + more 40 = 450.
    CHECK(toolbarFit(w, p, 450, 10, 40) == std::vector<bool>{true, true, true, true, true});
    CHECK(toolbarFit(w, p, 449, 10, 40) == std::vector<bool>{true, true, true, false, true});
    CHECK(toolbarFit(w, p, 359, 10, 40) == std::vector<bool>{true, true, false, false, true});
    // Priority 1 never leaves, even when nothing fits.
    CHECK(toolbarFit(w, p, 0, 10, 40) == std::vector<bool>{true, false, false, false, true});
}

TEST_CASE("chrome: selection bar sits above the selection, else below, inside the bounds",
          "[unit][presentation]") {
    const foundation::Rect bounds{0, 0, 600, 400};
    const foundation::Size bar{200, 44};
    CHECK(selectionBarRect({100, 200, 100, 50}, bar, bounds, 8) ==
          foundation::Rect{50, 148, 200, 44});
    CHECK(selectionBarRect({100, 20, 100, 50}, bar, bounds, 8) ==
          foundation::Rect{50, 78, 200, 44});
    CHECK(selectionBarRect({0, 200, 40, 40}, bar, bounds, 8).x == 0.F);
    CHECK(selectionBarRect({580, 200, 40, 40}, bar, bounds, 8).right() == 600.F);
}

TEST_CASE("chrome: connection state, colours and texts", "[unit][presentation]") {
    using routing::PortStatus;
    CHECK(linkState(PortStatus::unmapped, PortStatus::connected) == LinkState::connected);
    CHECK(linkState(PortStatus::missing, PortStatus::connected) == LinkState::partial);
    CHECK(linkState(PortStatus::missing, PortStatus::unmapped) == LinkState::missing);
    CHECK(linkState(PortStatus::unmapped, PortStatus::unmapped) == LinkState::none);
    CHECK(std::string{linkColourToken(LinkState::connected)} == "color.state.success");
    CHECK(std::string{linkColourToken(LinkState::none)} == "color.text.tertiary");
    CHECK(std::string{portStatusText(PortStatus::missing)} == "Not connected");
    CHECK(shortPortText(routing::EndpointRef{"i", "Keys"}, routing::EndpointRef{"o", "Mac"}) ==
          "Mac");
    CHECK(shortPortText(routing::EndpointRef{"i", "Keys"}, std::nullopt) == "Keys");
    CHECK(shortPortText(std::nullopt, std::nullopt) == "No MIDI port");
}

TEST_CASE("chrome: autosave indicator states", "[unit][presentation]") {
    CHECK(std::string{saveState(false, false).text} == "Saved");
    CHECK(std::string{saveState(true, false).text} == "Saving\xE2\x80\xA6");
    CHECK(std::string{saveState(true, true).text} == "Not saved");
    CHECK(std::string{saveState(false, true).colourToken} == "color.state.error");
}

TEST_CASE("chrome: endpoint picker lists None, a missing choice, names, then the app",
          "[unit][presentation]") {
    using routing::Direction;
    const std::vector<routing::EndpointInfo> eps{
        {{"v", "MidiSurface"}, Direction::output, true},
        {{"b", "Zeta"}, Direction::output, false},
        {{"a", "Alpha"}, Direction::output, false},
        {{"i", "Keys"}, Direction::input, false},
    };
    const auto none = portChoices(eps, Direction::output, std::nullopt);
    REQUIRE(none.size() == 5);
    CHECK(none[0] == PortChoice{std::nullopt, "None", true});
    CHECK(none[1] == PortChoice{routing::allDevices(), "All devices", false});
    CHECK(none[2].label == "Alpha");
    CHECK(none[3].label == "Zeta");
    CHECK(none[4].label == "MidiSurface (this app)");
    CHECK_FALSE(none[4].selected);

    const auto picked = portChoices(eps, Direction::output, routing::EndpointRef{"b", "Zeta"});
    CHECK_FALSE(picked[0].selected);
    CHECK(picked[3].selected);

    const auto missing = portChoices(eps, Direction::input, routing::EndpointRef{"x", "Gone"});
    REQUIRE(missing.size() == 4);
    CHECK(missing[2] ==
          PortChoice{routing::EndpointRef{"x", "Gone"}, "Gone (not connected)", true});
    CHECK(missing[3].label == "Keys");

    // All devices is listed once, selected, never as "(not connected)" (MIDI_SPEC.md §12.6).
    const auto all = portChoices(eps, Direction::output, routing::allDevices());
    REQUIRE(all.size() == 5);
    CHECK(all[1].selected);
    CHECK_FALSE(all[0].selected);
}
