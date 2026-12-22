#include "ms/controls/BuiltinControls.h"
#include "ms/design/Theme.h"
#include "ms/presentation/paint/Scene.h"

#include <catch2/catch_test_macros.hpp>

using namespace ms::presentation;
using namespace ms::model;
namespace reg = ms::registry;

namespace {

reg::PropertyDescriptor prop(std::string key, reg::PropertyType type, PropertyValue def) {
    return reg::PropertyDescriptor{std::move(key), "", type, std::move(def), 0, 0, 0, {}};
}

// Hand-written definitions so the scene is tested without WP-05.
reg::ControlTypeRegistry localTypes() {
    reg::ControlTypeRegistry r;
    using PT = reg::PropertyType;
    (void)r.add(
        {"knob",
         "Knob",
         {{"value", reg::ChannelKind::continuous}},
         {prop("label", PT::string, std::string{}), prop("displayMin", PT::number, 0.0),
          prop("displayMax", PT::number, 127.0), prop("decimals", PT::integer, std::int64_t{0}),
          prop("unit", PT::string, std::string{}), prop("defaultValue", PT::number, 0.0)},
         {},
         {88, 106},
         {56, 74},
         true,
         false});
    (void)r.add({"button",
                 "Button",
                 {{"value", reg::ChannelKind::binary}},
                 {prop("label", PT::string, std::string{}),
                  prop("behavior", PT::enumeration, std::string{"momentary"}),
                  prop("defaultValue", PT::integer, std::int64_t{0})},
                 {},
                 {88, 56},
                 {44, 44},
                 true,
                 false});
    (void)r.add(
        {"xyPad",
         "XY pad",
         {{"x", reg::ChannelKind::continuous}, {"y", reg::ChannelKind::continuous}},
         {prop("label", PT::string, std::string{}), prop("displayMinX", PT::number, 0.0),
          prop("displayMaxX", PT::number, 127.0), prop("displayMinY", PT::number, 0.0),
          prop("displayMaxY", PT::number, 127.0), prop("decimals", PT::integer, std::int64_t{0}),
          prop("defaultX", PT::number, 0.5), prop("defaultY", PT::number, 0.5)},
         {},
         {240, 258},
         {120, 138},
         true,
         false});
    return r;
}

Control control(const char* id, const char* type, std::string name) {
    Control c;
    c.id = ControlId{id};
    c.type = type;
    c.name = std::move(name);
    return c;
}

Project project(std::vector<Control> controls,
                std::vector<std::pair<ControlId, Placement>> placements) {
    Project p;
    p.layoutVariants.push_back(
        LayoutVariant{LayoutVariantId{"default"}, "Default", 1024, 768, FitMode::contain, {}});
    Page page;
    page.id = PageId{"page-1"};
    page.controls = std::move(controls);
    page.layouts.emplace_back(LayoutVariantId{"default"}, PageLayout{std::move(placements)});
    p.pages.push_back(std::move(page));
    return p;
}

struct Fixture {
    reg::ControlTypeRegistry types = localTypes();
    ms::design::ResolvedTheme theme = ms::design::builtinDark();
    PainterRegistry painters = [] {
        PainterRegistry r;
        registerBuiltinPainters(r);
        return r;
    }();
    SceneRequest request(const Project& p) const {
        SceneRequest r;
        r.project = &p;
        r.viewport = {1024, 768};
        r.types = &types;
        r.theme = &theme;
        r.painters = &painters;
        return r;
    }
};

}  // namespace

TEST_CASE("paint: buildScene of an empty request is empty", "[unit][presentation]") {
    const SceneRequest none;
    CHECK(buildScene(none) == SurfaceScene{});
}

