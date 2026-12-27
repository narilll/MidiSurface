// Scenes of a sceneMorph control in Performance: slot taps, overwrite and delete, the morph.

#include "FacadeRig.h"

#include "ms/application/Scenes.h"
#include "ms/editing/Commands.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace ms;
using namespace ms::application;
using Catch::Approx;

namespace {

const model::ControlId kMorph{"scenes-1"};
const model::ControlId kFader{"fader-1"};   // CC 7
const model::ControlId kFader2{"fader-2"};  // pitch bend

struct SceneRig : Rig {
    explicit SceneRig(bool inGroup = false) {
        auto project = createFixtureProject();
        const model::Control morph{
            kMorph,   "sceneMorph",
            "Scenes", {},
            {},       {fixture::binding("crossfader", model::Direction::inout, fixture::cc(20))},
            {}};
        if (inGroup) {
            model::Control group{
                model::ControlId{"group-1"}, "group", "Group", {}, {}, {}, {morph}};
            const auto variant = project.layoutVariants.front().id;
            project = editing::AddControlCommand(project.pages.front().id, group, variant,
                                                 {0, 560, 400, 160})
                          .apply(project)
                          .value();
            auto& layout = project.pages.front().layouts.front().second;
            layout.placements.emplace_back(kMorph, model::Placement{0, 0, 360, 120});
        } else {
            project =
                editing::AddControlCommand(project.pages.front().id, morph,
                                           project.layoutVariants.front().id, {0, 640, 360, 120})
                    .apply(project)
                    .value();
        }
        const auto opened = app->openProjectFromMemory(project, Mode::performance);
        INFO((opened.ok() ? std::string{} : opened.error().code + ": " + opened.error().message));
        REQUIRE(opened.ok());
    }

    void inbound(std::uint8_t cc, std::uint8_t value) {
        deliver({0xB0, cc, value});
        app->frame();
    }
    void fader(std::uint8_t value) { inbound(7, value); }
    void crossfader(std::uint8_t value) { inbound(20, value); }
    [[nodiscard]] double position(const model::ControlId& id) const {
        return app->live(id).positions[0];
    }
    [[nodiscard]] std::size_t faderMessages() const {
        std::size_t n = 0;
        for (const auto& m : sender.sent) {
            n += m.bytes.size() == 3 && m.bytes[0] == 0xB0 && m.bytes[1] == 7 ? 1 : 0;
        }
        return n;
    }
    // Stores fader value 0 in slot 1 and 127 in slot 2, A = 1, B = 2.
    void twoScenes() {
        fader(0);
        REQUIRE(app->sceneTap(kMorph, 1));
        fader(127);
        REQUIRE(app->sceneTap(kMorph, 2));
        crossfader(127);
        REQUIRE(app->sceneTap(kMorph, 1));  // at 1 -> sceneA
        crossfader(0);
        REQUIRE(app->sceneTap(kMorph, 2));  // at 0 -> sceneB
        sender.sent.clear();
    }
};

std::string prop(const SceneRig& rig, const char* key) {
    const auto path = model::findControl(rig.app->project(), kMorph);
    const auto* c = model::controlAt(rig.app->project(), *path);
    const auto* v = c->props.find(key);
    return v != nullptr ? std::get<std::string>(*v) : std::string{};
}

}  // namespace

TEST_CASE("scenes: tapping an empty slot stores the snapshot as preset-k; undo removes it",
          "[unit][application]") {
    SceneRig rig;
    rig.fader(127);
    CHECK(findScene(rig.app->project(), 3) == nullptr);
    REQUIRE(rig.app->sceneTap(kMorph, 3));
    const auto* scene = findScene(rig.app->project(), 3);
    REQUIRE(scene != nullptr);
    CHECK(scene->id == "preset-3");
    CHECK(scene->name == "Scene 3");
    CHECK(scene->values == rig.app->project().presets.front().values);
    bool found = false;
    for (const auto& e : scene->values) {
        if (e.control == kFader) {
            found = true;
            CHECK(e.values.front().second == Approx(1.0));
        }
        CHECK(e.control != kMorph);  // the crossfader is not part of a scene
    }
    CHECK(found);
    rig.app->undo();
    CHECK(findScene(rig.app->project(), 3) == nullptr);
}

TEST_CASE("scenes: tapping a filled slot assigns the side farther from the crossfader",
          "[unit][application]") {
    SceneRig rig;
    REQUIRE(rig.app->sceneTap(kMorph, 1));
    rig.crossfader(0);
    REQUIRE(rig.app->sceneTap(kMorph, 1));
    CHECK(prop(rig, "sceneB") == "preset-1");
    CHECK(prop(rig, "sceneA").empty());
    rig.crossfader(127);
    REQUIRE(rig.app->sceneTap(kMorph, 1));
    CHECK(prop(rig, "sceneA") == "preset-1");
    CHECK(farSceneProp(0.5) == std::string{"sceneA"});
    CHECK(farSceneProp(0.49) == std::string{"sceneB"});
}

TEST_CASE("scenes: the crossfader mixes the two scenes once per move", "[unit][application]") {
    SceneRig rig;
    rig.twoScenes();
    rig.crossfader(64);  // 64/127
    CHECK(rig.position(kFader) == Approx(64.0 / 127.0).margin(0.01));
    CHECK(rig.faderMessages() == 1);
    rig.app->frame();  // nothing moved
    rig.app->frame();
    CHECK(rig.faderMessages() == 1);
    rig.crossfader(127);  // all the way to B (fader 1)
    CHECK(rig.position(kFader) == Approx(1.0));
    CHECK(rig.faderMessages() == 2);
}

