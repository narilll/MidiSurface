#include "ms/model/Operations.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <memory>
#include <string>

using namespace ms::model;

namespace {

Control knob(std::string id) {
    Control c;
    c.id = ControlId{std::move(id)};
    c.type = "knob";
    return c;
}

// One page, controls "a" (group) with child "b", and "c"; variant 1024x768.
Project sample() {
    Project p = newProject("T");
    Control a = knob("a");
    a.type = "group";
    a.children.push_back(knob("b"));
    p.pages[0].controls = {a, knob("c")};
    const LayoutVariantId v{"default"};
    p.pages[0] = withPlacement(p.pages[0], v, ControlId{"a"}, {10, 10, 200, 200});
    p.pages[0] = withPlacement(p.pages[0], v, ControlId{"b"}, {5, 5, 50, 50});
    p.pages[0] = withPlacement(p.pages[0], v, ControlId{"c"}, {300, 10, 60, 60});
    return p;
}

bool has(const ms::foundation::Error& e, const std::string& code, const std::string& path = {}) {
    return std::any_of(e.issues.begin(), e.issues.end(), [&](const auto& i) {
        return i.code == code && (path.empty() || i.path == path);
    });
}

}  // namespace

TEST_CASE("model: newProject is valid and has the documented shape", "[unit][model]") {
    const Project p = newProject("Demo");
    CHECK(p.meta.name == "Demo");
    CHECK(p.defaults.port == LogicalPortId{"main"});
    REQUIRE(p.layoutVariants.size() == 1);
    CHECK(p.layoutVariants[0].canvasWidth == 1024);
    CHECK(p.pages[0].id == PageId{"page-1"});
    CHECK(validateProject(p).ok());
    CHECK(projectWarnings(p).size() == 1);  // W_PAGE_LAYOUT_MISSING
    CHECK(projectWarnings(p)[0].code == "W_PAGE_LAYOUT_MISSING");
}

TEST_CASE("model: newProjectId is a lower-case UUID v4", "[unit][model]") {
    const auto id = newProjectId().value();
    REQUIRE(id.size() == 36);
    CHECK(id[14] == '4');
    CHECK(std::string{"89ab"}.find(id[19]) != std::string::npos);
    CHECK(id != newProjectId().value());
    CHECK(std::none_of(id.begin(), id.end(), [](char ch) { return ch >= 'A' && ch <= 'Z'; }));
}

TEST_CASE("model: newId", "[unit][model]") {
    CHECK(newId("knob", [](std::string_view) { return false; }) == "knob-1");
    CHECK(newId("knob", [](std::string_view s) { return s != "knob-3"; }) == "knob-3");
}

TEST_CASE("model: queries", "[unit][model]") {
    const Project p = sample();
    const auto path = findControl(p, ControlId{"b"});
    REQUIRE(path);
    CHECK(path->page == 0);
    CHECK(path->indices == std::vector<std::size_t>{0, 0});
    CHECK(controlAt(p, *path)->id == ControlId{"b"});
    CHECK_FALSE(findControl(p, ControlId{"zz"}));
    CHECK(controlAt(p, ControlPath{0, {5}}) == nullptr);

    std::string order;
    for (const auto* c : controlsInDrawOrder(p.pages[0])) {
        order += c->id.value();
    }
    CHECK(order == "abc");

    const LayoutVariantId v{"default"};
    CHECK(placementOf(p.pages[0], v, ControlId{"c"})->x == 300);
    CHECK_FALSE(placementOf(p.pages[0], v, ControlId{"zz"}));
    CHECK_FALSE(placementOf(p.pages[0], LayoutVariantId{"other"}, ControlId{"c"}));
}

TEST_CASE("model: withPlacement replaces; withControl replaces; originals untouched",
          "[unit][model]") {
    const Project p = sample();
    const Project& original = p;
    const LayoutVariantId v{"default"};
    const Page page = withPlacement(p.pages[0], v, ControlId{"c"}, {1, 2, 3, 4});
    CHECK(placementOf(page, v, ControlId{"c"})->width == 3);
    CHECK(page.layouts[0].second.placements.size() == 3);

    Control renamed = *controlAt(p, *findControl(p, ControlId{"b"}));
    renamed.name = "B";
    const Project q = withControl(p, *findControl(p, ControlId{"b"}), renamed);
    CHECK(controlAt(q, *findControl(q, ControlId{"b"}))->name == "B");
    CHECK(p == original);
}

