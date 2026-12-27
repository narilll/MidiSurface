#include "ms/editing/Commands.h"
#include "ms/editing/DocumentHistory.h"
#include "ms/model/Operations.h"

#include <catch2/catch_test_macros.hpp>

using namespace ms::editing;
using namespace ms::model;
using ms::registry::ChannelKind;
using ms::registry::ControlTypeDefinition;
using ms::registry::ControlTypeRegistry;
using ms::registry::PropertyType;

namespace {

const ControlTypeRegistry& types() {
    static const ControlTypeRegistry r = [] {
        ControlTypeRegistry t;
        ControlTypeDefinition knob;
        knob.id = "knob";
        knob.displayName = "Knob";
        knob.channels = {{"value", ChannelKind::continuous}};
        knob.properties = {
            {"label", "Label", PropertyType::string, std::string{}, 0, 0, 0, {}},
            {"decimals", "Decimals", PropertyType::integer, std::int64_t{0}, 0, 3, 0, {}}};
        knob.styleKeys = {"color"};
        (void)t.add(knob);
        ControlTypeDefinition xy = knob;
        xy.id = "xyPad";
        xy.displayName = "XY Pad";
        xy.channels = {{"x", ChannelKind::continuous}, {"y", ChannelKind::continuous}};
        (void)t.add(xy);
        ControlTypeDefinition pad;
        pad.id = "drumPad";
        pad.displayName = "Drum Pad";
        pad.channels = {{"value", ChannelKind::gate}};
        (void)t.add(pad);
        ControlTypeDefinition keyboard;
        keyboard.id = "keyboard";
        keyboard.displayName = "Keyboard";
        keyboard.channels = {{"notes", ChannelKind::noteEvents}};
        (void)t.add(keyboard);
        ControlTypeDefinition label;
        label.id = "label";
        label.displayName = "Label";
        label.properties = knob.properties;
        (void)t.add(label);
        ControlTypeDefinition group;
        group.id = "group";
        group.displayName = "Group";
        group.container = true;
        (void)t.add(group);
        return t;
    }();
    return r;
}

const LayoutVariantId kVariant{"default"};

Project base() {
    Project p = newProject("T");
    const Control k = newControl(*types().find("knob"), p);
    REQUIRE(AddControlCommand(p.pages[0].id, k, kVariant, {10, 10, 100, 100}).apply(p).ok());
    return AddControlCommand(p.pages[0].id, k, kVariant, {10, 10, 100, 100}).apply(p).value();
}

const ControlId kKnob{"knob-1"};

}  // namespace

TEST_CASE("editing: newControl ids, names, labels, bindings", "[unit][editing]") {
    Project p = newProject("T");
    const Control k1 = newControl(*types().find("knob"), p);
    CHECK(k1.id == ControlId{"knob-1"});
    CHECK(k1.name == "Knob 1");
    CHECK(*k1.props.find("label") == PropertyValue{std::string{"Knob 1"}});
    REQUIRE(k1.bindings.size() == 1);
    CHECK(k1.bindings[0].source == "value");
    CHECK(k1.bindings[0].direction == Direction::inout);
    CHECK(std::get<CcSpec>(k1.bindings[0].message).controller == 20);
    CHECK(!k1.bindings[0].message.valueless_by_exception());

    p = AddControlCommand(p.pages[0].id, k1, kVariant, {0, 0, 50, 50}).apply(p).value();
    const Control k2 = newControl(*types().find("knob"), p);
    CHECK(k2.id == ControlId{"knob-2"});
    CHECK(k2.name == "Knob 2");
    CHECK(std::get<CcSpec>(k2.bindings[0].message).controller == 21);

    const Control xy = newControl(*types().find("xyPad"), p);
    REQUIRE(xy.bindings.size() == 2);
    CHECK(xy.bindings[0].source == "x");
    CHECK(std::get<CcSpec>(xy.bindings[0].message).controller == 21);
    CHECK(std::get<CcSpec>(xy.bindings[1].message).controller == 22);
    CHECK(xy.bindings[0].id != xy.bindings[1].id);

    const Control pad = newControl(*types().find("drumPad"), p);
    CHECK(pad.bindings[0].direction == Direction::out);
    CHECK(std::get<NoteSpec>(pad.bindings[0].message).note == 36);
    CHECK(pad.props.find("label") == nullptr);  // type has no label property

    // The keyboard form on the default channel, playable at once (DATA_MODEL.md §5.2).
    const Control kb = newControl(*types().find("keyboard"), p);
    REQUIRE(kb.bindings.size() == 1);
    CHECK(kb.bindings[0].source == "notes");
    CHECK(kb.bindings[0].direction == Direction::inout);
    CHECK(kb.bindings[0].message == BindingTarget{NoteSpec{std::nullopt, std::nullopt}});

    CHECK(newControl(*types().find("group"), p).bindings.empty());
    CHECK(newControl(*types().find("label"), p).bindings.empty());
}