TEST_CASE("paint: buildScene frames a two-control page", "[unit][presentation]") {
    Control knob = control("knob-1", "knob", "Cutoff");
    knob.props = knob.props.with("label", std::string{"Cut"});
    Control button = control("button-1", "button", "Go");
    button.props =
        button.props.with("label", std::string{"Go"}).with("behavior", std::string{"toggle"});
    button.style.color = "palette.green";
    const Project p = project({knob, button}, {{ControlId{"knob-1"}, {100, 100, 88, 106}},
                                               {ControlId{"button-1"}, {300, 100, 88, 56}}});
    Fixture const f;
    auto req = f.request(p);
    req.live = [](const ControlId& id) {
        LiveInput in;
        in.position = {id.value() == "knob-1" ? 0.5F : 1.F, 0.F};
        return in;
    };
    const auto scene = buildScene(req);

    CHECK(scene.background == f.theme.colour("color.surface.base"));
    REQUIRE(scene.controls.size() == 2);
    CHECK(scene.controls[0].id == ControlId{"knob-1"});
    CHECK(scene.controls[0].frame == ms::foundation::Rect{100, 100, 88, 106});
    CHECK(scene.controls[1].id == ControlId{"button-1"});
    CHECK(scene.controls[1].frame == ms::foundation::Rect{300, 100, 88, 56});

    const auto knobText = toText(scene.controls[0].drawList);
    CHECK(knobText.starts_with("rect 0 0 88 106 fill #121211\n"));
    CHECK(knobText.find("arc 44 54 r33.12 -2.36 0 stroke #FFB224 5.76") !=
          std::string::npos);  // default amber; dial between legend and value rows
    CHECK(knobText.find("\"64\" 13 medium mono #938E83") !=
          std::string::npos);  // 63.5 -> 64, value face, tertiary at rest
    CHECK(knobText.find("\"CUT\" 12 semibold +0.08em") != std::string::npos);  // printed legend

    const auto buttonText = toText(scene.controls[1].drawList);
    CHECK(buttonText.find("rrect 0 0 88 56 r3 fill #3DD68C") !=
          std::string::npos);                               // on: palette.green.base
    CHECK(buttonText.find("stroke") == std::string::npos);  // no border when on
    CHECK(buttonText.find("\"GO\" 12 semibold +0.08em #121211 center") !=
          std::string::npos);  // onColor
}

TEST_CASE("paint: buildScene draws the XY readout and falls back to defaults",
          "[unit][presentation]") {
    Control const xy = control("xy-1", "xyPad", "Filter");
    const Project p = project({xy}, {{ControlId{"xy-1"}, {0, 0, 240, 258}}});
    Fixture const f;
    auto scene = buildScene(f.request(p));  // empty live: defaults 0.5 / 0.5
    REQUIRE(scene.controls.size() == 1);
    CHECK(toText(scene.controls[0].drawList).find("\"X64 Y64\"") != std::string::npos);

    auto req = f.request(p);
    req.live = [](const ControlId&) {
        LiveInput in;
        in.position = {0.5F, 1.F};
        return in;
    };
    scene = buildScene(req);
    CHECK(toText(scene.controls[0].drawList).find("\"X64 Y127\"") != std::string::npos);

    Control wide = xy;
    wide.props = wide.props.with("displayMaxX", 100000.0);  // does not fit 4 glyphs: percent
    const Project q = project({wide}, {{ControlId{"xy-1"}, {0, 0, 240, 258}}});
    scene = buildScene(f.request(q));
    CHECK(toText(scene.controls[0].drawList).find("\"X50 Y50\"") != std::string::npos);
}

