#include "ms/model/Operations.h"
#include "ms/registry/ControlTypeRegistry.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>

using namespace ms::registry;
using namespace ms::model;

namespace {

ControlTypeRegistry types() {
    ControlTypeRegistry r;
    ControlTypeDefinition knob;
    knob.id = "knob";
    knob.displayName = "Knob";
    knob.channels = {{"value", ChannelKind::continuous}};
    knob.properties = {
        {"label", "Label", PropertyType::string, std::string{}, 0, 0, 5, {}},
        {"decimals", "Decimals", PropertyType::integer, std::int64_t{0}, 0, 3, 0, {}},
        {"sensitivity", "Sensitivity", PropertyType::number, 1.0, 0.1, 4.0, 0, {}},
        {"invert", "Invert", PropertyType::boolean, false, 0, 0, 0, {}},
        {"mode",
         "Mode",
         PropertyType::enumeration,
         std::string{"absolute"},
         0,
         0,
         0,
         {"absolute", "relative"}},
    };
    knob.styleKeys = {"color", "showValue"};
    (void)r.add(knob);
    ControlTypeDefinition label;
    label.id = "label";
    label.displayName = "Label";
    (void)r.add(label);
    ControlTypeDefinition group;
    group.id = "group";
    group.displayName = "Group";
    group.container = true;
    (void)r.add(group);
    return r;
}

Project with(Control c) {
    Project p = newProject("T");
    p.pages[0].controls = {std::move(c)};
    return p;
}

Control knobWith(PropertyBag props) {
    Control c;
    c.id = ControlId{"k"};
    c.type = "knob";
    c.props = std::move(props);
    return c;
}

std::vector<ms::foundation::ValidationIssue> run(const Control& c) {
    return validate(with(c), types());
}

bool only(const std::vector<ms::foundation::ValidationIssue>& v, const char* code,
          const char* path) {
    return v.size() == 1 && v[0].code == code && v[0].path == path;
}

}  // namespace

TEST_CASE("registry: a valid control passes", "[unit][registry]") {
    Control c = knobWith(PropertyBag{}
                             .with("label", std::string{"Cut"})
                             .with("decimals", std::int64_t{2})
                             .with("sensitivity", 1.5)
                             .with("invert", true)
                             .with("mode", std::string{"relative"}));
    c.style.color = "palette.amber";
    c.bindings = {Binding{BindingId{"b1"}, "value", Direction::out, CcSpec{{}, 1}, {}}};
    CHECK(run(c).empty());
}

TEST_CASE("registry: E_TYPE_NOT_SUPPORTED", "[unit][registry]") {
    Control c = knobWith({});
    c.type = "encoder";
    CHECK(only(run(c), "E_TYPE_NOT_SUPPORTED", "/pages/0/controls/0/type"));
}

TEST_CASE("registry: E_UNKNOWN_KEY for props", "[unit][registry]") {
    CHECK(only(run(knobWith(PropertyBag{}.with("steps", std::int64_t{4}))), "E_UNKNOWN_KEY",
               "/pages/0/controls/0/props/steps"));
}

TEST_CASE("registry: E_TYPE", "[unit][registry]") {
    CHECK(only(run(knobWith(PropertyBag{}.with("invert", std::int64_t{1}))), "E_TYPE",
               "/pages/0/controls/0/props/invert"));
    CHECK(only(run(knobWith(PropertyBag{}.with("decimals", 1.5))), "E_TYPE",
               "/pages/0/controls/0/props/decimals"));
    CHECK(run(knobWith(PropertyBag{}.with("decimals", 2.0))).empty());
    CHECK(only(run(knobWith(PropertyBag{}.with("label", true))), "E_TYPE",
               "/pages/0/controls/0/props/label"));
}

TEST_CASE("registry: E_ENUM", "[unit][registry]") {
    CHECK(only(run(knobWith(PropertyBag{}.with("mode", std::string{"wild"}))), "E_ENUM",
               "/pages/0/controls/0/props/mode"));
}

TEST_CASE("registry: E_RANGE", "[unit][registry]") {
    CHECK(only(run(knobWith(PropertyBag{}.with("decimals", std::int64_t{4}))), "E_RANGE",
               "/pages/0/controls/0/props/decimals"));
    CHECK(only(run(knobWith(PropertyBag{}.with("sensitivity", 0.05))), "E_RANGE",
               "/pages/0/controls/0/props/sensitivity"));
    CHECK(run(knobWith(PropertyBag{}.with("sensitivity", std::int64_t{2}))).empty());
}

TEST_CASE("registry: E_LENGTH", "[unit][registry]") {
    CHECK(only(run(knobWith(PropertyBag{}.with("label", std::string{"toolong"}))), "E_LENGTH",
               "/pages/0/controls/0/props/label"));
}

TEST_CASE("registry: style keys and colour", "[unit][registry]") {
    Control c = knobWith({});
    c.style.icon = "x";
    CHECK(only(run(c), "E_UNKNOWN_KEY", "/pages/0/controls/0/style/icon"));
    c = knobWith({});
    c.style.color = "#ff0000";
    CHECK(only(run(c), "E_PATTERN", "/pages/0/controls/0/style/color"));
}

TEST_CASE("registry: E_SOURCE_UNKNOWN", "[unit][registry]") {
    Control c = knobWith({});
    c.bindings = {Binding{BindingId{"b1"}, "x", Direction::out, CcSpec{{}, 1}, {}}};
    CHECK(only(run(c), "E_SOURCE_UNKNOWN", "/pages/0/controls/0/bindings/0/source"));
}

TEST_CASE("registry: bindings only on types with channels", "[unit][registry]") {
    Control c;
    c.id = ControlId{"l"};
    c.type = "label";
    c.bindings = {Binding{BindingId{"b1"}, "value", Direction::out, CcSpec{{}, 1}, {}}};
    CHECK(only(run(c), "E_UNKNOWN_KEY", "/pages/0/controls/0/bindings"));
}

TEST_CASE("registry: children only on containers, checked recursively", "[unit][registry]") {
    Control child = knobWith(PropertyBag{}.with("bogus", true));
    child.id = ControlId{"c"};
    Control parent;
    parent.id = ControlId{"p"};
    parent.type = "label";
    parent.children = {child};
    auto issues = run(parent);
    CHECK(std::any_of(issues.begin(), issues.end(), [](const auto& i) {
        return i.code == "E_UNKNOWN_KEY" && i.path == "/pages/0/controls/0/children";
    }));
    parent.type = "group";
    CHECK(only(run(parent), "E_UNKNOWN_KEY", "/pages/0/controls/0/children/0/props/bogus"));
}