TEST_CASE("editing: newControl skips a controller used on another page", "[unit][editing]") {
    Project p = base();
    Page page2;
    page2.id = PageId{"page-2"};
    p.pages.push_back(page2);
    CHECK(std::get<CcSpec>(newControl(*types().find("knob"), p).bindings[0].message).controller ==
          21);
}

TEST_CASE("editing: AddControl", "[unit][editing]") {
    const Project p = newProject("T");
    const Control k = newControl(*types().find("knob"), p);
    const AddControlCommand add{p.pages[0].id, k, kVariant, {8, 8, 64, 64}};
    const auto r = add.apply(p);
    REQUIRE(r.ok());
    CHECK(r.value().pages[0].controls.size() == 1);
    CHECK(placementOf(r.value().pages[0], kVariant, k.id)->width == 64);
    CHECK(p.pages[0].controls.empty());  // original untouched
    CHECK_FALSE(AddControlCommand{PageId{"zz"}, k, kVariant, {}}.apply(p).ok());
    CHECK_FALSE(AddControlCommand{p.pages[0].id, k, LayoutVariantId{"zz"}, {}}.apply(p).ok());
}

TEST_CASE("editing: DeleteControls removes children and placements", "[unit][editing]") {
    Project p = base();
    Control g = newControl(*types().find("group"), p);
    g.children.push_back(newControl(*types().find("label"), p));
    g.children[0].id = ControlId{"inner"};
    p = AddControlCommand{p.pages[0].id, g, kVariant, {200, 10, 200, 200}}.apply(p).value();
    p = ResizeControlCommand{kVariant, ControlId{"inner"}, {1, 1, 20, 20}}.apply(p).value();
    const Project before = p;
    const auto r =
        DeleteControlsCommand{{g.id, ControlId{"inner"}}}.apply(p);  // child already gone
    REQUIRE(r.ok());
    CHECK(r.value().pages[0].controls.size() == 1);
    CHECK(r.value().pages[0].layouts[0].second.placements.size() == 1);
    CHECK(p == before);
    CHECK_FALSE(DeleteControlsCommand{{ControlId{"zz"}}}.apply(p).ok());
}

TEST_CASE("editing: MoveControls", "[unit][editing]") {
    const Project p = base();
    const auto r = MoveControlsCommand{kVariant, {kKnob}, 5, -3}.apply(p);
    REQUIRE(r.ok());
    const auto pl = placementOf(r.value().pages[0], kVariant, kKnob);
    CHECK(pl->x == 15);
    CHECK(pl->y == 7);
    CHECK(placementOf(p.pages[0], kVariant, kKnob)->x == 10);
    CHECK_FALSE(MoveControlsCommand{kVariant, {ControlId{"zz"}}, 1, 1}.apply(p).ok());
    CHECK_FALSE(MoveControlsCommand{LayoutVariantId{"zz"}, {kKnob}, 1, 1}.apply(p).ok());
}

TEST_CASE("editing: ResizeControl", "[unit][editing]") {
    const Project p = base();
    const auto r = ResizeControlCommand{kVariant, kKnob, {1, 2, 30, 40}}.apply(p);
    REQUIRE(r.ok());
    CHECK(placementOf(r.value().pages[0], kVariant, kKnob)->height == 40);
    CHECK(placementOf(p.pages[0], kVariant, kKnob)->height == 100);
    CHECK_FALSE(ResizeControlCommand{kVariant, ControlId{"zz"}, {}}.apply(p).ok());
}

