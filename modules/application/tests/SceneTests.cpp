// Scenes of a sceneMorph control in Performance: selection, auto-save, ends, delete, the morph.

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
            if (m.bytes.size() == 3 && m.bytes[0] == 0xB0 && m.bytes[1] == 7) {
                ++n;
            }
        }
        return n;
    }
    // Drags fader-1 to `value` and lets go: a gesture on screen.
    void drag(double value) {
        using control_engine::PointerPhase;
        for (const auto phase : {PointerPhase::down, PointerPhase::up}) {
            auto e = event(phase, 40, static_cast<float>((1 - value) * 400));
            e.controlSize = {80, 400};
            app->pointer(kFader, e);
        }
        app->frame();
    }
    // Scene 1 (A) holds fader 0, scene 2 (B) fader 1; nothing is selected, the crossfader is at A.
    void twoScenes() {
        fader(0);
        REQUIRE(app->sceneTap(kMorph, 1));
        fader(127);
        REQUIRE(app->sceneTap(kMorph, 2));  // stored from the snapshot: fader 1
        REQUIRE(app->sceneTap(kMorph, 2));  // deselect
        sender.sent.clear();
    }
    [[nodiscard]] double sceneFader(int slot) const {
        for (const auto& e : findScene(app->project(), slot)->values) {
            if (e.control == kFader) {
                return e.values.front().second;
            }
        }
        return -1;
    }
};

std::string prop(const SceneRig& rig, const char* key) {
    const auto path = model::findControl(rig.app->project(), kMorph);
    const auto* c = model::controlAt(rig.app->project(), *path);
    const auto* v = c->props.find(key);
    return v != nullptr ? std::get<std::string>(*v) : std::string{};
}

}  // namespace

TEST_CASE("scenes: selecting an empty slot stores the snapshot as preset-k and sends nothing",
          "[unit][application]") {
    SceneRig rig;
    rig.fader(127);
    rig.sender.sent.clear();
    CHECK(prop(rig, "selected").empty());
    REQUIRE(rig.app->sceneTap(kMorph, 3));
    const auto* scene = findScene(rig.app->project(), 3);
    REQUIRE(scene != nullptr);
    CHECK(scene->id == "preset-3");
    CHECK(scene->name == "Scene C");
    CHECK(rig.sceneFader(3) == Approx(1.0));
    for (const auto& e : scene->values) {
        CHECK(e.control != kMorph);  // the crossfader is not part of a scene
    }
    CHECK(prop(rig, "selected") == "preset-3");
    CHECK(rig.sender.sent.empty());
}

TEST_CASE("scenes: selecting a stored slot recalls it, skipping a touched channel",
          "[unit][application]") {
    SceneRig rig;
    rig.twoScenes();  // fader: scene 1 = 0, scene 2 = 1; now 1
    REQUIRE(rig.app->sceneTap(kMorph, 1));
    CHECK(rig.position(kFader) == Approx(0.0));
    CHECK(rig.faderMessages() == 1);
    REQUIRE(rig.app->sceneTap(kMorph, 1));  // deselect
    using control_engine::PointerPhase;
    auto down = rig.event(PointerPhase::down, 40, 70);
    down.controlSize = {80, 400};
    rig.app->pointer(kFader, down);
    const auto held = rig.position(kFader);
    REQUIRE(rig.app->sceneTap(kMorph, 2));
    CHECK(rig.position(kFader) == held);
}

TEST_CASE("scenes: tapping the selected slot deselects and sends nothing", "[unit][application]") {
    SceneRig rig;
    REQUIRE(rig.app->sceneTap(kMorph, 1));
    rig.sender.sent.clear();
    REQUIRE(rig.app->sceneTap(kMorph, 1));
    CHECK(prop(rig, "selected").empty());
    CHECK(rig.sender.sent.empty());
    REQUIRE(rig.app->sceneTap(kMorph, 1));  // selecting another moves the selection
    REQUIRE(rig.app->sceneTap(kMorph, 2));
    CHECK(prop(rig, "selected") == "preset-2");
}

TEST_CASE("scenes: a gesture that ends saves its control into the selected scene",
          "[unit][application]") {
    SceneRig rig;
    rig.twoScenes();
    REQUIRE(rig.app->sceneTap(kMorph, 2));
    rig.drag(0.2);
    CHECK(rig.sceneFader(2) == Approx(0.2).margin(0.01));
    CHECK(rig.sceneFader(1) == Approx(0.0));
    rig.drag(0.6);  // coalesced with the first save
    CHECK(rig.sceneFader(2) == Approx(0.6).margin(0.01));
    rig.app->undo();
    CHECK(rig.sceneFader(2) == Approx(1.0));  // both saves in one step
    CHECK(prop(rig, "selected") == "preset-2");
}

TEST_CASE("scenes: a wheel step saves into the selected scene", "[unit][application]") {
    SceneRig rig;
    rig.twoScenes();
    REQUIRE(rig.app->sceneTap(kMorph, 1));
    control_engine::WheelEvent w;
    w.deltaY = -3;  // up
    rig.app->wheel(kFader, w);
    CHECK(rig.position(kFader) > 0.0);
    CHECK(rig.sceneFader(1) == Approx(rig.position(kFader)));
}

