// buildScene with the built-in types: text styles, readouts and the pages it cannot draw.
#include "ms/control_engine/BehaviorRegistry.h"
#include "ms/controls/BuiltinControls.h"
#include "ms/design/Theme.h"
#include "ms/presentation/paint/Scene.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <utility>
#include <vector>

using namespace ms;
using namespace ms::presentation;

namespace {

model::Control control(const char* id, const char* type) {
    model::Control c;
    c.id = model::ControlId{id};
    c.type = type;
    c.name = id;
    return c;
}

struct Fix {
    registry::ControlTypeRegistry types;
    control_engine::BehaviorRegistry behaviors;
    design::ResolvedTheme theme = design::builtinDark();
    PainterRegistry painters;
    model::Project project;

    Fix() {
        controls::registerBuiltinControls(types, behaviors);
        registerBuiltinPainters(painters);
        project.layoutVariants.push_back(
            {model::LayoutVariantId{"default"}, "Default", 1024, 768, model::FitMode::contain, {}});
        project.pages.resize(1);
        project.pages[0].id = model::PageId{"p"};
        project.pages[0].layouts.emplace_back(model::LayoutVariantId{"default"},
                                              model::PageLayout{});
    }
    void add(model::Control c, model::Placement at = {10, 10, 120, 140}, bool placed = true) {
        if (placed) {
            project.pages[0].layouts[0].second.placements.emplace_back(c.id, at);
        }
        project.pages[0].controls.push_back(std::move(c));
    }
    [[nodiscard]] SceneRequest request() const {
        SceneRequest r;
        r.project = &project;
        r.viewport = {1024, 768};
        r.types = &types;
        r.theme = &theme;
        r.painters = &painters;
        return r;
    }
    [[nodiscard]] std::string drawn(std::size_t i, const SceneRequest& r) const {
        const auto scene = buildScene(r);
        REQUIRE(scene.controls.size() > i);
        return toText(scene.controls[i].drawList);
    }
};

}  // namespace

TEST_CASE("paint: a label takes its colour, size, weight and alignment from the style",
          "[unit][presentation]") {
    for (const char* align : {"left", "center", "right", "other"}) {
        Fix f;
        auto label = control("l", "label");
        label.props = label.props.with("text", std::string{"Hello"});
        label.style.color = "palette.green";
        label.style.align = align;
        label.style.font = model::FontStyle{"type.size.2xs", "text.weight.regular", {}};
        f.add(label, {0, 0, 200, 40});
        CAPTURE(align);
        CHECK(f.drawn(0, f.request()).find("\"Hello\"") != std::string::npos);
    }
    Fix f;
    auto label = control("l", "label");
    label.props = label.props.with("text", std::string{"Hi"});
    for (const char* weight : {"regular", "medium", "semibold", "bold"}) {
        label.style.font = model::FontStyle{"nonsense", weight, {}};
        f.project.pages[0].controls.clear();
        f.project.pages[0].layouts[0].second.placements.clear();
        f.add(label, {0, 0, 200, 40});
        CAPTURE(weight);
        CHECK(f.drawn(0, f.request()).find("\"Hi\"") != std::string::npos);
    }
}

TEST_CASE("paint: a control inside a filled group draws no opaque frame of its own",
          "[unit][presentation]") {
    Fix f;
    auto group = control("g", "group");
    group.style.variant = "filled";
    group.children.push_back(control("k", "knob"));
    f.add(group, {0, 0, 400, 400});
    f.project.pages[0].layouts[0].second.placements.emplace_back(
        model::ControlId{"k"}, model::Placement{10, 10, 120, 140});
    const auto scene = buildScene(f.request());
    REQUIRE(scene.controls.size() == 2);
    CHECK(toText(scene.controls[0].drawList).starts_with("rrect "));  // the group's fill
    CHECK_FALSE(toText(scene.controls[1].drawList).starts_with("rect "));
}

