// Gesture → position for every builtin type; no bindings, so nothing reaches mapping's stubs.

#include "Rig.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace ms;
using namespace ms::controls::test;
using Catch::Approx;

TEST_CASE("builtin: ten types in registration order with their channels, sizes and capabilities",
          "[unit][controls]") {
    registry::ControlTypeRegistry types;
    control_engine::BehaviorRegistry behaviors;
    controls::registerBuiltinControls(types, behaviors);
    std::vector<std::string> ids;
    for (const auto& t : types.all()) {
        ids.push_back(t.id);
    }
    CHECK(ids == std::vector<std::string>{"knob", "fader", "button", "xyPad", "drumPad", "label",
                                          "group", "keyboard", "padGrid", "sceneMorph"});

    const auto& knob = *types.find("knob");
    CHECK(knob.channels.size() == 1);
    CHECK(knob.defaultSize == registry::SizeRule{88, 106});
    CHECK(knob.minimumSize == registry::SizeRule{56, 74});
    CHECK(registry::effectiveString(knob, {}, "touchMode") == "relative");
    CHECK(registry::effectiveNumber(knob, {}, "displayMax") == 127);
    CHECK(registry::effectiveString(*types.find("fader"), {}, "touchMode") == "absolute");
    const auto& fk = types.find("fader")->styleKeys;
    CHECK(std::find(fk.begin(), fk.end(), "fillOrigin") != fk.end());  // bipolar fader
    CHECK(types.find("button")->channels[0].kind == registry::ChannelKind::binary);
    CHECK(registry::effectiveString(*types.find("button"), {}, "behavior") == "momentary");
    CHECK(types.find("drumPad")->channels[0].kind == registry::ChannelKind::gate);
    const auto& xy = *types.find("xyPad");
    CHECK(xy.channels[0].name == "x");
    CHECK(xy.channels[1].name == "y");
    CHECK(registry::effectiveNumber(xy, {}, "defaultY") == 0.5);
    CHECK(registry::effectiveString(*types.find("label"), {}, "text") == "Label");
    CHECK_FALSE(types.find("label")->touch);
    CHECK(types.find("group")->container);
    CHECK(types.find("group")->channels.empty());
    CHECK(behaviors.find("knob") != nullptr);
    CHECK(behaviors.find("label") == nullptr);
    CHECK(behaviors.find("group") == nullptr);
}

TEST_CASE("knob: relative drag, up and right increase by sensitivity / 200 pt",
          "[unit][controls]") {
    Rig r;
    r.add(control("k", "knob"));
    r.add(control("k2", "knob", {{"sensitivity", 2.0}}));
    r.publish();
    r.down("k", 50, 50);
    CHECK(r.value("k") == 0);  // touch-down does not change the value
    r.move("k", 50, -50);      // 100 pt up
    CHECK(r.value("k") == Approx(0.5));
    r.move("k", 100, -50);  // 50 pt right
    CHECK(r.value("k") == Approx(0.75));
    r.move("k", 100, -500);  // clamped
    CHECK(r.value("k") == 1);
    r.up("k", 100, -500);
    CHECK(r.value("k") == 1);

    r.down("k2", 0, 0);
    r.move("k2", 0, -50);
    CHECK(r.value("k2") == Approx(0.5));
}

TEST_CASE("knob: absolute touch follows the angle and never passes the gap", "[unit][controls]") {
    Rig r;
    r.add(control("k", "knob", {{"touchMode", std::string{"absolute"}}}));
    r.publish();
    const foundation::Size size{88, 104};  // dial centre (44, 44) above the 16 pt value row
    r.down("k", 44, 0, 1, size);           // 12 o'clock
    CHECK(r.value("k") == Approx(0.5));
    r.move("k", 88, 44, 1, size);  // 3 o'clock
    CHECK(r.value("k") == Approx(225.0 / 270.0));
    r.move("k", 48, 88, 1, size);  // into the gap from above 0.5
    CHECK(r.value("k") == 1);
    r.move("k", 0, 60, 1, size);  // out on the low side: still 1
    CHECK(r.value("k") == 1);
    r.move("k", 46, 44, 1, size);  // dead centre: unchanged
    CHECK(r.value("k") == 1);
    r.up("k", 0, 0, 1, size);

    r.down("k", 40, 88, 2, size);  // touch-down in the gap, nearer the start
    CHECK(r.value("k") == 0);
}