TEST_CASE("model: withoutControl removes children and placements", "[unit][model]") {
    const Project p = sample();
    const Project q = withoutControl(p, *findControl(p, ControlId{"a"}));
    CHECK_FALSE(findControl(q, ControlId{"a"}));
    CHECK_FALSE(findControl(q, ControlId{"b"}));
    CHECK(q.pages[0].layouts[0].second.placements.size() == 1);
    CHECK(validateProject(q).ok());
    CHECK(findControl(p, ControlId{"b"}));
    CHECK(withoutControl(p, ControlPath{0, {9}}) == p);
}

TEST_CASE("model: withoutControl drops the removed controls' preset entries", "[unit][model]") {
    Project p = sample();
    p.presets = {Preset{"s1",
                        "One",
                        {PresetEntry{ControlId{"a"}, {}}, PresetEntry{ControlId{"b"}, {}},
                         PresetEntry{ControlId{"c"}, {{"value", 0.5}}}}}};
    const Project q = withoutControl(p, *findControl(p, ControlId{"a"}));  // a and its child b
    REQUIRE(q.presets.size() == 1);
    CHECK(q.presets[0].values == std::vector<PresetEntry>{p.presets[0].values[2]});
    const Project r = withoutControl(p, *findControl(p, ControlId{"b"}));  // a nested control
    CHECK(findControl(r, ControlId{"a"}));
    CHECK_FALSE(findControl(r, ControlId{"b"}));
    CHECK(r.presets[0].values.size() == 2);
}

TEST_CASE("model: a page background compares its image by content", "[unit][model]") {
    PageBackground a;
    CHECK(a.empty());
    a.image = std::make_shared<const std::string>("");
    CHECK(a.empty());  // an empty image is none
    PageBackground b;
    b.image = std::make_shared<const std::string>("aGk=");
    CHECK_FALSE(b.empty());
    PageBackground c = b;
    c.image = std::make_shared<const std::string>("aGk=");  // the same bytes, another pointer
    CHECK(b == c);
    c.image = std::make_shared<const std::string>("b3RoZXI=");
    CHECK_FALSE(b == c);
    CHECK_FALSE(b == PageBackground{});  // an image against none
    c = b;
    c.color = "#112233";
    CHECK_FALSE(b == c);
    PageBackground colourOnly;
    colourOnly.color = "#112233";
    CHECK_FALSE(colourOnly.empty());
}

TEST_CASE("model: validateProject accepts the sample", "[unit][model]") {
    CHECK(validateProject(sample()).ok());
    CHECK(projectWarnings(sample()).empty());
}

TEST_CASE("model: E_DUPLICATE_ID", "[unit][model]") {
    Project p = sample();
    p.pages[0].controls[1].id = ControlId{"b"};  // clashes with the child
    auto r = validateProject(p);
    REQUIRE_FALSE(r.ok());
    CHECK(has(r.error(), "E_DUPLICATE_ID", "/pages/0/controls/1/id"));

    p = sample();
    p.ports.push_back(p.ports[0]);
    CHECK(has(validateProject(p).error(), "E_DUPLICATE_ID", "/ports/1/id"));

    p = sample();
    p.pages[0].controls[1].bindings = {
        Binding{BindingId{"x"}, "value", Direction::out, CcSpec{{}, 1}, {}},
        Binding{BindingId{"x"}, "value", Direction::out, CcSpec{{}, 2}, {}}};
    CHECK(has(validateProject(p).error(), "E_DUPLICATE_ID", "/pages/0/controls/1/bindings/1/id"));
}

TEST_CASE("model: E_REF_PORT", "[unit][model]") {
    Project p = sample();
    p.defaults.port = LogicalPortId{"nope"};
    CHECK(has(validateProject(p).error(), "E_REF_PORT", "/defaults/port"));
}

