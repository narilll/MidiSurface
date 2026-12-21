#include "ms/presentation/ModelDeps.h"
#include "ms/presentation/editor/BindingEditorModel.h"
#include "ms/presentation/editor/EditorCanvasModel.h"
#include "ms/presentation/editor/InspectorModel.h"
#include "ms/presentation/library/LibraryModel.h"
#include "ms/presentation/paint/DrawList.h"
#include "ms/presentation/paint/PaintInputs.h"
#include "ms/presentation/paint/Painters.h"
#include "ms/presentation/paint/Scene.h"
#include "ms/presentation/performance/PerformanceSurfaceModel.h"

#include <catch2/catch_test_macros.hpp>

#include <type_traits>

using namespace ms::presentation;

namespace {
void paintNothing(const StaticPaintInput& /*in*/, DrawList& /*out*/) {}
}  // namespace

// Test cases of this shared target start with "paint: ", "performance: ", "library: ",
// "editor: " or "contract: ", so each package filters its own with ctest -R.
TEST_CASE("contract: presentation headers compile and the painter registry works",
          "[unit][presentation]") {
    STATIC_REQUIRE(std::is_constructible_v<PerformanceSurfaceModel, ModelDeps>);
    STATIC_REQUIRE(std::is_constructible_v<EditorCanvasModel, ModelDeps>);

    PainterRegistry painters;
    painters.add("knob", ControlPainter{&paintNothing, nullptr, ""});
    REQUIRE(painters.find("knob") != nullptr);
    CHECK(painters.find("fader") == nullptr);

    DrawList list;
    list.commands.emplace_back(draw::Rectangle{{0, 0, 10, 10}, Fill{{1, 2, 3, 255}}});
    CHECK(list == list);
    CHECK(SurfaceScene{} == SurfaceScene{});
}