TEST_CASE("knob: the mouse drags relatively whatever touchMode says", "[unit][controls]") {
    Rig r;
    r.add(control("k", "knob", {{"touchMode", std::string{"absolute"}}}));
    r.publish();
    r.pointer("k", PointerPhase::down, 44, 0, 7, {88, 106}, PointerKind::mouse);
    CHECK(r.value("k") == 0);
    r.pointer("k", PointerPhase::move, 44, -100, 7, {88, 106}, PointerKind::mouse);
    CHECK(r.value("k") == Approx(0.5));
}

TEST_CASE("fader: absolute along the frame, bottom or left = 0; relative by track length",
          "[unit][controls]") {
    Rig r;
    r.add(control("v", "fader"));
    r.add(control("h", "fader", {{"orientation", std::string{"horizontal"}}}));
    r.add(control("rel", "fader", {{"touchMode", std::string{"relative"}}}));
    r.publish();
    r.down("v", 10, 60, 1, {64, 240});
    CHECK(r.value("v") == Approx(0.75));
    r.move("v", 10, 400, 1, {64, 240});  // left the frame: clamped
    CHECK(r.value("v") == 0);
    r.down("h", 60, 10, 2, {240, 64});
    CHECK(r.value("h") == Approx(0.25));
    r.down("rel", 10, 200, 3, {64, 240});
    CHECK(r.value("rel") == 0);
    r.move("rel", 10, 80, 3, {64, 240});  // 120 pt up of 240
    CHECK(r.value("rel") == Approx(0.5));
}

TEST_CASE("xyPad: y up, the field excludes the label row, one touch only", "[unit][controls]") {
    Rig r;
    r.add(control("xy", "xyPad", {{"label", std::string{"XY"}}}));
    r.publish();
    CHECK(r.value("xy", 0) == 0.5);  // defaults
    CHECK(r.value("xy", 1) == 0.5);
    const foundation::Size size{240, 258};  // field 240 × 240
    r.down("xy", 60, 60, 1, size);
    CHECK(r.value("xy", 0) == Approx(0.25));
    CHECK(r.value("xy", 1) == Approx(0.75));
    r.down("xy", 200, 200, 2, size);  // second touch ignored
    CHECK(r.value("xy", 0) == Approx(0.25));
    r.move("xy", 200, 200, 2, size);
    CHECK(r.value("xy", 0) == Approx(0.25));
    r.up("xy", 0, 0, 1, size);
    CHECK(r.value("xy", 0) == Approx(0.25));  // the puck stays
    CHECK_FALSE(r.engine.live(model::ControlId{"xy"}).touched);
}

TEST_CASE("xyPad: relative drag moves both axes from where they are", "[unit][controls]") {
    Rig r;
    r.add(control("xy", "xyPad", {{"touchMode", std::string{"relative"}}}));
    r.publish();
    r.down("xy", 100, 100, 1, {200, 200});
    CHECK(r.value("xy", 0) == 0.5);
    r.move("xy", 150, 50, 1, {200, 200});
    CHECK(r.value("xy", 0) == Approx(0.75));
    CHECK(r.value("xy", 1) == Approx(0.75));
}

TEST_CASE("button: momentary holds until the last touch, toggle flips, trigger pulses 100 ms",
          "[unit][controls]") {
    Rig r;
    r.add(control("m", "button"));
    r.add(control("t", "button", {{"behavior", std::string{"toggle"}}}));
    r.add(control("tr", "button", {{"behavior", std::string{"trigger"}}}));
    r.publish();

    r.down("m", 0, 0, 1);
    r.down("m", 0, 0, 2);
    CHECK(r.value("m") == 1);
    r.up("m", 0, 0, 1);
    CHECK(r.value("m") == 1);
    r.up("m", 500, 500, 2);  // wherever the touch is
    CHECK(r.value("m") == 0);

    r.down("t", 0, 0, 3);
    r.up("t", 0, 0, 3);
    CHECK(r.value("t") == 1);
    r.down("t", 0, 0, 3);
    CHECK(r.value("t") == 0);
    r.up("t", 0, 0, 3);

    r.down("tr", 0, 0, 4);
    r.up("tr", 0, 0, 4);
    CHECK(r.value("tr") == 1);
    r.clock.advance(99ms);
    (void)r.engine.pullFrame();
    CHECK(r.value("tr") == 1);
    r.clock.advance(1ms);
    const auto frame = r.engine.pullFrame();
    CHECK(r.value("tr") == 0);
    CHECK(frame.changed == std::vector<model::ControlId>{model::ControlId{"tr"}});
}

