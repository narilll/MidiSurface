// sceneMorph: geometry and the crossfader gesture (owner's scenes).

#include "Rig.h"

#include "ms/controls/SceneGeometry.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace ms;
using namespace ms::controls;
using namespace ms::controls::test;
using Catch::Approx;

namespace {
const foundation::Size kSize{
    360, 120};  // slot row 0-76, crossfader row 76-120, track x 44-316, travel 54-306
}

TEST_CASE("sceneMorph geometry: slot row on top, crossfader row below", "[unit][controls]") {
    const auto l = sceneMorphLayout(kSize);
    CHECK(l.slots == foundation::Rect{0, 0, 360, 76});
    CHECK(l.endLeft == foundation::Rect{0, 76, 44, 44});  // 44 pt touch targets
    CHECK(l.track == foundation::Rect{44, 76, 272, 44});
    CHECK(l.crossfader == foundation::Rect{54, 76, 252, 44});  // the thumb stays off the ends
    CHECK(l.endRight == foundation::Rect{316, 76, 44, 44});
    CHECK(sceneSlotRect(kSize, 8, 3) == foundation::Rect{135, 0, 45, 76});
}

TEST_CASE("sceneMorph geometry: slotAt maps the slot row only", "[unit][controls]") {
    CHECK(sceneSlotAt(kSize, 8, {1, 1}) == 0);
    CHECK(sceneSlotAt(kSize, 8, {140, 70}) == 3);
    CHECK(sceneSlotAt(kSize, 8, {359, 10}) == 7);
    CHECK(sceneSlotAt(kSize, 4, {359, 10}) == 3);
    CHECK_FALSE(sceneSlotAt(kSize, 8, {100, 80}));  // the crossfader row
    CHECK_FALSE(sceneSlotAt(kSize, 8, {-1, 10}));
    CHECK_FALSE(sceneSlotAt(kSize, 8, {400, 10}));
}

TEST_CASE("sceneMorph geometry: endAt maps the two end pickers only", "[unit][controls]") {
    CHECK(sceneEndAt(kSize, {10, 100}) == false);
    CHECK(sceneEndAt(kSize, {350, 80}) == true);
    CHECK_FALSE(sceneEndAt(kSize, {180, 100}));
    CHECK_FALSE(sceneEndAt(kSize, {10, 30}));  // the slot row
}

TEST_CASE("sceneMorph: a drag from the track moves the crossfader like an absolute fader",
          "[unit][controls]") {
    Rig r;
    r.add(control("m", "sceneMorph"));
    r.publish();
    r.down("m", 180, 100, 1, kSize);
    CHECK(r.value("m") == Approx(0.5));
    r.move("m", 54 + 63, 20, 1, kSize);  // y may leave the row during the drag
    CHECK(r.value("m") == Approx(0.25));
    r.move("m", 500, 100, 1, kSize);
    CHECK(r.value("m") == 1.0);
    r.up("m", 500, 100, 1, kSize);
    CHECK(r.value("m") == 1.0);
}

TEST_CASE("sceneMorph: a pointer that starts in the slot row or on a label does not move it",
          "[unit][controls]") {
    Rig r;
    r.add(control("m", "sceneMorph"));
    r.publish();
    r.down("m", 100, 30, 1, kSize);
    r.move("m", 200, 100, 1, kSize);  // drags into the track: still ignored
    r.up("m", 200, 100, 1, kSize);
    CHECK(r.value("m") == 0);
    r.down("m", 10, 100, 2, kSize);  // the "A" label
    CHECK(r.value("m") == 0);
}

TEST_CASE("sceneMorph: the wheel moves the crossfader; the registry checks the scene ids",
          "[unit][controls]") {
    Rig r;
    r.add(control("m", "sceneMorph"));
    r.publish();
    control_engine::WheelEvent w;
    w.deltaY = -3;  // up
    r.engine.wheel(model::ControlId{"m"}, w);
    CHECK(r.value("m") > 0);

    const auto* def = r.types.find("sceneMorph");
    const auto& props = r.project.pages[0].controls[0].props;
    CHECK(registry::effectiveString(*def, props, "sceneA") == "preset-1");
    CHECK(registry::effectiveString(*def, props, "sceneB") == "preset-2");
    CHECK(registry::effectiveString(*def, props, "selected").empty());
    CHECK(registry::descriptor(*def, "selected")->hidden);
    for (const auto& [id, good] : {std::pair{"", true}, {"preset-3", true}, {"bad id!", false}}) {
        model::Project p = r.project;
        p.pages[0].controls[0].props.entries = {{"selected", std::string{id}}};
        bool ok = true;
        for (const auto& issue : registry::validate(p, r.types)) {
            ok = ok && issue.code != "E_PATTERN";
        }
        CHECK(ok == good);
    }
}