TEST_CASE("editing: SetProperty, SetStyleColor, Rename, SetBindings", "[unit][editing]") {
    const Project p = base();
    const auto control = [&](const Project& q) { return *controlAt(q, *findControl(q, kKnob)); };

    auto r = SetPropertyCommand{kKnob, "decimals", std::int64_t{2}}.apply(p);
    REQUIRE(r.ok());
    CHECK(*control(r.value()).props.find("decimals") == PropertyValue{std::int64_t{2}});
    CHECK(control(p).props.find("decimals") == nullptr);
    CHECK_FALSE(SetPropertyCommand{ControlId{"zz"}, "decimals", true}.apply(p).ok());

    r = SetStyleColorCommand{kKnob, "palette.red"}.apply(p);
    REQUIRE(r.ok());
    CHECK(control(r.value()).style.color == "palette.red");
    r = SetStyleColorCommand{kKnob, std::nullopt}.apply(r.value());
    CHECK_FALSE(control(r.value()).style.color.has_value());

    r = RenameControlCommand{kKnob, "Cutoff"}.apply(p);
    REQUIRE(r.ok());
    CHECK(control(r.value()).name == "Cutoff");
    CHECK(control(p).name == "Knob 1");
    CHECK_FALSE(RenameControlCommand{ControlId{"zz"}, "x"}.apply(p).ok());

    Binding const b{BindingId{"n"}, "value", Direction::out, PitchBendSpec{}, {}};
    r = SetBindingsCommand{kKnob, {b, b}}.apply(p);
    REQUIRE(r.ok());
    CHECK(control(r.value()).bindings.size() == 2);
    CHECK(control(p).bindings.size() == 1);
    CHECK_FALSE(SetBindingsCommand{ControlId{"zz"}, {}}.apply(p).ok());
}

TEST_CASE("editing: history applies, undoes, redoes", "[unit][editing]") {
    DocumentHistory h{base(), types()};
    CHECK_FALSE(h.canUndo());
    CHECK(h.apply(RenameControlCommand{kKnob, "A"}).ok());
    CHECK(h.apply(RenameControlCommand{kKnob, "B"}).ok());
    const auto name = [&] {
        return controlAt(h.current(), *findControl(h.current(), kKnob))->name;
    };
    CHECK(name() == "B");
    h.undo();
    CHECK(name() == "A");
    CHECK(h.canRedo());
    h.redo();
    CHECK(name() == "B");
    CHECK_FALSE(h.canRedo());
    h.undo();
    h.undo();
    CHECK(name() == "Knob 1");
    CHECK_FALSE(h.canUndo());
    h.undo();  // no-op
    CHECK(name() == "Knob 1");
}

TEST_CASE("editing: a new command clears redo", "[unit][editing]") {
    DocumentHistory h{base(), types()};
    REQUIRE(h.apply(RenameControlCommand{kKnob, "A"}).ok());
    h.undo();
    REQUIRE(h.canRedo());
    REQUIRE(h.apply(RenameControlCommand{kKnob, "C"}).ok());
    CHECK_FALSE(h.canRedo());
}

TEST_CASE("editing: failure leaves history unchanged", "[unit][editing]") {
    DocumentHistory h{base(), types()};
    const Project before = h.current();
    CHECK_FALSE(h.apply(RenameControlCommand{ControlId{"zz"}, "x"}).ok());  // command fails
    CHECK(h.current() == before);
    CHECK_FALSE(h.canUndo());

    // registry::validate fails: unknown property
    const auto r = h.apply(SetPropertyCommand{kKnob, "bogus", true});
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().code == "E_UNKNOWN_KEY");
    CHECK(h.current() == before);
    CHECK_FALSE(h.canUndo());

    // model::validateProject fails: out of the canvas
    const auto r2 = h.apply(ResizeControlCommand{kVariant, kKnob, {1000, 0, 100, 10}});
    REQUIRE_FALSE(r2.ok());
    CHECK(r2.error().code == "E_PLACEMENT_OUT_OF_BOUNDS");
    CHECK(h.current() == before);
    CHECK_FALSE(h.canUndo());
}

