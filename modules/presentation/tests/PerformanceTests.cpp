#include "PresentationFixture.h"

#include "ms/presentation/performance/PerformanceSurfaceModel.h"

#include <catch2/catch_test_macros.hpp>

#include <chrono>

using namespace ms;
using namespace ms::presentation;
using namespace std::chrono_literals;
using control_engine::PointerPhase;
using testing::Fixture;

namespace {

PointerInput input(control_engine::PointerId id, PointerPhase phase, float x, float y,
                   const foundation::Clock& clock) {
    PointerInput in;
    in.id = id;
    in.phase = phase;
    in.position = {x, y};
    in.time = clock.now();
    in.kind = control_engine::PointerKind::touch;
    return in;
}

// Opens a project in Performance Mode and builds the first scene.
struct Perf : Fixture {
    PerformanceSurfaceModel model{deps()};

    explicit Perf(std::size_t pages = 1) {
        repository.projects["demo"] = testing::makeProject("demo", "Demo", pages);
        REQUIRE(facade.openProject(model::ProjectId{"demo"}, application::Mode::performance).ok());
        model.setViewport({400, 300});
        (void)model.onFrame();
    }
    [[nodiscard]] bool touched(const char* id) const {
        return facade.live(model::ControlId{id}).touched;
    }
};

}  // namespace

// ---- exit hold: needs only the clock ----

TEST_CASE("performance: exit progress follows the hold and the early release shows the hint 2 s",
          "[unit][presentation]") {
    Fixture f;
    PerformanceSurfaceModel model{f.deps()};
    CHECK(model.exitProgress() == 0.F);
    model.exitDown();
    f.clock.advance(500ms);
    CHECK(model.exitProgress() == 0.5F);
    CHECK_FALSE(model.showExitHint());
    f.clock.advance(250ms);
    model.exitUp();
    CHECK(model.exitProgress() == 0.F);
    CHECK(model.showExitHint());
    f.clock.advance(1999ms);
    CHECK(model.showExitHint());
    f.clock.advance(1ms);
    CHECK_FALSE(model.showExitHint());
}

TEST_CASE("performance: a second exitDown while holding is ignored", "[unit][presentation]") {
    Fixture f;
    PerformanceSurfaceModel model{f.deps()};
    model.exitDown();
    f.clock.advance(600ms);
    model.exitDown();
    CHECK(model.exitProgress() == 0.6F);
}

TEST_CASE("performance: connectionSummary and connectionProblem", "[unit][presentation]") {
    Fixture f;
    PerformanceSurfaceModel const model{f.deps()};
    // The All devices default with no device listed: missing (MIDI_SPEC.md §12.6).
    CHECK(model.connectionSummary() == "All devices \xE2\x86\x92 All devices");
    CHECK(model.connectionProblem());
}

// ---- behaviour through the real AppFacade ----

// UX-NOTE-03: a device event replaces the port text for motion.duration.toastInfo (3000 ms).
TEST_CASE("performance: the capsule shows a device event for 3 s", "[unit][presentation]") {
    Perf p;
    CHECK(p.model.capsuleText() == "All devices");
    p.ports.plug({{"9", "Drums"}, routing::Direction::output, false});
    CHECK(p.model.capsuleText() == "Drums connected");
    p.clock.advance(2999ms);
    CHECK(p.model.capsuleText() == "Drums connected");
    p.clock.advance(1ms);
    CHECK(p.model.capsuleText() == "All devices");
}

TEST_CASE("performance: exit hold completes at 1000 ms, not at 999 ms", "[unit][presentation]") {
    Perf p;
    p.model.exitDown();
    p.clock.advance(999ms);
    (void)p.model.onFrame();
    CHECK(p.facade.mode() == application::Mode::performance);
    p.clock.advance(1ms);
    CHECK(p.model.exitProgress() == 1.F);
    CHECK(p.facade.mode() == application::Mode::performance);  // only the next onFrame acts
    CHECK(p.model.onFrame());
    CHECK(p.facade.mode() == application::Mode::edit);
}

TEST_CASE("performance: release after the hold but before onFrame still enters Edit Mode",
          "[unit][presentation]") {
    Perf p;
    p.model.exitDown();
    p.clock.advance(1100ms);
    p.model.exitUp();
    CHECK_FALSE(p.model.showExitHint());
    (void)p.model.onFrame();
    CHECK(p.facade.mode() == application::Mode::edit);
}

