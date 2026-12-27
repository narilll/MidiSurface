#include "PresentationFixture.h"

#include "ms/controls/NoteGeometry.h"
#include "ms/editing/Commands.h"
#include "ms/model/Operations.h"
#include "ms/presentation/performance/ArpPanelModel.h"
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
    b.message = model::CcSpec{std::uint8_t{2}, 25};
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

// ---- the keyboard's arpeggiator panel (UI_UX_SPEC.md §7.8)

namespace {

// A project whose only control is a keyboard at (0,0,384,200) on the 400x300 canvas.
struct ArpPerf : Fixture {
    PerformanceSurfaceModel model{deps()};
    model::ControlId kb;

    ArpPerf() {
        auto p = model::newProject("T");
        auto c = editing::newControl(*types.find("keyboard"), p);
        kb = c.id;
        p.layoutVariants.front().canvasWidth = 400;
        p.layoutVariants.front().canvasHeight = 300;
        p.pages.front() = model::withPlacement(p.pages.front(), p.layoutVariants.front().id, c.id,
                                               {0, 0, 384, 200});
        p.pages.front().controls.push_back(c);
        repository.projects[p.id.value()] = p;
        REQUIRE(facade.openProject(p.id, application::Mode::performance).ok());
        model.setViewport({400, 300});
        (void)model.onFrame();
    }
    [[nodiscard]] std::string prop(const char* key) const {
        const auto* c =
            model::controlAt(facade.project(), *model::findControl(facade.project(), kb));
        return registry::effectiveString(*types.find("keyboard"), c->props, key);
    }
    [[nodiscard]] double number(const char* key) const {
        const auto* c =
            model::controlAt(facade.project(), *model::findControl(facade.project(), kb));
        return registry::effectiveNumber(*types.find("keyboard"), c->props, key);
    }
};

}  // namespace

TEST_CASE("arp panel: the more cell sits between ARP and HOLD and the keyboard is wide enough",
          "[unit][presentation]") {
    const auto l = controls::keyboardLayout({332, 120});
    CHECK(l.more.width == 44.F);
    CHECK(l.arp.right() == l.more.x);
    CHECK(l.more.right() == l.hold.x);
    CHECK(l.hold.right() == 332.F);
    CHECK(l.readout.width >= 44.F);
    CHECK(controls::padGridLayout({240, 272}).more.width == 0.F);
    ArpPerf f;
    CHECK(f.types.find("keyboard")->minimumSize.width == 332);
}

TEST_CASE("arp panel: a touch on the more cell asks for the panel, ARP does not",
          "[unit][presentation]") {
    ArpPerf f;
    const auto l = controls::keyboardLayout({384, 200});
    f.model.pointer(input(1, PointerPhase::down, l.arp.x + 5, 5, f.clock));
    f.model.pointer(input(1, PointerPhase::up, l.arp.x + 5, 5, f.clock));
    CHECK_FALSE(f.model.takeArpPanelRequest());
    CHECK(f.facade.live(f.kb).arp);  // ARP toggles as before
    f.model.pointer(input(2, PointerPhase::down, l.more.x + 5, 5, f.clock));
    const auto request = f.model.takeArpPanelRequest();
    REQUIRE(request);
    CHECK(request->control == f.kb);
    CHECK(request->cell.x == l.more.x);
    CHECK(request->cell.width == 44.F);
    CHECK_FALSE(f.model.takeArpPanelRequest());  // taken once
    f.model.pointer(input(2, PointerPhase::up, l.more.x + 5, 5, f.clock));
    CHECK(f.facade.live(f.kb).arp);  // the cell did not toggle ARP
    // a key elsewhere asks for nothing
    f.model.pointer(input(3, PointerPhase::down, 20, 100, f.clock));
    CHECK_FALSE(f.model.takeArpPanelRequest());
}

TEST_CASE("arp panel: taps write the props through the inspector's command, undo covers them",
          "[unit][presentation]") {
    ArpPerf f;
    ArpPanelModel panel{f.deps(), f.kb};
    const auto rows = panel.rows();
    REQUIRE(rows.size() == 3);
    CHECK(rows[0].title == "MODE");
    CHECK(rows[0].options.size() == 5);
    CHECK(rows[0].options[0].active);  // up
    CHECK(rows[0].options[2].label == "Up-Dn");
    CHECK(rows[0].options[3].label == "Played");
    CHECK(rows[0].options[4].label == "Random");
    CHECK(rows[1].title == "RATE");
    CHECK(rows[1].options.size() == 6);
    CHECK(rows[1].options[0].label == "1/32");  // fastest first, labels from the descriptor
    CHECK(rows[1].options[5].label == "1/4");
    CHECK(rows[2].options.size() == 4);

    CHECK(panel.choose(0, 3));
    CHECK(f.prop("arpMode") == "asPlayed");
    CHECK(panel.rows()[0].options[3].active);
    CHECK(panel.rows()[0].options[0].active == false);
    CHECK(panel.choose(1, 4));
    CHECK(f.prop("arpRate") == rows[1].options[4].value);
    CHECK(panel.choose(2, 2));
    CHECK(f.number("arpOctaves") == 3);
    CHECK_FALSE(panel.choose(2, 4));
    CHECK_FALSE(panel.choose(3, 0));

    CHECK(f.facade.canUndo());
    f.facade.undo();
    CHECK(f.number("arpOctaves") == 1);
    CHECK(f.prop("arpRate") == rows[1].options[4].value);  // one tap, one undo step
}

