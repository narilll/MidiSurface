// A sceneMorph's slot row in Performance: taps and holds go to the facade, never to the engine.

#include "PresentationFixture.h"

#include "ms/application/Scenes.h"
#include "ms/editing/Commands.h"
#include "ms/model/Operations.h"
#include "ms/presentation/performance/PerformanceSurfaceModel.h"

#include <catch2/catch_test_macros.hpp>

#include <chrono>

using namespace ms;
using namespace ms::presentation;
using namespace std::chrono_literals;
using control_engine::PointerPhase;
using testing::Fixture;

namespace {

struct SceneView : Fixture {
    PerformanceSurfaceModel model{deps()};
    model::ControlId morph;

    SceneView() {
        auto p = model::newProject("T");
        auto c = editing::newControl(*types.find("sceneMorph"), p);
        morph = c.id;
        p.layoutVariants.front().canvasWidth = 400;
        p.layoutVariants.front().canvasHeight = 300;
        p.pages.front() = model::withPlacement(p.pages.front(), p.layoutVariants.front().id, c.id,
                                               {0, 0, 360, 120});
        p.pages.front().controls.push_back(c);
        repository.projects[p.id.value()] = p;
        REQUIRE(facade.openProject(p.id, application::Mode::performance).ok());
        model.setViewport({400, 300});
        (void)model.onFrame();
    }
    void at(PointerPhase phase, float x, float y, control_engine::PointerId id = 1) {
        PointerInput in;
        in.id = id;
        in.phase = phase;
        in.position = {x, y};
        in.time = clock.now();
        in.kind = control_engine::PointerKind::touch;
        model.pointer(in);
    }
    void tap(float x, float y) {
        at(PointerPhase::down, x, y);
        at(PointerPhase::up, x, y);
    }
    [[nodiscard]] std::string selected() const {
        const auto* c =
            model::controlAt(facade.project(), *model::findControl(facade.project(), morph));
        const auto* v = c->props.find("selected");
        return v != nullptr ? std::get<std::string>(*v) : std::string{};
    }
    [[nodiscard]] bool filled(int slot) const {
        return application::findScene(facade.project(), slot) != nullptr;
    }
};

}  // namespace

TEST_CASE("scene slots: a touch in the slot row selects a scene and never touches the control",
          "[unit][presentation]") {
    SceneView v;
    v.at(PointerPhase::down, 20, 30);
    CHECK_FALSE(v.facade.live(v.morph).touched);
    v.at(PointerPhase::move, 200, 100);  // dragging on does not move the crossfader either
    CHECK(v.facade.live(v.morph).positions[0] == 0.0);
    v.at(PointerPhase::up, 200, 100);
    CHECK_FALSE(v.filled(1));  // released outside its slot: no tap
    v.tap(20, 30);
    CHECK(v.filled(1));
    CHECK(v.selected() == "preset-1");
    CHECK_FALSE(v.filled(2));
    CHECK(v.facade.live(v.morph).positions[0] == 0.0);
    v.tap(20, 30);  // the selected slot again
    CHECK(v.selected().empty());
}

TEST_CASE("scene slots: the crossfader row still goes to the engine", "[unit][presentation]") {
    SceneView v;
    v.at(PointerPhase::down, 180, 100);
    CHECK(v.facade.live(v.morph).touched);
    CHECK(v.facade.live(v.morph).positions[0] > 0.4);
    v.at(PointerPhase::up, 180, 100);
    CHECK_FALSE(v.filled(1));
}

TEST_CASE("scene slots: a tap on an end asks for the scene list, the engine never sees it",
          "[unit][presentation]") {
    SceneView v;
    v.tap(20, 30);
    v.tap(60, 30);                      // slots A and B stored
    v.at(PointerPhase::down, 10, 100);  // the left end
    CHECK_FALSE(v.facade.live(v.morph).touched);
    CHECK_FALSE(v.model.takeSceneEndRequest());  // not before the lift
    v.at(PointerPhase::up, 10, 100);
    const auto left = v.model.takeSceneEndRequest();
    REQUIRE(left);
    CHECK_FALSE(left->right);
    CHECK(left->control == v.morph);
    v.tap(350, 100);
    const auto right = v.model.takeSceneEndRequest();
    REQUIRE(right);
    CHECK(right->right);
    CHECK(v.facade.live(v.morph).positions[0] == 0.0);
}

TEST_CASE("scene slots: a hold of the long-press duration on a stored slot asks for Clear once",
          "[unit][presentation]") {
    SceneView v;
    v.tap(20, 30);
    REQUIRE(v.filled(1));
    v.at(PointerPhase::down, 20, 30);
    v.clock.advance(499ms);
    (void)v.model.onFrame();
    CHECK_FALSE(v.model.takeSceneMenuRequest());
    v.clock.advance(1ms);
    (void)v.model.onFrame();
    const auto request = v.model.takeSceneMenuRequest();
    REQUIRE(request);
    CHECK(request->slot == 1);
    CHECK(request->control == v.morph);
    CHECK(request->cell.x == 0.F);
    CHECK_FALSE(v.model.takeSceneMenuRequest());  // once
    v.at(PointerPhase::up, 20, 30);
    CHECK(v.selected() == "preset-1");  // the hold was no tap: the selection stays
}

TEST_CASE("scene slots: a hold on an empty slot does nothing", "[unit][presentation]") {
    SceneView v;
    v.at(PointerPhase::down, 20, 30);
    v.clock.advance(600ms);
    (void)v.model.onFrame();
    v.at(PointerPhase::up, 20, 30);
    CHECK_FALSE(v.model.takeSceneMenuRequest());
    CHECK_FALSE(v.filled(1));
}