TEST_CASE("editing: coalescing by key", "[unit][editing]") {
    DocumentHistory h{base(), types()};
    const auto x = [&] { return placementOf(h.current().pages[0], kVariant, kKnob)->x; };
    for (int i = 1; i <= 5; ++i) {
        REQUIRE(h.apply(MoveControlsCommand{kVariant, {kKnob}, 1, 0}, CoalesceKey{7}).ok());
    }
    CHECK(x() == 15);
    h.undo();
    CHECK(x() == 10);
    CHECK_FALSE(h.canUndo());

    h.redo();
    REQUIRE(h.apply(MoveControlsCommand{kVariant, {kKnob}, 1, 0}, CoalesceKey{8}).ok());
    REQUIRE(h.apply(MoveControlsCommand{kVariant, {kKnob}, 1, 0}, CoalesceKey{9}).ok());
    REQUIRE(h.apply(MoveControlsCommand{kVariant, {kKnob}, 1, 0}).ok());
    REQUIRE(h.apply(MoveControlsCommand{kVariant, {kKnob}, 1, 0}).ok());  // no key never merges
    h.undo();
    h.undo();
    h.undo();
    CHECK(x() == 16);  // 15, key 8 -> 16 | key 9 -> 17 | 18 | 19
}

TEST_CASE("editing: keeps at least 100 steps", "[unit][editing]") {
    DocumentHistory h{base(), types()};
    for (int i = 0; i < 150; ++i) {
        REQUIRE(h.apply(MoveControlsCommand{kVariant, {kKnob}, 1, 0}).ok());
    }
    int steps = 0;
    while (h.canUndo()) {
        h.undo();
        ++steps;
    }
    CHECK(steps >= 100);
}

TEST_CASE("editing: StorePreset adds, replaces in place, validates", "[unit][editing]") {
    Project p = base();
    const PresetEntry e{kKnob, {{"value", 0.5}}};
    p = StorePresetCommand{"a", " A ", {e}}.apply(p).value();
    p = StorePresetCommand{"b", "B", {e}}.apply(p).value();
    p = StorePresetCommand{"a", "A2", {}}.apply(p).value();
    REQUIRE(p.presets.size() == 2);
    CHECK(p.presets[0].id == "a");
    CHECK(p.presets[0].name == "A2");
    CHECK(p.presets[0].values.empty());
    CHECK(StorePresetCommand{"c", "", {e}}.apply(p).error().code == "E_LENGTH");
    CHECK(StorePresetCommand{"c", "C", {{kKnob, {{"value", 1.5}}}}}.apply(p).error().code ==
          "E_RANGE");
    CHECK(StorePresetCommand{"a b", "C", {e}}.apply(p).error().code == "E_PATTERN");
    CHECK(StorePresetCommand{"", "C", {e}}.apply(p).error().code == "E_PATTERN");
    CHECK(StorePresetCommand{"c", "C", {{kKnob, {}}}}.apply(p).error().code == "E_TYPE");
    CHECK(StorePresetCommand{"c", "C", {e, e}}.apply(p).error().code == "E_DUPLICATE_ID");
    p.presets.resize(256);
    CHECK(StorePresetCommand{"new", "N", {e}}.apply(p).error().code == "E_LIMIT");
}

TEST_CASE("editing: DeletePreset removes, unknown id fails", "[unit][editing]") {
    Project p = base();
    p = StorePresetCommand{"a", "A", {}}.apply(p).value();
    CHECK_FALSE(DeletePresetCommand{"zz"}.apply(p).ok());
    CHECK(DeletePresetCommand{"a"}.apply(p).value().presets.empty());
}

TEST_CASE("editing: deleting a control or page prunes its preset entries", "[unit][editing]") {
    Project p = base();
    const Control k2 = newControl(*types().find("knob"), p);
    p = AddControlCommand(p.pages[0].id, k2, kVariant, {0, 0, 50, 50}).apply(p).value();
    const PresetEntry e1{kKnob, {{"value", 0.5}}};
    const PresetEntry e2{k2.id, {{"value", 0.2}}};
    p = StorePresetCommand{"a", "A", {e1, e2}}.apply(p).value();

    const auto r = DeleteControlsCommand{{kKnob}}.apply(p);
    REQUIRE(r.ok());
    CHECK(r.value().presets[0].values == std::vector<PresetEntry>{e2});

    Page page2;
    page2.id = PageId{"page-2"};
    p.pages.push_back(page2);
    const auto d = DeletePageCommand{p.pages[0].id}.apply(p);
    REQUIRE(d.ok());
    CHECK(d.value().presets[0].values.empty());
}