TEST_CASE("drumPad: 1 at the first touch, 0 only at the last release", "[unit][controls]") {
    Rig r;
    r.add(control("d", "drumPad"));
    r.publish();
    r.down("d", 0, 0, 1);
    r.down("d", 0, 0, 2);
    r.up("d", 0, 0, 1);
    CHECK(r.value("d") == 1);
    r.up("d", 0, 0, 2);
    CHECK(r.value("d") == 0);
}

TEST_CASE("engine: touched from the first down to the last up, reported by pullFrame",
          "[unit][controls]") {
    Rig r;
    r.add(control("k", "knob"));
    r.add(control("f", "fader"));
    r.publish();
    (void)r.engine.pullFrame();  // publish reports every control once
    r.down("k", 0, 0, 1);        // relative: no value change, but the touched visual
    CHECK(r.engine.live(model::ControlId{"k"}).touched);
    CHECK(r.engine.pullFrame().changed == std::vector<model::ControlId>{model::ControlId{"k"}});
    CHECK(r.engine.pullFrame().changed.empty());
    r.down("f", 0, 0, 2);  // five touches at once on five controls are independent
    r.move("f", 0, 50, 2);
    r.move("k", 0, -40, 1);
    CHECK(r.value("k") == Approx(0.2));
    CHECK(r.value("f") == Approx(0.5));
    r.up("k");
    CHECK_FALSE(r.engine.live(model::ControlId{"k"}).touched);
    CHECK(r.engine.live(model::ControlId{"f"}).touched);
}

TEST_CASE("engine: cancelAllPointers releases momentary buttons and clears touched",
          "[unit][controls]") {
    Rig r;
    r.add(control("m", "button"));
    r.add(control("k", "knob"));
    r.publish();
    r.down("m", 0, 0, 1);
    r.down("k", 0, 0, 2);
    r.engine.cancelAllPointers();
    CHECK(r.value("m") == 0);
    CHECK_FALSE(r.engine.live(model::ControlId{"m"}).touched);
    CHECK_FALSE(r.engine.live(model::ControlId{"k"}).touched);
    r.move("k", 0, -100, 2);  // the cancelled pointer is gone
    CHECK(r.value("k") == 0);
}

TEST_CASE("engine: publish keeps values by control and channel, new ones start at default",
          "[unit][controls]") {
    Rig r;
    r.add(control("f", "fader", {{"defaultValue", 0.25}}));
    r.publish();
    CHECK(r.value("f") == 0.25);
    r.down("f", 0, 0, 1, {64, 100});
    r.up("f");
    CHECK(r.value("f") == 1);
    r.add(control("xy", "xyPad", {{"defaultX", 0.1}}));
    r.publish();
    CHECK(r.value("f") == 1);
    CHECK(r.value("xy", 0) == Approx(0.1));
    CHECK(r.value("xy", 1) == 0.5);
    const auto live = r.engine.live(model::ControlId{"xy"});
    CHECK(live.channelCount == 2);
}

TEST_CASE("engine: setPosition presets a value, unknown controls are ignored", "[unit][controls]") {
    Rig r;
    r.add(control("k", "knob"));
    r.add(control("l", "label"));
    r.add(control("g", "group"));
    r.publish();
    (void)r.engine.pullFrame();
    r.engine.setPosition(model::ControlId{"k"}, "value", 0.4);
    r.engine.setPosition(model::ControlId{"nope"}, "value", 0.4);
    CHECK(r.value("k") == Approx(0.4));
    CHECK(r.engine.pullFrame().changed == std::vector<model::ControlId>{model::ControlId{"k"}});
    r.down("l");
    r.down("g");
    r.down("nope");
    CHECK_FALSE(r.engine.live(model::ControlId{"l"}).touched);
    CHECK(r.engine.live(model::ControlId{"nope"}) == control_engine::ControlLive{});
    CHECK(r.engine.live(model::ControlId{"l"}).channelCount == 0);
}

TEST_CASE("engine: children of a group are played like top-level controls", "[unit][controls]") {
    Rig r;
    auto g = control("g", "group");
    g.children.push_back(control("child", "drumPad"));
    r.add(g);
    r.publish();
    r.down("child");
    CHECK(r.value("child") == 1);
}