TEST_CASE("paint: buildScene draws a group's children over its fill", "[unit][presentation]") {
    reg::ControlTypeRegistry types;
    ms::control_engine::BehaviorRegistry behaviors;
    ms::controls::registerBuiltinControls(types, behaviors);
    Control group = control("group-1", "group", "Strip");
    group.props = group.props.with("label", std::string{"Strip"});
    group.children.push_back(control("knob-1", "knob", "Gain"));
    const Project p = project({group}, {{ControlId{"group-1"}, {0, 0, 320, 240}},
                                        {ControlId{"knob-1"}, {16, 32, 88, 106}}});
    Fixture const f;
    auto req = f.request(p);
    req.types = &types;
    const auto scene = buildScene(req);
    REQUIRE(scene.controls.size() == 2);
    CHECK(scene.controls[0].id == ControlId{"group-1"});  // container first
    CHECK(toText(scene.controls[0].drawList).find("\"STRIP\"") != std::string::npos);
    CHECK(scene.controls[1].frame == ms::foundation::Rect{16, 32, 88, 106});
    // a `ruled` group (the default) has no fill: the child's backdrop stays the base surface
    CHECK(toText(scene.controls[1].drawList).starts_with("rect 0 0 88 106 fill #121211\n"));
}

TEST_CASE("paint: scaleDrawing paints at canvas size and scales the whole control",
          "[unit][presentation]") {
    Control knob = control("knob-1", "knob", "Cutoff");
    knob.props = knob.props.with("label", std::string{"Cutoff"});
    const Project p = project({knob}, {{ControlId{"knob-1"}, {100, 100, 88, 106}}});
    Fixture const f;
    auto req = f.request(p);
    req.viewport = {512, 384};  // half the 1024 x 768 canvas
    const auto plain = buildScene(req);
    CHECK(plain.drawScale == 1.F);
    CHECK(toText(plain.controls[0].drawList).starts_with("rect 0 0 44 53 fill"));

    req.scaleDrawing = true;  // Edit Mode: legends and rows shrink with the canvas
    const auto scaled = buildScene(req);
    CHECK(scaled.drawScale == 0.5F);
    CHECK(scaled.controls[0].frame == ms::foundation::Rect{50, 50, 44, 53});  // hit testing
    CHECK(scaled.bleed == 2.F);  // the held ring, (2 + 2) pt at half size
    const auto text = toText(scaled.controls[0].drawList);
    CHECK(text.starts_with("rect 0 0 88 106 fill"));                  // the canvas-size drawing
    CHECK(text.find("\"CUTOFF\" 12 semibold") != std::string::npos);  // not cut to fit 44 pt
}

TEST_CASE("paint: an XY pad prints its axis bindings under the field", "[unit][presentation]") {
    Control xy = control("xy-1", "xyPad", "Filter");
    Binding x;
    x.source = "x";
    x.message = CcSpec{2, 31};
    Binding y = x;
    y.source = "y";
    y.message = CcSpec{2, 32};
    xy.bindings = {x, y};
    const Project p = project({xy}, {{ControlId{"xy-1"}, {0, 0, 240, 258}}});
    Fixture const f;
    const auto text = toText(buildScene(f.request(p)).controls[0].drawList);
    CHECK(text.find("\"X \xC2\xB7 CC31\" 11 medium mono #938E83 left") != std::string::npos);
    CHECK(text.find("\"Y \xC2\xB7 CC32\" 11 medium mono #938E83 right") != std::string::npos);
}

TEST_CASE("paint: a page background sets the colour and carries the image",
          "[unit][presentation]") {
    Project p = project({}, {});
    Fixture const f;
    CHECK(buildScene(f.request(p)).background == f.theme.colour("color.surface.base"));
    CHECK(buildScene(f.request(p)).backdrop.image == nullptr);

    p.pages[0].background.color = "#336699";
    CHECK(buildScene(f.request(p)).background == ms::design::Rgba{0x33, 0x66, 0x99, 255});

    p.pages[0].background.image = std::make_shared<const std::string>("AAECAw==");
    p.pages[0].background.fit = BackgroundFit::stretch;
    p.pages[0].background.dim = 0.5;
    const auto scene = buildScene(f.request(p));
    CHECK(scene.backdrop.image == p.pages[0].background.image);  // shared, not copied
    CHECK(scene.backdrop.fit == BackgroundFit::stretch);
    CHECK(scene.backdrop.dimColour.a == 128);
}