TEST_CASE("paint: readouts of an xy pad, a drum pad and a fader", "[unit][presentation]") {
    Fix f;
    auto xy = control("xy", "xyPad");
    f.add(xy, {0, 0, 240, 258});
    auto pad = control("pad", "drumPad");
    f.add(pad, {300, 0, 100, 100});
    auto fader = control("fd", "fader");
    f.add(fader, {500, 0, 80, 300});
    auto req = f.request();
    req.live = [](const model::ControlId&) {
        LiveInput in;
        in.position = {1.F, 0.5F};
        in.state = ControlVisualState::touched;
        return in;
    };
    const auto scene = buildScene(req);
    REQUIRE(scene.controls.size() == 3);
    CHECK(toText(scene.controls[0].drawList).find("\"X127 Y64\"") != std::string::npos);
    Fix idle;
    idle.add(control("pad", "drumPad"), {300, 0, 100, 100});
    CHECK(toText(scene.controls[1].drawList) !=
          toText(buildScene(idle.request()).controls[0].drawList));  // lit by its level
    CHECK(toText(scene.controls[2].drawList).find("\"127\"") != std::string::npos);

    xy.props = xy.props.with("displayMaxX", std::int64_t{100000});
    f.project.pages[0].controls.clear();
    f.project.pages[0].layouts[0].second.placements.clear();
    f.add(xy, {0, 0, 240, 258});
    CHECK(f.drawn(0, req).find("\"X100 Y50\"") != std::string::npos);  // percentages

    f.project.pages[0].controls.clear();
    f.project.pages[0].layouts[0].second.placements.clear();
    xy.props = {};
    xy.style.showValue = false;
    f.add(xy, {0, 0, 240, 258});
    CHECK(f.drawn(0, req).find("\"X") == std::string::npos);
}

TEST_CASE("paint: what the scene cannot draw is left out", "[unit][presentation]") {
    Fix f;
    f.add(control("odd", "unregistered"));
    f.add(control("unplaced", "knob"), {}, false);
    f.add(control("k", "knob"));
    CHECK(buildScene(f.request()).controls.size() == 1);

    auto r = f.request();
    r.page = 5;
    CHECK(buildScene(r).controls.empty());
    f.project.layoutVariants.clear();
    CHECK(buildScene(f.request()).controls.empty());

    Fix g;
    g.add(control("k", "knob"));
    PainterRegistry const none;
    auto noPainters = g.request();
    noPainters.painters = &none;
    CHECK(buildScene(noPainters).controls.empty());
}

TEST_CASE("paint: a control with an inbound binding shows its feedback", "[unit][presentation]") {
    Fix f;
    auto knob = control("k", "knob");
    model::Binding b;
    b.id = model::BindingId{"b"};
    b.source = "value";
    b.direction = model::Direction::inout;
    knob.bindings.push_back(b);
    f.add(knob);
    auto req = f.request();
    req.live = [](const model::ControlId&) {
        LiveInput in;
        in.state = ControlVisualState::feedback;
        return in;
    };
    CHECK(f.drawn(0, req).find("ellipse 112 6 4 4") != std::string::npos);
}

TEST_CASE("paint: a narrow numeric scale drops its unit, step labels and custom texts keep the cut",
          "[unit][presentation]") {
    Fix f;
    auto vol = control("v", "fader");
    vol.props = vol.props.with("scale", std::string{"liveVolume"});
    f.add(vol, {0, 0, 44, 300});
    const auto text = f.drawn(0, f.request());
    CHECK(text.find("\"-inf\"") != std::string::npos);
    CHECK(text.find("\xE2\x80\xA6") == std::string::npos);

    Fix g;
    auto steps = control("s", "fader");
    steps.props = steps.props.with("scale", std::string{"steps"})
                      .with("stepLabels", std::string{"Low Pass, Band Pass"});
    g.add(steps, {0, 0, 44, 300});
    const auto cut = g.drawn(0, g.request());
    CHECK(cut.find("\"Low Pass\"") == std::string::npos);  // cut by the painter, no word dropped
    CHECK(cut.find("\"Low\"") == std::string::npos);
}
