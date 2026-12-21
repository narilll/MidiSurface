#include "ms/layout/Layout.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace ms;
using Catch::Approx;

namespace {

model::Control ctl(const char* id, std::vector<model::Control> children = {}) {
    model::Control c;
    c.id = model::ControlId{id};
    c.type = "group";
    c.children = std::move(children);
    return c;
}

model::Project makeProject(model::FitMode fit) {
    model::Project p;
    p.layoutVariants.push_back(
        {model::LayoutVariantId{"v"}, "V", 1000, 500, fit, model::GridSpec{}});
    model::Page page;
    page.controls = {ctl("a", {ctl("child")}), ctl("b"), ctl("unplaced")};
    page.layouts.emplace_back(model::LayoutVariantId{"v"},
                              model::PageLayout{{{model::ControlId{"a"}, {100, 100, 400, 300}},
                                                 {model::ControlId{"child"}, {10, 20, 50, 60}},
                                                 {model::ControlId{"b"}, {200, 150, 100, 100}}}});
    p.pages.push_back(std::move(page));
    return p;
}

const model::LayoutVariantId kV{"v"};

}  // namespace

TEST_CASE("layout: contain keeps aspect and centres", "[unit][layout]") {
    const auto l = layout::resolvePage(makeProject(model::FitMode::contain), 0, kV, {2000, 2000});
    CHECK(l.scaleX == Approx(2));
    CHECK(l.scaleY == Approx(2));
    CHECK(l.canvasRect == foundation::Rect{0, 500, 2000, 1000});
    const auto& a = l.controls.at(0);
    CHECK(a.frame == foundation::Rect{200, 700, 800, 600});
}

TEST_CASE("layout: stretch fills the viewport", "[unit][layout]") {
    const auto l = layout::resolvePage(makeProject(model::FitMode::stretch), 0, kV, {2000, 1500});
    CHECK(l.scaleX == Approx(2));
    CHECK(l.scaleY == Approx(3));
    CHECK(l.canvasRect == foundation::Rect{0, 0, 2000, 1500});
    CHECK(l.controls.at(0).frame == foundation::Rect{200, 300, 800, 900});
}

TEST_CASE("layout: nested children are relative, order is pre-order, unplaced omitted",
          "[unit][layout]") {
    const auto l = layout::resolvePage(makeProject(model::FitMode::contain), 0, kV, {1000, 500});
    REQUIRE(l.controls.size() == 3);
    CHECK(l.controls[0].id == model::ControlId{"a"});
    CHECK(l.controls[1].id == model::ControlId{"child"});
    CHECK(l.controls[2].id == model::ControlId{"b"});
    CHECK(l.controls[0].depth == 0);
    CHECK(l.controls[1].depth == 1);
    CHECK(l.controls[1].frame == foundation::Rect{110, 120, 50, 60});
}

TEST_CASE("layout: bad page or variant gives an empty layout", "[unit][layout]") {
    const auto p = makeProject(model::FitMode::contain);
    CHECK(layout::resolvePage(p, 1, kV, {100, 100}).controls.empty());
    CHECK(layout::resolvePage(p, 0, model::LayoutVariantId{"x"}, {100, 100}) ==
          layout::ResolvedLayout{});
}

TEST_CASE("layout: hit test returns the topmost control", "[unit][layout]") {
    const auto l = layout::resolvePage(makeProject(model::FitMode::contain), 0, kV, {1000, 500});
    CHECK(layout::hitTest(l, {115, 125}) == model::ControlId{"child"});  // over a
    CHECK(layout::hitTest(l, {400, 350}) == model::ControlId{"a"});      // a only
    CHECK(layout::hitTest(l, {250, 200}) == model::ControlId{"b"});      // b drawn after a
    CHECK_FALSE(layout::hitTest(l, {10, 10}).has_value());
}

TEST_CASE("layout: toCanvas inverts the fit", "[unit][layout]") {
    const auto l = layout::resolvePage(makeProject(model::FitMode::contain), 0, kV, {2000, 2000});
    const auto p = layout::toCanvas(l, {200, 700});
    CHECK(p.x == Approx(100));
    CHECK(p.y == Approx(100));
}

TEST_CASE("layout: snapToGrid rounds to the nearest multiple", "[unit][layout]") {
    CHECK(layout::snapToGrid(13, 8) == 16);
    CHECK(layout::snapToGrid(11, 8) == 8);
    CHECK(layout::snapToGrid(12, 8) == 16);
    CHECK(layout::snapToGrid(-3, 8) == 0);
    CHECK(layout::snapToGrid(-5, 8) == -8);
    CHECK(layout::snapToGrid(13, 0) == 13);
}

TEST_CASE("layout: a page without a layout for the variant has no controls, others are skipped",
          "[unit][layout]") {
    auto p = makeProject(model::FitMode::contain);
    p.layoutVariants.push_back(
        {model::LayoutVariantId{"w"}, "W", 100, 100, model::FitMode::contain, model::GridSpec{}});
    const auto w = layout::resolvePage(p, 0, model::LayoutVariantId{"w"}, {100, 100});
    CHECK(w.controls.empty());
    CHECK(w.canvasRect == foundation::Rect{0, 0, 100, 100});
    // the variant is found behind another one, and so is the page layout
    p.pages[0].layouts.insert(p.pages[0].layouts.begin(),
                              {model::LayoutVariantId{"w"}, model::PageLayout{}});
    CHECK(layout::resolvePage(p, 0, kV, {1000, 500}).controls.size() == 3);
}

TEST_CASE("layout: a variant without a canvas gives an empty layout", "[unit][layout]") {
    auto p = makeProject(model::FitMode::contain);
    p.layoutVariants[0].canvasWidth = 0;
    CHECK(layout::resolvePage(p, 0, kV, {100, 100}) == layout::ResolvedLayout{});
    p.layoutVariants[0].canvasWidth = 100;
    p.layoutVariants[0].canvasHeight = 0;
    CHECK(layout::resolvePage(p, 0, kV, {100, 100}) == layout::ResolvedLayout{});
}

TEST_CASE("layout: toCanvas on a collapsed viewport gives the origin", "[unit][layout]") {
    const auto l = layout::resolvePage(makeProject(model::FitMode::contain), 0, kV, {0, 0});
    CHECK(layout::toCanvas(l, {5, 5}) == foundation::Point{});
    auto s = layout::resolvePage(makeProject(model::FitMode::stretch), 0, kV, {0, 500});
    CHECK(layout::toCanvas(s, {5, 5}) == foundation::Point{});
    s = layout::resolvePage(makeProject(model::FitMode::stretch), 0, kV, {1000, 0});
    CHECK(layout::toCanvas(s, {5, 5}) == foundation::Point{});
}