TEST_CASE("arp panel: gate steps by 10 and clamps at 10 and 100", "[unit][presentation]") {
    ArpPerf f;
    ArpPanelModel panel{f.deps(), f.kb};
    CHECK(panel.gateText() == "50 %");
    CHECK(panel.stepGate(1));
    CHECK(panel.gate() == 60);
    for (int i = 0; i < 8; ++i) {
        static_cast<void>(panel.stepGate(1));
    }
    CHECK(panel.gate() == 100);
    CHECK_FALSE(panel.canStepGate(1));
    CHECK_FALSE(panel.stepGate(1));
    CHECK(f.number("arpGate") == 100);
    for (int i = 0; i < 12; ++i) {
        static_cast<void>(panel.stepGate(-1));
    }
    CHECK(panel.gate() == 10);
    CHECK_FALSE(panel.canStepGate(-1));
    CHECK_FALSE(panel.stepGate(-1));
    CHECK(panel.gateText() == "10 %");
}

TEST_CASE("arp panel: a deleted keyboard leaves nothing to show", "[unit][presentation]") {
    ArpPerf f;
    ArpPanelModel panel{f.deps(), model::ControlId{"gone"}};
    CHECK(panel.rows().empty());
    CHECK_FALSE(panel.choose(0, 0));
}

TEST_CASE("arp panel: placement never covers the anchor row", "[unit][presentation]") {
    constexpr float kW = 340;
    constexpr float kFull = 224;
    constexpr float kCompact = 204;
    const auto place = [&](foundation::Rect anchor, foundation::Rect view, float strip) {
        return placeArpPanel(anchor, kW, kFull, kCompact, view, strip);
    };
    // 1180x820: below the cell, right-aligned with it.
    auto r = place({900, 100, 44, 32}, {0, 0, 1180, 820}, 52);
    CHECK_FALSE(r.compact);
    CHECK(r.bounds.y == 132.F);
    CHECK(r.bounds.right() == 944.F);
    CHECK(r.bounds.height == kFull);
    // 480x320: 208 pt below the cell, so the compact panel fits below.
    r = place({300, 80, 44, 32}, {0, 0, 480, 320}, 52);
    CHECK(r.compact);
    CHECK(r.bounds.y == 112.F);
    CHECK(r.bounds.bottom() <= 320.F);
    CHECK(r.bounds.right() == 344.F);
    // Near the bottom of a tall view: above the cell.
    r = place({300, 500, 44, 32}, {0, 0, 480, 600}, 52);
    CHECK_FALSE(r.compact);
    CHECK(r.bounds.bottom() == 500.F);
    // Too small for either: kept below the strip, compact.
    r = place({300, 80, 44, 32}, {0, 0, 480, 200}, 52);
    CHECK(r.compact);
    CHECK(r.bounds.y >= 52.F);
    // Narrow view: width shrinks, x stays inside.
    r = place({250, 100, 44, 32}, {0, 0, 300, 820}, 52);
    CHECK(r.bounds.x >= 0.F);
    CHECK(r.bounds.right() <= 300.F);
}

TEST_CASE("arp panel: the more cell is lit while its panel is open", "[unit][presentation]") {
    ArpPerf f;
    const auto before = f.model.scene().controls[0].drawList;
    f.model.setArpPanelOpen(f.kb);
    (void)f.model.onFrame();
    CHECK_FALSE(f.model.scene().controls[0].drawList == before);
    f.model.setArpPanelOpen(std::nullopt);
    (void)f.model.onFrame();
    CHECK(f.model.scene().controls[0].drawList == before);
}

TEST_CASE("arp panel: exists follows the project", "[unit][presentation]") {
    ArpPerf f;
    CHECK(ArpPanelModel{f.deps(), f.kb}.exists());
    CHECK_FALSE(ArpPanelModel{f.deps(), model::ControlId{"gone"}}.exists());
}

TEST_CASE("arp panel: closing the project leaves nothing to read or write",
          "[unit][presentation]") {
    ArpPerf f;
    ArpPanelModel panel{f.deps(), f.kb};
    REQUIRE(panel.exists());
    REQUIRE(f.facade.closeProject().ok());
    CHECK_FALSE(panel.exists());
    CHECK(panel.rows().empty());
    CHECK_FALSE(panel.stepGate(1));
    CHECK_FALSE(panel.choose(0, 0));
    CHECK(panel.gate() == 50);
}