TEST_CASE("scenes: with nothing selected a gesture writes nothing", "[unit][application]") {
    SceneRig rig;
    rig.twoScenes();
    const auto before = rig.app->project().presets;
    rig.drag(0.3);
    CHECK(rig.app->project().presets == before);
}

TEST_CASE("scenes: morph, recall and inbound MIDI are not saved", "[unit][application]") {
    SceneRig rig;
    rig.twoScenes();
    REQUIRE(rig.app->sceneTap(kMorph, 1));  // recall
    rig.fader(50);                          // inbound
    rig.crossfader(64);                     // morph
    REQUIRE(rig.app->sceneTap(kMorph, 2));  // recall
    CHECK(rig.sceneFader(1) == Approx(0.0));
    CHECK(rig.sceneFader(2) == Approx(1.0));
    using control_engine::PointerPhase;  // a gesture on the crossfader itself is no save either
    for (const auto phase : {PointerPhase::down, PointerPhase::up}) {
        auto e = rig.event(phase, 180, 100);
        e.controlSize = {360, 120};
        rig.app->pointer(kMorph, e);
    }
    for (const auto& e : findScene(rig.app->project(), 2)->values) {
        CHECK(e.control != kMorph);
    }
}

TEST_CASE("scenes: an auto-save after the scene was deleted does nothing", "[unit][application]") {
    SceneRig rig;
    rig.twoScenes();
    REQUIRE(rig.app->sceneTap(kMorph, 2));
    REQUIRE(rig.app->execute(editing::DeletePresetCommand{"preset-2"}).ok());
    rig.drag(0.4);
    CHECK(findScene(rig.app->project(), 2) == nullptr);
}

TEST_CASE("scenes: the ends pick the scenes, picking sends nothing, the next move morphs them",
          "[unit][application]") {
    SceneRig rig;
    rig.twoScenes();
    CHECK(prop(rig, "sceneA").empty());  // defaults preset-1 / preset-2
    REQUIRE(rig.app->sceneAssign(kMorph, false, 2));
    REQUIRE(rig.app->sceneAssign(kMorph, true, 1));
    CHECK(prop(rig, "sceneA") == "preset-2");
    CHECK(prop(rig, "sceneB") == "preset-1");
    rig.app->frame();
    CHECK(rig.sender.sent.empty());
    CHECK(rig.position(kFader) == Approx(1.0));
    rig.crossfader(127);  // all the way to B = scene 1 (fader 0)
    CHECK(rig.position(kFader) == Approx(0.0));
}

TEST_CASE("scenes: select-empty and Clear are one undo step each", "[unit][application]") {
    SceneRig rig;
    REQUIRE(rig.app->sceneTap(kMorph, 4));
    REQUIRE(rig.app->sceneDelete(kMorph, 4));
    rig.app->undo();  // the clear: scene back and selected again together
    CHECK(findScene(rig.app->project(), 4) != nullptr);
    CHECK(prop(rig, "selected") == "preset-4");
    rig.app->undo();  // the select: scene gone and nothing selected
    CHECK(findScene(rig.app->project(), 4) == nullptr);
    CHECK(prop(rig, "selected").empty());
}

TEST_CASE("scenes: clearing a scene deletes it and deselects it", "[unit][application]") {
    SceneRig rig;
    rig.twoScenes();
    REQUIRE(rig.app->sceneTap(kMorph, 1));
    REQUIRE(rig.app->sceneDelete(kMorph, 1));
    CHECK(findScene(rig.app->project(), 1) == nullptr);
    CHECK(prop(rig, "selected").empty());
    CHECK_FALSE(rig.app->sceneDelete(kMorph, 1));
}

TEST_CASE("scenes: select A, edit, select B, edit, deselect, the crossfader mixes",
          "[unit][application]") {
    SceneRig rig;
    REQUIRE(rig.app->sceneTap(kMorph, 1));  // A: stored from the snapshot
    rig.drag(0.2);
    REQUIRE(rig.app->sceneTap(kMorph, 2));  // B: stored at 0.2
    CHECK(rig.sceneFader(2) == Approx(0.2).margin(0.01));
    rig.drag(0.8);
    REQUIRE(rig.app->sceneTap(kMorph, 2));  // deselect
    rig.sender.sent.clear();
    rig.crossfader(64);
    CHECK(rig.position(kFader) == Approx(0.5).margin(0.01));
    CHECK(rig.faderMessages() == 1);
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

TEST_CASE("scenes: only Performance stores or taps", "[unit][application]") {
    SceneRig rig;
    rig.app->enterEdit();
    CHECK_FALSE(rig.app->sceneTap(kMorph, 1));
    CHECK_FALSE(rig.app->sceneAssign(kMorph, false, 1));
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
    REQUIRE(rig.app->sceneAssign(kMorph, false, 1));  // assign A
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