TEST_CASE("performance: early release stays in Performance Mode", "[unit][presentation]") {
    Perf p;
    p.model.exitDown();
    p.clock.advance(400ms);
    p.model.exitUp();
    p.clock.advance(2000ms);
    (void)p.model.onFrame();
    CHECK(p.facade.mode() == application::Mode::performance);
}

TEST_CASE("performance: the projects hold completes at 1000 ms and opens the Library",
          "[unit][presentation]") {
    Perf p;
    using Hold = PerformanceSurfaceModel::HoldTarget;
    p.model.exitDown(Hold::projects);
    CHECK(p.model.exitProgress(Hold::edit) == 0.F);
    p.clock.advance(500ms);
    CHECK(p.model.exitProgress(Hold::projects) == 0.5F);
    p.clock.advance(499ms);
    (void)p.model.onFrame();
    CHECK(p.facade.mode() == application::Mode::performance);
    p.clock.advance(1ms);
    CHECK(p.model.onFrame());
    CHECK(p.facade.mode() == application::Mode::library);
}

TEST_CASE("performance: an early release of the projects hold warns only on its label",
          "[unit][presentation]") {
    Perf p;
    using Hold = PerformanceSurfaceModel::HoldTarget;
    p.model.exitDown(Hold::projects);
    p.clock.advance(400ms);
    p.model.exitUp();
    CHECK(p.model.showExitHint(Hold::projects));
    CHECK_FALSE(p.model.showExitHint(Hold::edit));
    p.clock.advance(2000ms);
    (void)p.model.onFrame();
    CHECK(p.facade.mode() == application::Mode::performance);
}

TEST_CASE("performance: two pointers on two controls stay independent", "[unit][presentation]") {
    Perf p;
    REQUIRE_FALSE(p.model.scene().controls.empty());
    p.model.pointer(input(1, PointerPhase::down, 60, 60, p.clock));    // knob k0
    p.model.pointer(input(2, PointerPhase::down, 230, 100, p.clock));  // fader f0
    CHECK(p.touched("k0"));
    CHECK(p.touched("f0"));
    p.model.pointer(input(1, PointerPhase::up, 60, 40, p.clock));
    CHECK_FALSE(p.touched("k0"));
    CHECK(p.touched("f0"));
    p.model.pointer(input(2, PointerPhase::cancel, 230, 100, p.clock));
    CHECK_FALSE(p.touched("f0"));
}

TEST_CASE("performance: a drag leaving the control keeps the pointer bound",
          "[unit][presentation]") {
    Perf p;
    p.model.pointer(input(1, PointerPhase::down, 60, 60, p.clock));
    p.model.pointer(input(1, PointerPhase::move, 230, 100, p.clock));  // over the fader
    CHECK(p.touched("k0"));
    CHECK_FALSE(p.touched("f0"));
    p.model.pointer(input(1, PointerPhase::move, 390, 290, p.clock));  // over nothing
    CHECK(p.touched("k0"));
    p.model.pointer(input(1, PointerPhase::up, 390, 290, p.clock));
    CHECK_FALSE(p.touched("k0"));
}

TEST_CASE("performance: a down outside every control is ignored", "[unit][presentation]") {
    Perf p;
    p.model.pointer(input(1, PointerPhase::down, 380, 290, p.clock));
    p.model.pointer(input(1, PointerPhase::move, 60, 60, p.clock));  // unbound: still ignored
    CHECK_FALSE(p.touched("k0"));
    CHECK_FALSE(p.touched("f0"));
}

TEST_CASE("performance: tabs appear with two pages and selectTab switches the page",
          "[unit][presentation]") {
    Perf const single;
    CHECK(single.model.tabs().empty());

    Perf p{2};
    const std::vector<PerformanceSurfaceModel::Tab> expected{{"Page 1", true, 1},
                                                             {"Page 2", false, 2}};
    CHECK(p.model.tabs() == expected);
    p.model.selectTab(1);
    CHECK(p.facade.currentPage() == 1);
    const std::vector<PerformanceSurfaceModel::Tab> after{{"Page 1", false, 1},
                                                          {"Page 2", true, 2}};
    CHECK(p.model.tabs() == after);
    p.model.selectTab(7);  // out of range: ignored
    CHECK(p.facade.currentPage() == 1);
}

