#include "ms/presentation/paint/DrawList.h"
#include "ms/presentation/paint/PaintInputs.h"
#include "ms/presentation/paint/Painters.h"

#include <catch2/catch_test_macros.hpp>

using namespace ms::presentation;

namespace {
void paintNothing(const StaticPaintInput& /*in*/, DrawList& /*out*/) {}
}  // namespace

// Test cases of this shared target start with "paint: ", "performance: ", "library: ",
// "editor: " or "contract: ", so each package filters its own with ctest -R.
TEST_CASE("contract: presentation headers compile and the painter registry works",
          "[unit][presentation]") {
    PainterRegistry painters;
    painters.add("knob", ControlPainter{&paintNothing, nullptr, ""});
    REQUIRE(painters.find("knob") != nullptr);
    CHECK(painters.find("fader") == nullptr);

    DrawList list;
    list.commands.emplace_back(draw::Rectangle{{0, 0, 10, 10}, Fill{{1, 2, 3, 255}}});
    CHECK(list == list);
}