TEST_CASE("model: E_REF_VARIANT", "[unit][model]") {
    Project p = sample();
    p.pages[0].layouts.emplace_back(LayoutVariantId{"ghost"}, PageLayout{});
    CHECK(has(validateProject(p).error(), "E_REF_VARIANT", "/pages/0/layouts/ghost"));
}

TEST_CASE("model: E_REF_CONTROL", "[unit][model]") {
    Project p = sample();
    p.pages[0] =
        withPlacement(p.pages[0], LayoutVariantId{"default"}, ControlId{"ghost"}, {0, 0, 5, 5});
    CHECK(has(validateProject(p).error(), "E_REF_CONTROL",
              "/pages/0/layouts/default/placements/ghost"));
}

TEST_CASE("model: E_PLACEMENT_OUT_OF_BOUNDS", "[unit][model]") {
    Project p = sample();
    p.pages[0] =
        withPlacement(p.pages[0], LayoutVariantId{"default"}, ControlId{"c"}, {1000, 0, 100, 10});
    CHECK(has(validateProject(p).error(), "E_PLACEMENT_OUT_OF_BOUNDS",
              "/pages/0/layouts/default/placements/c"));

    p = sample();  // child outside its container (200x200)
    p.pages[0] =
        withPlacement(p.pages[0], LayoutVariantId{"default"}, ControlId{"b"}, {190, 0, 50, 50});
    CHECK(has(validateProject(p).error(), "E_PLACEMENT_OUT_OF_BOUNDS",
              "/pages/0/layouts/default/placements/b"));

    p = sample();  // exactly the canvas edge passes
    p.pages[0] =
        withPlacement(p.pages[0], LayoutVariantId{"default"}, ControlId{"c"}, {964, 708, 60, 60});
    CHECK(validateProject(p).ok());
}

TEST_CASE("model: E_PLACEMENT_PARENT_MISSING", "[unit][model]") {
    Project p = sample();
    auto& placements = p.pages[0].layouts[0].second.placements;
    std::erase_if(placements, [](const auto& e) { return e.first == ControlId{"a"}; });
    auto r = validateProject(p);
    REQUIRE_FALSE(r.ok());
    CHECK(has(r.error(), "E_PLACEMENT_PARENT_MISSING", "/pages/0/layouts/default/placements/b"));
}

TEST_CASE("model: E_NESTING_TOO_DEEP", "[unit][model]") {
    auto chain = [](int levels) {  // top-level group plus `levels` nested groups
        Control inner = knob("g0");
        for (int i = 1; i <= levels; ++i) {
            Control outer = knob("g" + std::to_string(i));
            outer.children.push_back(inner);
            inner = outer;
        }
        Project p = newProject("N");
        p.pages[0].controls = {inner};
        return p;
    };
    CHECK(validateProject(chain(8)).ok());  // 8 ancestors for the innermost
    auto r = validateProject(chain(9));
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().issues[0].code == "E_NESTING_TOO_DEEP");
}

TEST_CASE("model: failure carries every issue", "[unit][model]") {
    Project p = sample();
    p.defaults.port = LogicalPortId{"nope"};
    p.pages[0].controls[1].id = ControlId{"b"};
    const auto r = validateProject(p);
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().issues.size() >= 2);
    CHECK(r.error().category == ms::foundation::ErrorCategory::validation);
}

TEST_CASE("model: warnings W_CONTROL_UNPLACED and W_PAGE_LAYOUT_MISSING", "[unit][model]") {
    Project p = sample();
    p.pages[0].controls.push_back(knob("d"));
    auto w = projectWarnings(p);
    REQUIRE(w.size() == 1);
    CHECK(w[0].code == "W_CONTROL_UNPLACED");
    CHECK(w[0].path == "/pages/0/controls/2");
    CHECK(w[0].severity == ms::foundation::IssueSeverity::warning);
    CHECK(validateProject(p).ok());  // warnings never fail

    p.layoutVariants.push_back({LayoutVariantId{"tall"}, "Tall", 100, 200, FitMode::contain, {}});
    w = projectWarnings(p);
    CHECK(std::any_of(w.begin(), w.end(), [](const auto& i) {
        return i.code == "W_PAGE_LAYOUT_MISSING" && i.path == "/pages/0/layouts/tall";
    }));
}