TEST_CASE("performance: a tab switch releases the pointers of the old page",
          "[unit][presentation]") {
    Perf p{2};
    p.model.pointer(input(1, PointerPhase::down, 60, 60, p.clock));
    REQUIRE(p.touched("k0"));
    p.model.selectTab(1);
    CHECK_FALSE(p.touched("k0"));
}

TEST_CASE("performance: onFrame reports a scene change once", "[unit][presentation]") {
    Perf p;
    CHECK_FALSE(p.model.onFrame());
    p.model.pointer(input(1, PointerPhase::down, 60, 60, p.clock));
    CHECK(p.model.onFrame());
    CHECK_FALSE(p.model.onFrame());
}

// ---- R2-07: wheel ----

TEST_CASE("performance: wheel outside every control does nothing", "[unit][presentation]") {
    Perf f;
    control_engine::WheelEvent wheel;
    wheel.deltaY = -10;
    f.model.wheel({380, 280}, wheel);
    CHECK(f.facade.live(model::ControlId{"k0"}).positions[0] == 0.0);
}

TEST_CASE("performance: wheel on a knob changes its value", "[unit][presentation]") {
    Perf f;
    const auto before = f.facade.live(model::ControlId{"k0"}).positions[0];
    control_engine::WheelEvent wheel;
    wheel.deltaY = -20;  // up
    wheel.timestamp = f.clock.now();
    f.model.wheel({70, 70}, wheel);
    CHECK(f.facade.live(model::ControlId{"k0"}).positions[0] > before);
}

// ---- UX-PERF-18: scribble strip ----

TEST_CASE("performance: the scribble strip shows the last touched control and its binding",
          "[unit][presentation]") {
    Perf p;
    CHECK_FALSE(p.model.scribble().has_value());
    auto project = p.facade.project();
    model::Binding b;
    b.source = "value";
    b.message = model::CcSpec{2, 25};
    project.pages[0].controls[0].bindings.push_back(b);
    project.pages[0].controls[0].name = "Macro 3";
    REQUIRE(p.facade.openProjectFromMemory(project, application::Mode::performance).ok());
    (void)p.model.onFrame();

    p.model.pointer(input(1, PointerPhase::down, 60, 60, p.clock));  // knob k0
    p.model.pointer(input(1, PointerPhase::move, 60, 20, p.clock));
    auto s = p.model.scribble();
    REQUIRE(s.has_value());
    CHECK(s->legend == "Macro 3");
    CHECK(s->binding == "CH2 CC25");
    CHECK(s->touched);
    CHECK(s->value != "0");  // follows the drag
    CHECK(s->value ==
          formatValue(p.facade.live(model::ControlId{"k0"}).positions[0], 0, 127, 0, ""));

    p.model.pointer(input(2, PointerPhase::down, 230, 100, p.clock));  // fader f0: newest wins
    CHECK(p.model.scribble()->legend == "f0");
    CHECK(p.model.scribble()->binding.empty());
    p.model.pointer(input(1, PointerPhase::up, 60, 20, p.clock));  // the older one: no effect
    CHECK(p.model.scribble()->touched);
}

TEST_CASE("performance: the scribble strip holds 1.5 s after release, then clears",
          "[unit][presentation]") {
    Perf p;
    p.model.pointer(input(1, PointerPhase::down, 60, 60, p.clock));
    p.clock.advance(5000ms);  // held long: still shown
    REQUIRE(p.model.scribble().has_value());
    p.model.pointer(input(1, PointerPhase::up, 60, 60, p.clock));
    CHECK_FALSE(p.model.scribble()->touched);
    p.clock.advance(1499ms);
    CHECK(p.model.scribble().has_value());
    p.clock.advance(1ms);
    CHECK_FALSE(p.model.scribble().has_value());
}

TEST_CASE("performance: a wheel sets the scribble strip and a page switch clears it",
          "[unit][presentation]") {
    Perf p{2};
    control_engine::WheelEvent wheel;
    wheel.deltaY = -20;
    wheel.timestamp = p.clock.now();
    p.model.wheel({70, 70}, wheel);
    REQUIRE(p.model.scribble().has_value());
    CHECK(p.model.scribble()->legend == "k0");
    CHECK_FALSE(p.model.scribble()->touched);
    p.model.selectTab(1);
    CHECK_FALSE(p.model.scribble().has_value());
}