TEST_CASE("scenes: a held fader is not changed by the morph", "[unit][application]") {
    SceneRig rig;
    rig.twoScenes();
    using control_engine::PointerPhase;
    auto down = rig.event(PointerPhase::down, 40, 70);
    down.controlSize = {80, 400};
    rig.app->pointer(kFader, down);
    const auto held = rig.position(kFader);
    rig.crossfader(64);
    CHECK(rig.position(kFader) == held);
}

TEST_CASE("scenes: a channel present in only one scene is left alone", "[unit][application]") {
    SceneRig rig;
    rig.twoScenes();
    // Scene 2 loses fader-2's entry; the pitch fader then keeps whatever it has.
    auto project = rig.app->project();
    auto& values = project.presets[1].values;
    std::erase_if(values, [](const model::PresetEntry& e) { return e.control == kFader2; });
    REQUIRE(rig.app->openProjectFromMemory(project, Mode::performance).ok());
    rig.inbound(0x4A, 0);  // any frame
    const auto before = rig.position(kFader2);
    rig.crossfader(64);
    CHECK(rig.position(kFader2) == before);
    CHECK(morphEntries(project.presets[0], project.presets[1], 0.5).size() <
          project.presets[0].values.size());
}

TEST_CASE("scenes: a missing side or A == B morphs nothing", "[unit][application]") {
    SceneRig rig;
    rig.fader(0);
    REQUIRE(rig.app->sceneTap(kMorph, 1));
    rig.fader(127);
    rig.crossfader(0);
    REQUIRE(rig.app->sceneTap(kMorph, 1));  // B = 1, A empty
    rig.sender.sent.clear();
    rig.crossfader(64);
    CHECK(rig.position(kFader) == Approx(1.0));
    CHECK(rig.faderMessages() == 0);
}

TEST_CASE("scenes: overwrite replaces the values, delete empties the slot", "[unit][application]") {
    SceneRig rig;
    rig.fader(0);
    REQUIRE(rig.app->sceneTap(kMorph, 1));
    rig.fader(127);
    REQUIRE(rig.app->sceneStore(1));
    const auto* scene = findScene(rig.app->project(), 1);
    REQUIRE(scene != nullptr);
    for (const auto& e : scene->values) {
        if (e.control == kFader) {
            CHECK(e.values.front().second == Approx(1.0));
        }
    }
    CHECK(rig.app->project().presets.size() == 1);
    REQUIRE(rig.app->sceneDelete(1));
    CHECK(findScene(rig.app->project(), 1) == nullptr);
    CHECK_FALSE(rig.app->sceneDelete(1));
}

TEST_CASE("scenes: only Performance stores or taps", "[unit][application]") {
    SceneRig rig;
    rig.app->enterEdit();
    CHECK_FALSE(rig.app->sceneTap(kMorph, 1));
    CHECK_FALSE(rig.app->sceneStore(1));
}

TEST_CASE("scenes: an edit, store, assign or undo with the crossfader at rest sends nothing",
          "[unit][application]") {
    SceneRig rig;
    rig.twoScenes();
    rig.crossfader(64);
    rig.fader(10);  // hand-set after the morph
    rig.sender.sent.clear();
    const auto set = rig.position(kFader);
    REQUIRE(rig.app->sceneTap(kMorph, 5));  // store: publish marks everything changed
    rig.app->frame();
    REQUIRE(rig.app->sceneTap(kMorph, 1));  // assign A
    rig.app->frame();
    rig.app->undo();
    rig.app->frame();
    rig.app->redo();
    rig.app->frame();
    CHECK(rig.position(kFader) == set);
    CHECK(rig.sender.sent.empty());
    rig.app->enterEdit();
    REQUIRE(rig.app->execute(editing::SetPropertyCommand{kMorph, "slots", std::int64_t{6}}).ok());
    rig.app->frame();
    CHECK(rig.position(kFader) == set);
    CHECK(rig.sender.sent.empty());
}

TEST_CASE("scenes: lifting the crossfader finger without moving it sends nothing",
          "[unit][application]") {
    SceneRig rig;
    rig.twoScenes();
    using control_engine::PointerPhase;
    auto at = [&](PointerPhase phase) {
        auto e = rig.event(phase, 180, 100);
        e.controlSize = {360, 120};
        rig.app->pointer(kMorph, e);
        rig.app->frame();
    };
    at(PointerPhase::down);  // moves to 0.5: one morph
    CHECK(rig.faderMessages() == 1);
    rig.fader(10);
    rig.sender.sent.clear();
    at(PointerPhase::up);
    CHECK(rig.sender.sent.empty());
    CHECK(rig.position(kFader) == Approx(10.0 / 127.0));
}

TEST_CASE("scenes: tapping a slot already on its side adds no undo step", "[unit][application]") {
    SceneRig rig;
    rig.twoScenes();  // A = 1, B = 2; crossfader at 0, so slot 2 is on its side
    REQUIRE(rig.app->sceneTap(kMorph, 2));
    rig.app->undo();  // undoes the assignment of B made by twoScenes, not a repeat
    CHECK(prop(rig, "sceneB").empty());
    CHECK(prop(rig, "sceneA") == "preset-1");
}

TEST_CASE("scenes: a sceneMorph inside a group morphs on its first move after open",
          "[unit][application]") {
    SceneRig rig{true};
    rig.twoScenes();
    REQUIRE(rig.app->openProjectFromMemory(rig.app->project(), Mode::performance).ok());
    rig.sender.sent.clear();
    rig.crossfader(64);  // the very first move after open
    CHECK(rig.position(kFader) == Approx(64.0 / 127.0).margin(0.01));
    CHECK(rig.faderMessages() == 1);
}
