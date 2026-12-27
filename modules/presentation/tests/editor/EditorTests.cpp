#include "InMemoryRuntimeStateStore.h"
#include "InMemorySettingsStore.h"
#include "ManualClock.h"

#include "ms/application/AppFacade.h"
#include "ms/application/NetworkMidiSession.h"
#include "ms/controls/BuiltinControls.h"
#include "ms/editing/Commands.h"
#include "ms/editing/DocumentHistory.h"
#include "ms/model/Operations.h"
#include "ms/presentation/editor/BindingEditorModel.h"
#include "ms/presentation/editor/EditorCanvasModel.h"
#include "ms/presentation/editor/EditorRules.h"
#include "ms/presentation/editor/InspectorModel.h"

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <stdexcept>

// Test cases of this file start with "editor: " (shared target, see PresentationContractTests.cpp).

using namespace ms;
using namespace ms::presentation;
using editor::Handle;
using Kind = InspectorModel::Field::Kind;
using Row = BindingEditorModel::Row;

namespace {

registry::PropertyDescriptor prop(const std::string& key, registry::PropertyType type,
                                  model::PropertyValue def, double min = 0, double max = 0,
                                  std::vector<std::string> allowed = {}) {
    registry::PropertyDescriptor d;
    d.key = key;
    d.label = key;
    d.type = type;
    d.defaultValue = std::move(def);
    d.min = min;
    d.max = max;
    d.allowedValues = std::move(allowed);
    return d;
}

using PT = registry::PropertyType;

// A test subset of the builtin types (DATA_MODEL.md §4).
registry::ControlTypeRegistry testTypes() {
    registry::ControlTypeRegistry r;
    const registry::ValueChannelDecl value{"value", registry::ChannelKind::continuous};
    (void)r.add({"knob",
                 "Knob",
                 {value},
                 {prop("label", PT::string, std::string{}),
                  prop("touchMode", PT::enumeration, std::string{"relative"}, 0, 0,
                       {"absolute", "relative"}),
                  prop("sensitivity", PT::number, 1.0, 0.1, 10), prop("invert", PT::boolean, false),
                  prop("decimals", PT::integer, std::int64_t{0}, 0, 4)},
                 {"color", "showValue", "fillOrigin"},
                 {80, 80},
                 {44, 44},
                 true,
                 false});
    (void)r.add(
        {"fader",
         "Fader",
         {value},
         {prop("label", PT::string, std::string{}),
          prop("orientation", PT::enumeration, std::string{"vertical"}, 0, 0,
               {"vertical", "horizontal"}),
          prop("displayMin", PT::number, 0.0, -1e6, 1e6),
          prop("displayMax", PT::number, 127.0, -1e6, 1e6),
          prop("defaultValue", PT::number, 0.0, 0, 1), prop("doubleTapReset", PT::boolean, false)},
         {"color", "showValue", "fillOrigin"},
         {64, 200},
         {44, 120},
         true,
         false});
    (void)r.add({"button",
                 "Button",
                 {{"value", registry::ChannelKind::binary}},
                 {prop("label", PT::string, std::string{}),
                  prop("behavior", PT::enumeration, std::string{"momentary"}, 0, 0,
                       {"momentary", "toggle", "trigger"})},
                 {"color"},
                 {80, 48},
                 {44, 44},
                 true,
                 false});
    (void)r.add({"drumPad",
                 "Drum Pad",
                 {{"value", registry::ChannelKind::gate}},
                 {prop("label", PT::string, std::string{})},
                 {"color"},
                 {96, 96},
                 {44, 44},
                 true,
                 false});
    (void)r.add({"label",
                 "Label",
                 {},
                 {prop("text", PT::string, std::string{"Label"})},
                 {"color", "font", "align"},
                 {120, 32},
                 {24, 16},
                 false,
                 false});
    (void)r.add({"group", "Group", {}, {}, {"variant"}, {240, 160}, {48, 48}, false, true});
    return r;
}

design::ResolvedTheme testTheme() {
    std::map<std::string, design::Rgba, std::less<>> colours;
    for (const char* slot : {"red", "amber", "blue"}) {
        for (const char* tone : {".base", ".dim", ".bright", ".onColor"}) {
            colours[std::string{"palette."} + slot + tone] = design::Rgba{1, 2, 3, 255};
        }
    }
    return design::ResolvedTheme{
        colours,
        {{"component.control.handleSize", 8.F}, {"component.control.selectionOutlineOffset", 2.F}}};
}

// A project with knob-1 at (16, 16, 80, 80) on a 1024 x 768 canvas, grid 8.
model::Project projectWithKnob(const registry::ControlTypeRegistry& types) {
    auto p = model::newProject("Test");
    auto knob = editing::newControl(*types.find("knob"), p);
    auto& page = p.pages.front();
    page = model::withPlacement(page, p.layoutVariants.front().id, knob.id, {16, 16, 80, 80});
    page.controls.push_back(std::move(knob));
    return p;
}

const InspectorModel::Field* field(const std::vector<InspectorModel::Field>& fields,
                                   std::string_view key) {
    for (const auto& f : fields) {
        if (f.key == key) {
            return &f;
        }
    }
    return nullptr;
}

const model::Control& only(const model::Project& p) { return p.pages.front().controls.front(); }

}  // namespace

TEST_CASE("editor: palette is the fixed tile list, unregistered types skipped", "[unit]") {
    const auto items = paletteItems(testTypes());
    std::vector<std::string> titles;
    for (const auto& i : items) {
        titles.push_back(i.title);
    }
    CHECK(titles == std::vector<std::string>{"Knob", "Knob ±", "Fader", "Fader ±", "Fader H",
                                             "Fader ± H", "Button", "Drum pad", "Label", "Group"});
    CHECK(items[0].icon == "ctl.knob");
    CHECK(items[1].icon == "ctl.knobBipolar");
    CHECK(items[1].style.fillOrigin == "center");
    CHECK(std::get<double>(*items[1].props.find("defaultValue")) == 64.0 / 127.0);
    CHECK(items[4].icon == "ctl.faderH");
    CHECK(items[3].style.fillOrigin == "center");
    CHECK(std::get<bool>(*items[3].props.find("doubleTapReset")));  // Fader ±
    CHECK(std::get<bool>(*items[5].props.find("doubleTapReset")));  // Fader ± H
    CHECK(items[2].style == model::Style{});
    // The palette's sections, in order (UX-PAL-01).
    CHECK(items[5].section == "CONTINUOUS");
    CHECK(items[6].section == "TRIGGERS");
    CHECK(items[7].section == "TRIGGERS");
    CHECK(items[8].section == "LAYOUT");
}

TEST_CASE("editor: gesture constants", "[unit]") {
    CHECK(editor::kPointerSlop == 4.F);
    CHECK(editor::kTouchSlop == 8.F);
}

TEST_CASE("editor: handles sit on corners and edge midpoints, clockwise from top-left", "[unit]") {
    const auto h = editor::handleRects({10, 20, 100, 50}, 8);
    CHECK(h[0] == foundation::Rect{6, 16, 8, 8});
    CHECK(h[1] == foundation::Rect{56, 16, 8, 8});
    CHECK(h[2] == foundation::Rect{106, 16, 8, 8});
    CHECK(h[3] == foundation::Rect{106, 41, 8, 8});
    CHECK(h[4] == foundation::Rect{106, 66, 8, 8});
    CHECK(h[5] == foundation::Rect{56, 66, 8, 8});
    CHECK(h[6] == foundation::Rect{6, 66, 8, 8});
    CHECK(h[7] == foundation::Rect{6, 41, 8, 8});
}

TEST_CASE("editor: handle hit areas: 16 pt pointer, 44 pt touch, body stays movable", "[unit]") {
    using control_engine::PointerKind;
    const foundation::Rect frame{100, 100, 100, 100};
    const auto outline = frame.inset(-2);
    CHECK(editor::handleAt(frame, outline, {98, 98}, PointerKind::mouse) == Handle::topLeft);
    CHECK(editor::handleAt(frame, outline, {202, 150}, PointerKind::mouse) == Handle::right);
    CHECK(editor::handleAt(frame, outline, {150, 203}, PointerKind::mouse) == Handle::bottom);
    CHECK_FALSE(editor::handleAt(frame, outline, {80, 80}, PointerKind::mouse).has_value());
    CHECK(editor::handleAt(frame, outline, {80, 80}, PointerKind::touch) == Handle::topLeft);
    // More than 8 pt inside the frame is the body.
    CHECK_FALSE(editor::handleAt(frame, outline, {110, 110}, PointerKind::touch).has_value());
}

TEST_CASE("editor: move table: snap, no snap, clamp into the container", "[unit]") {
    const model::Placement start{16, 16, 80, 80};
    const registry::SizeRule canvas{1024, 768};
    struct Case {
        foundation::Point delta;
        bool snap{};
        model::Placement expected;
    };
    const Case cases[] = {
        {{5, 3}, true, {24, 16, 80, 80}},           // 21 → 24, 19 → 16
        {{5, 3}, false, {21, 19, 80, 80}},          // free
        {{-100, -100}, true, {0, 0, 80, 80}},       // clamped at the top-left
        {{2000, 2000}, false, {944, 688, 80, 80}},  // clamped at the bottom-right
        {{0.6F, -0.4F}, false, {17, 16, 80, 80}},   // whole canvas pt
    };
    for (const auto& c : cases) {
        CHECK(editor::movedPlacement(start, c.delta, {8, c.snap}, canvas) == c.expected);
    }
}

TEST_CASE("editor: resize table: dragged edges follow, opposite edges stay", "[unit]") {
    const model::Placement start{100, 100, 100, 100};
    const registry::SizeRule canvas{1024, 768};
    const registry::SizeRule minimum{44, 44};
    const model::GridSpec free{8, false};
    const model::GridSpec snap{8, true};
    struct Case {
        Handle handle;
        foundation::Point delta;
        model::GridSpec grid;
        model::Placement expected;
    };
    const Case cases[] = {
        {Handle::bottomRight, {10, 20}, free, {100, 100, 110, 120}},
        {Handle::topLeft, {10, 20}, free, {110, 120, 90, 80}},
        {Handle::top, {7, -5}, free, {100, 95, 100, 105}},
        {Handle::right, {7, -5}, free, {100, 100, 107, 100}},
        {Handle::left, {-30, 0}, free, {70, 100, 130, 100}},
        {Handle::bottomLeft, {0, 30}, free, {100, 100, 100, 130}},
        {Handle::topRight, {5, 5}, free, {100, 105, 105, 95}},
        {Handle::bottom, {0, -5}, free, {100, 100, 100, 95}},
        // snap: dragged edge to the grid (right 207 → 208)
        {Handle::right, {7, 0}, snap, {100, 100, 108, 100}},
        // minimum size: shrinking stops at 44
        {Handle::bottomRight, {-90, -90}, free, {100, 100, 44, 44}},
        {Handle::topLeft, {90, 90}, free, {156, 156, 44, 44}},
        // container: the right edge stops at the canvas
        {Handle::right, {2000, 0}, free, {100, 100, 924, 100}},
        {Handle::topLeft, {-500, -500}, free, {0, 0, 200, 200}},
    };
    for (const auto& c : cases) {
        CAPTURE(static_cast<int>(c.handle), c.delta.x, c.delta.y);
        CHECK(editor::resizedPlacement(start, c.handle, c.delta, c.grid, canvas, minimum) ==
              c.expected);
    }
}

TEST_CASE("editor: minimum size of a horizontal fader is swapped", "[unit]") {
    const auto types = testTypes();
    model::Control fader;
    fader.type = "fader";
    CHECK(editor::minimumSize(*types.find("fader"), fader) == registry::SizeRule{44, 120});
    fader.props = fader.props.with("orientation", std::string{"horizontal"});
    CHECK(editor::minimumSize(*types.find("fader"), fader) == registry::SizeRule{120, 44});
}

TEST_CASE("editor: container of a child is its group's placement", "[unit]") {
    const auto types = testTypes();
    auto p = model::newProject("T");
    const auto& v = p.layoutVariants.front();
    model::Control group;
    group.id = model::ControlId{"group-1"};
    group.type = "group";
    model::Control child;
    child.id = model::ControlId{"label-1"};
    child.type = "label";
    group.children.push_back(child);
    auto& page = p.pages.front();
    page.controls.push_back(group);
    page = model::withPlacement(page, v.id, group.id, {0, 0, 300, 200});
    page = model::withPlacement(page, v.id, child.id, {10, 10, 120, 32});
    CHECK(editor::containerSize(p, v, child.id) == registry::SizeRule{300, 200});
    CHECK(editor::containerSize(p, v, group.id) == registry::SizeRule{1024, 768});
}

TEST_CASE("editor: add places at the first free grid position without overlap", "[unit]") {
    const auto types = testTypes();
    auto p = projectWithKnob(types);  // knob at 16,16 80x80
    const auto& v = p.layoutVariants.front();
    const auto first = editor::freePlacement(p.pages.front(), v, {80, 80});
    CHECK(first == model::Placement{96, 0, 80, 80});  // x 0..88 overlaps the knob

    auto empty = model::newProject("E");
    CHECK(editor::freePlacement(empty.pages.front(), empty.layoutVariants.front(), {80, 80}) ==
          model::Placement{0, 0, 80, 80});

    // A canvas with no free cell: the centre.
    auto full = model::newProject("F");
    auto& fv = full.layoutVariants.front();
    fv.canvasWidth = 100;
    fv.canvasHeight = 100;
    auto knob = editing::newControl(*types.find("knob"), full);
    auto& page = full.pages.front();
    page = model::withPlacement(page, fv.id, knob.id, {0, 0, 100, 100});
    page.controls.push_back(knob);
    CHECK(editor::freePlacement(page, fv, {80, 80}) == model::Placement{10, 10, 80, 80});
}

TEST_CASE("editor: inspector fields for knob, fader, button and label", "[unit]") {
    const auto types = testTypes();
    const auto theme = testTheme();
    auto p = model::newProject("T");
    const auto& v = p.layoutVariants.front();
    for (const char* t : {"knob", "fader", "button", "label"}) {
        auto c = editing::newControl(*types.find(t), p);
        p.pages.front() = model::withPlacement(p.pages.front(), v.id, c.id, {0, 0, 100, 100});
        p.pages.front().controls.push_back(std::move(c));
    }
    const auto& controls = p.pages.front().controls;

    const auto knob = editor::inspectorFields(p, controls[0].id, types, theme);
    REQUIRE(knob.size() >= 5);
    CHECK(knob[0] == InspectorModel::Field{"name", "Name", Kind::text, "Knob 1", {}});
    CHECK(field(knob, "x")->kind == Kind::integer);
    CHECK(field(knob, "width")->value == "100");
    CHECK(field(knob, "label")->value == "Knob 1");
    CHECK(field(knob, "touchMode")->kind == Kind::choice);
    CHECK(field(knob, "touchMode")->choices == std::vector<std::string>{"absolute", "relative"});
    CHECK(field(knob, "touchMode")->value == "relative");
    CHECK(field(knob, "sensitivity")->kind == Kind::number);
    CHECK(field(knob, "sensitivity")->value == "1");
    CHECK(field(knob, "invert")->kind == Kind::toggle);
    CHECK(field(knob, "invert")->value == "false");
    CHECK(field(knob, "decimals")->kind == Kind::integer);
    const auto* colour = field(knob, "style.color");
    REQUIRE(colour != nullptr);
    CHECK(colour->kind == Kind::choice);
    CHECK(colour->choices == std::vector<std::string>{"default", "red", "amber", "blue"});
    CHECK(colour->value == "default");
    CHECK(knob.back().key == "style.color");

    const auto fader = editor::inspectorFields(p, controls[1].id, types, theme);
    CHECK(field(fader, "orientation")->choices ==
          std::vector<std::string>{"vertical", "horizontal"});
    const auto button = editor::inspectorFields(p, controls[2].id, types, theme);
    CHECK(field(button, "behavior")->choices ==
          std::vector<std::string>{"momentary", "toggle", "trigger"});
    const auto label = editor::inspectorFields(p, controls[3].id, types, theme);
    CHECK(field(label, "text")->kind == Kind::text);
    CHECK(field(label, "text")->value == "Label");
    CHECK(field(label, "style.color") != nullptr);

    CHECK(editor::inspectorFields(p, model::ControlId{"nope"}, types, theme).empty());
}

TEST_CASE("editor: inspector set round trip through the document history", "[unit]") {
    const auto types = testTypes();
    const auto theme = testTheme();
    editing::DocumentHistory history{projectWithKnob(types), types};
    const auto id = only(history.current()).id;
    const auto set = [&](std::string_view key, std::string_view value) -> foundation::Result<void> {
        auto command = editor::inspectorCommand(history.current(), id, types, key, value);
        if (!command.ok()) {
            return std::move(command).error();
        }
        return history.apply(*command.value());
    };
    const auto value = [&](std::string_view key) {
        return field(editor::inspectorFields(history.current(), id, types, theme), key)->value;
    };

    REQUIRE(set("name", " Cutoff ").ok());
    CHECK(value("name") == "Cutoff");
    REQUIRE(set("x", "40").ok());
    REQUIRE(set("y", "41").ok());
    REQUIRE(set("width", "120").ok());
    REQUIRE(set("height", "90").ok());
    CHECK(value("x") == "40");
    CHECK(value("y") == "41");
    CHECK(value("width") == "120");
    CHECK(value("height") == "90");
    // Clamped to the minimum size and into the canvas (UX-INSP-04).
    REQUIRE(set("width", "10").ok());
    CHECK(value("width") == "44");
    REQUIRE(set("x", "5000").ok());
    CHECK(value("x") == "980");
    REQUIRE(set("sensitivity", "2.5").ok());
    CHECK(value("sensitivity") == "2.5");
    REQUIRE(set("invert", "true").ok());
    CHECK(value("invert") == "true");
    REQUIRE(set("touchMode", "absolute").ok());
    CHECK(value("touchMode") == "absolute");
    REQUIRE(set("decimals", "2").ok());
    CHECK(value("decimals") == "2");
    REQUIRE(set("style.color", "blue").ok());
    CHECK(value("style.color") == "blue");
    CHECK(only(history.current()).style.color == std::optional<std::string>{"palette.blue"});
    REQUIRE(set("style.color", "default").ok());
    CHECK_FALSE(only(history.current()).style.color.has_value());

    // Not committed: parse errors, and the history's validation (range, enum).
    CHECK(set("x", "abc").error().code == "E_TYPE");
    CHECK(set("decimals", "1.5").error().code == "E_TYPE");
    CHECK(set("invert", "yes").error().code == "E_TYPE");
    CHECK(set("name", "  ").error().code == "E_RANGE");
    CHECK(set("nope", "1").error().code == "E_UNKNOWN_KEY");
    CHECK_FALSE(set("sensitivity", "50").ok());
    CHECK_FALSE(set("touchMode", "sideways").ok());
    CHECK(value("sensitivity") == "2.5");
}

TEST_CASE("editor: binding rows convert both ways", "[unit]") {
    model::Binding b;
    b.id = model::BindingId{"b1"};
    b.source = "value";
    b.direction = model::Direction::inout;
    b.message = model::CcSpec{std::uint8_t{3}, 74};
    b.range = model::RawRange{10, 100};
    const auto row = editor::toRow(b);
    CHECK(row == Row{"value", model::Direction::inout, "cc", 3, 74, 10, 100});
    const auto back = editor::fromRow(row, b.id);
    REQUIRE(back.ok());
    CHECK(back.value() == b);

    // Full range and default channel are absent in the model.
    const Row bend{"value", model::Direction::out, "pitchBend", 0, -1, 0, 16383};
    const auto pb = editor::fromRow(bend, model::BindingId{"b2"});
    REQUIRE(pb.ok());
    CHECK(pb.value().message == model::BindingTarget{model::PitchBendSpec{}});
    CHECK_FALSE(pb.value().range.has_value());
    CHECK(editor::toRow(pb.value()) == bend);

    // A fixed program is an event: output only, no range.
    const Row program{"value", model::Direction::inout, "programChange", 0, 5, 0, 127};
    const auto pc = editor::fromRow(program, model::BindingId{"b3"});
    REQUIRE(pc.ok());
    CHECK(pc.value().direction == model::Direction::out);
    CHECK(pc.value().message ==
          model::BindingTarget{model::ProgramChangeSpec{std::nullopt, std::uint8_t{5}}});

    const auto note = editor::toRow(
        model::Binding{model::BindingId{"b4"}, "value", model::Direction::out,
                       model::NoteSpec{std::nullopt, std::uint8_t{36}}, std::nullopt});
    CHECK(note == Row{"value", model::Direction::out, "note", 0, 36, 0, 127});

    // The keyboard form: no note number, the range is the velocity (DATA_MODEL.md §5.2).
    model::Binding keys{model::BindingId{"b5"}, "notes", model::Direction::inout,
                        model::NoteSpec{std::uint8_t{2}, std::nullopt}, model::RawRange{0, 100}};
    const auto keyRow = editor::toRow(keys);
    CHECK(keyRow == Row{"notes", model::Direction::inout, "note", 2, -1, 0, 100, true});
    const auto keysBack = editor::fromRow(keyRow, keys.id);
    REQUIRE(keysBack.ok());
    CHECK(keysBack.value() == keys);
}

TEST_CASE("editor: invalid binding rows are rejected", "[unit]") {
    const model::BindingId id{"b1"};
    Row row{"value", model::Direction::out, "cc", 1, 7, 0, 127};
    for (const int channel : {-1, 17}) {
        row.channel = channel;
        CHECK(editor::fromRow(row, id).error().code == "E_RANGE");
    }
    row.channel = 16;
    CHECK(editor::fromRow(row, id).ok());
    row.number = 128;
    CHECK(editor::fromRow(row, id).error().code == "E_RANGE");
    row.number = -1;
    CHECK(editor::fromRow(row, id).error().code == "E_RANGE");
    row.number = 7;
    row.rangeMax = 200;
    CHECK(editor::fromRow(row, id).error().code == "E_RANGE_RESOLUTION");
    row.rangeMax = 127;
    row.type = "sysex";
    CHECK(editor::fromRow(row, id).error().code == "E_MESSAGE_TYPE");
}

TEST_CASE("editor: binding row numbers parse strictly", "[unit]") {
    CHECK(editor::parseRowInteger("7", "number").value() == 7);
    CHECK(editor::parseRowInteger(" 16 ", "channel").value() == 16);
    CHECK(editor::parseRowInteger("", "number", -1).value() == -1);
    for (const char* bad : {"x1", "a", "", "1.5", "7x", "99999999999"}) {
        const auto r = editor::parseRowInteger(bad, "channel");
        REQUIRE_FALSE(r.ok());
        CHECK(r.error().code == "E_TYPE");
    }
}

TEST_CASE("editor: a new binding takes the lowest unused controller or note", "[unit]") {
    const auto types = testTypes();
    auto p = projectWithKnob(types);  // knob-1 has cc 20
    const auto& knob = only(p);
    auto b = editor::newBinding(p, knob, *types.find("knob"));
    CHECK(b.id == model::BindingId{"b2"});
    CHECK(b.source == "value");
    CHECK(b.direction == model::Direction::inout);
    CHECK(b.message == model::BindingTarget{model::CcSpec{std::nullopt, 1}});

    model::Control pad;
    pad.type = "drumPad";
    const auto n = editor::newBinding(p, pad, *types.find("drumPad"));
    CHECK(n.id == model::BindingId{"b1"});
    CHECK(n.message == model::BindingTarget{model::NoteSpec{std::nullopt, std::uint8_t{36}}});

    // UX-BIND-03 for a noteEvents control: the keyboard form on the default channel.
    registry::ControlTypeDefinition keyboard;
    keyboard.id = "keyboard";
    keyboard.touch = true;
    keyboard.channels = {{"notes", registry::ChannelKind::noteEvents}};
    model::Control kb;
    kb.type = "keyboard";
    const auto k = editor::newBinding(p, kb, keyboard);
    CHECK(k.source == "notes");
    CHECK(k.direction == model::Direction::inout);
    CHECK(k.message == model::BindingTarget{model::NoteSpec{std::nullopt, std::nullopt}});
    CHECK(editor::toRow(k).notes);
}

// ---- Through AppFacade. ----

namespace {

struct NullPorts final : routing::EndpointDirectory,
                         routing::MidiSender,
                         routing::MidiReceiver,
                         routing::VirtualEndpointHost {
    bool hasInput = false;  // one input "Keys" that opens
    std::vector<routing::EndpointInfo> list() const override {
        if (!hasInput) {
            return {};
        }
        return {{{"keys", "Keys"}, routing::Direction::input, false}};
    }
    void setListener(routing::EndpointListener* /*l*/) override {}
    foundation::Result<routing::OutputHandle> open(const routing::EndpointRef& /*e*/) override {
        return foundation::Error{foundation::ErrorCategory::midi, "test.none", "", "", {}};
    }
    void close(routing::OutputHandle /*h*/) noexcept override {}
    routing::SendStatus send(routing::OutputHandle /*h*/,
                             std::span<const std::uint8_t> /*b*/) noexcept override {
        return routing::SendStatus::ok;
    }
    foundation::Result<routing::InputHandle> open(const routing::EndpointRef& /*e*/,
                                                  routing::RawMidiHandler& /*h*/) override {
        if (hasInput) {
            return routing::InputHandle{7};
        }
        return foundation::Error{foundation::ErrorCategory::midi, "test.none", "", "", {}};
    }
    void close(routing::InputHandle /*h*/) noexcept override {}
    foundation::Result<routing::OutputHandle> createSource(std::string_view /*n*/) override {
        return routing::OutputHandle{};
    }
    foundation::Result<routing::InputHandle>
    createDestination(std::string_view /*n*/, routing::RawMidiHandler& /*h*/) override {
        return routing::InputHandle{};
    }
};

struct MemoryRepository final : storage::ProjectRepository {
    std::vector<model::Project> projects;
    foundation::Result<std::vector<storage::ProjectSummary>> list() override {
        std::vector<storage::ProjectSummary> out;
        out.reserve(projects.size());
        for (const auto& p : projects) {
            out.push_back({p.id, p.meta.name, p.meta.modifiedAt});
        }
        return out;
    }
    foundation::Result<storage::LoadedProject> load(model::ProjectId id) override {
        for (const auto& p : projects) {
            if (p.id == id) {
                return storage::LoadedProject{p, {}};
            }
        }
        return foundation::Error{foundation::ErrorCategory::io, "test.missing", "", "", {}};
    }
    foundation::Result<void> save(const model::Project& project) override {
        for (auto& p : projects) {
            if (p.id == project.id) {
                p = project;
                return {};
            }
        }
        projects.push_back(project);
        return {};
    }
    foundation::Result<void> remove(model::ProjectId id) override {
        std::erase_if(projects, [&](const auto& p) { return p.id == id; });
        return {};
    }
};

struct NoKeepAwake final : application::KeepAwake {
    void setKeepAwake(bool /*on*/) override {}
};

// An open edit session over projectWithKnob in a 1024 x 768 viewport (scale 1).
struct Session {
    registry::ControlTypeRegistry types = testTypes();
    design::ResolvedTheme theme = design::builtinDark();
    PainterRegistry painters;
    control_engine::BehaviorRegistry behaviors;
    foundation::ManualClock clock;
    NullPorts ports;
    routing::Router router{ports, ports, ports, ports};
    MemoryRepository repository;
    NoKeepAwake keepAwake;
    application::NoHaptics haptics;
    storage::InMemorySettingsStore settings;
    storage::InMemoryRuntimeStateStore runtimeState;
    application::UnavailableNetworkMidiSession network;
    application::AppFacade facade{{repository, router, types, behaviors, clock, keepAwake, settings,
                                   runtimeState, network, haptics}};
    EditorCanvasModel canvas{{facade, types, theme, painters, clock}};

    explicit Session(std::optional<model::Project> project = std::nullopt) {
        REQUIRE(facade
                    .openProjectFromMemory(project ? std::move(*project) : projectWithKnob(types),
                                           application::Mode::edit)
                    .ok());
        canvas.setViewport({1024, 768});
        (void)canvas.onFrame();
    }

    void pointer(control_engine::PointerPhase phase, float x, float y,
                 control_engine::PointerKind kind = control_engine::PointerKind::mouse,
                 control_engine::Modifiers modifiers = {}) {
        PointerInput in;
        in.id = 1;
        in.phase = phase;
        in.position = {x, y};
        in.kind = kind;
        in.modifiers = modifiers;
        canvas.pointer(in);
        (void)canvas.onFrame();
    }

    void tap(float x, float y,
             control_engine::PointerKind kind = control_engine::PointerKind::mouse,
             control_engine::Modifiers modifiers = {}) {
        pointer(control_engine::PointerPhase::down, x, y, kind, modifiers);
        pointer(control_engine::PointerPhase::up, x, y, kind, modifiers);
    }

    [[nodiscard]] model::Placement placement(const model::ControlId& id) const {
        const auto& p = facade.project();
        for (const auto& page : p.pages) {
            if (const auto at = model::placementOf(page, p.layoutVariants.front().id, id)) {
                return *at;
            }
        }
        throw std::logic_error("no placement");
    }
};

using control_engine::PointerPhase;

}  // namespace

TEST_CASE("editor: canvas selects on press, deselects on empty canvas", "[unit]") {
    Session s;
    int notified = 0;
    auto connection = s.canvas.selectionChanged.connect([&] { ++notified; });
    s.pointer(PointerPhase::down, 50, 50);
    s.pointer(PointerPhase::up, 50, 50);
    REQUIRE(s.canvas.selection() == model::ControlId{"knob-1"});
    CHECK(notified == 1);
    const auto& o = s.canvas.overlay();
    CHECK(o.selection == foundation::Rect{14, 14, 84, 84});
    CHECK(o.handlesVisible);
    CHECK(o.gridStep == 8.F);
    CHECK_FALSE(s.facade.canUndo());  // a tap edits nothing

    s.pointer(PointerPhase::down, 600, 600);
    s.pointer(PointerPhase::up, 600, 600);
    CHECK_FALSE(s.canvas.selection().has_value());
    CHECK_FALSE(s.canvas.overlay().handlesVisible);
}

TEST_CASE("editor: canvas move needs slop, snaps, and is one undo step", "[unit]") {
    Session s;
    const model::ControlId knob{"knob-1"};
    s.pointer(PointerPhase::down, 50, 50);
    s.pointer(PointerPhase::move, 53, 50);  // within kPointerSlop
    CHECK(s.placement(knob) == model::Placement{16, 16, 80, 80});
    s.pointer(PointerPhase::move, 60, 50);
    s.pointer(PointerPhase::move, 75, 61);
    s.pointer(PointerPhase::up, 75, 61);
    CHECK(s.placement(knob) == model::Placement{40, 24, 80, 80});  // 41 → 40, 27 → 24
    s.facade.undo();
    CHECK(s.placement(knob) == model::Placement{16, 16, 80, 80});
    CHECK_FALSE(s.facade.canUndo());
}

TEST_CASE("editor: canvas resize by handle, cancel restores", "[unit]") {
    Session s;
    const model::ControlId knob{"knob-1"};
    s.pointer(PointerPhase::down, 50, 50);
    s.pointer(PointerPhase::up, 50, 50);
    s.pointer(PointerPhase::down, 97, 97);  // bottom-right handle
    s.pointer(PointerPhase::move, 118, 105);
    s.pointer(PointerPhase::up, 118, 105);
    CHECK(s.placement(knob) == model::Placement{16, 16, 104, 88});  // right 118 → 120, bottom 104
    s.pointer(PointerPhase::down, 50, 50);
    s.pointer(PointerPhase::move, 150, 150);
    s.pointer(PointerPhase::cancel, 150, 150);
    CHECK(s.placement(knob) == model::Placement{16, 16, 104, 88});
}

TEST_CASE("editor: grid snap off moves freely and is persisted", "[unit]") {
    Session s;
    s.canvas.setGridSnap(false);
    CHECK_FALSE(s.canvas.gridSnap());
    s.pointer(PointerPhase::down, 50, 50);
    s.pointer(PointerPhase::move, 75, 61);
    s.pointer(PointerPhase::up, 75, 61);
    CHECK(s.placement(model::ControlId{"knob-1"}) == model::Placement{41, 27, 80, 80});
    CHECK_FALSE(s.facade.project().layoutVariants.front().grid.snap);  // in the document
    s.facade.undo();
    s.facade.undo();
    CHECK(s.canvas.gridSnap());
}

TEST_CASE("editor: palette presets set props and style, size per orientation, name n", "[unit]") {
    Session s;
    const auto items = paletteItems(s.types);
    const auto tile = [&](std::string_view title) {
        return *std::find_if(items.begin(), items.end(),
                             [&](const auto& i) { return i.title == title; });
    };
    s.canvas.addControl(tile("Fader ± H"));
    const auto id = *s.canvas.selection();
    const auto* c =
        model::controlAt(s.facade.project(), *model::findControl(s.facade.project(), id));
    REQUIRE(c != nullptr);
    CHECK(c->name == "Fader ± H 1");
    CHECK(c->style.fillOrigin == "center");
    CHECK(std::get<std::string>(*c->props.find("orientation")) == "horizontal");
    CHECK(std::get<double>(*c->props.find("defaultValue")) == 64.0 / 127.0);
    CHECK(std::get<double>(*c->props.find("displayMin")) == -64.0);
    CHECK(s.placement(id).width == 200);  // default 64 x 200 swapped
    CHECK(s.placement(id).height == 64);
    s.canvas.addControl(tile("Fader ± H"));
    const auto id2 = *s.canvas.selection();
    CHECK(
        model::controlAt(s.facade.project(), *model::findControl(s.facade.project(), id2))->name ==
        "Fader ± H 2");
}

TEST_CASE("editor: addControl places without overlap and selects; delete and undo", "[unit]") {
    Session s;
    s.canvas.addControl("knob");
    REQUIRE(s.canvas.selection() == model::ControlId{"knob-2"});
    CHECK(s.placement(model::ControlId{"knob-2"}) == model::Placement{96, 0, 80, 80});
    s.canvas.deleteSelection();
    CHECK_FALSE(s.canvas.selection().has_value());
    CHECK(s.facade.project().pages.front().controls.size() == 1);
    s.facade.undo();
    CHECK(s.facade.project().pages.front().controls.size() == 2);
}

TEST_CASE("editor: inspector and binding editor through the facade", "[unit]") {
    Session s;
    const model::ControlId knob{"knob-1"};
    InspectorModel inspector{s.facade, s.types, s.theme};
    CHECK(field(inspector.fields(), "project.name") != nullptr);  // empty selection: project
    inspector.setSelection(knob);
    REQUIRE(inspector.set("x", "40").ok());
    CHECK(field(inspector.fields(), "x")->value == "40");
    CHECK_FALSE(inspector.set("sensitivity", "50").ok());

    BindingEditorModel bindings{s.facade, s.types};
    bindings.setSelection(knob);
    CHECK(bindings.sources() == std::vector<std::string>{"value"});
    REQUIRE(bindings.rows().size() == 1);
    REQUIRE(bindings.add().ok());
    REQUIRE(bindings.rows().size() == 2);
    auto row = bindings.rows()[1];
    row.number = 74;
    row.channel = 2;
    REQUIRE(bindings.update(1, row).ok());
    CHECK(bindings.rows()[1] == row);
    row.channel = 17;
    CHECK(bindings.update(1, row).error().code == "E_RANGE");
    CHECK(bindings.rows()[1].channel == 2);
    REQUIRE(bindings.remove(0).ok());
    REQUIRE(bindings.rows().size() == 1);
    CHECK(bindings.rows()[0].number == 74);
    CHECK(bindings.remove(5).error().code == "E_RANGE");
}

// ---- R2-06: selection, clipboard, pages, project inspector, learn. ----

namespace {

using control_engine::Modifiers;
using control_engine::PointerKind;
using Ids = std::vector<model::ControlId>;

const model::ControlId kKnob1{"knob-1"};
const model::ControlId kKnob2{"knob-2"};

Modifiers shift() {
    Modifiers m;
    m.shift = true;
    return m;
}

Modifiers command() {
    Modifiers m;
    m.command = true;
    return m;
}

// projectWithKnob plus knob-2 at (200, 16, 80, 80) and an empty second page "Page 2".
model::Project twoKnobsTwoPages(const registry::ControlTypeRegistry& types) {
    auto p = projectWithKnob(types);
    auto knob = editing::newControl(*types.find("knob"), p);
    const auto variant = p.layoutVariants.front().id;
    auto& page = p.pages.front();
    page = model::withPlacement(page, variant, knob.id, {200, 16, 80, 80});
    page.controls.push_back(std::move(knob));
    model::Page second;
    second.id = model::PageId{"page-2"};
    second.name = "Page 2";
    second.layouts.emplace_back(variant, model::PageLayout{});
    p.pages.push_back(std::move(second));
    return p;
}

struct TwoKnobs : Session {
    TwoKnobs() : Session(twoKnobsTwoPages(testTypes())) {}
};

}  // namespace

TEST_CASE("editor: Shift-click and Cmd-click toggle; a plain tap replaces", "[unit]") {
    TwoKnobs s;
    s.tap(50, 50);
    s.tap(240, 50, PointerKind::mouse, shift());
    CHECK(s.canvas.selectedControls() == Ids{kKnob1, kKnob2});
    CHECK_FALSE(s.canvas.selection().has_value());  // several: no single control
    s.tap(50, 50, PointerKind::mouse, command());
    CHECK(s.canvas.selectedControls() == Ids{kKnob2});
    CHECK(s.canvas.selection() == kKnob2);
    s.tap(50, 50, PointerKind::mouse, shift());
    s.tap(50, 50);  // a tap on a member of the selection
    CHECK(s.canvas.selectedControls() == Ids{kKnob1});
    s.tap(600, 600);  // empty canvas clears
    CHECK(s.canvas.selectedControls().empty());
}

TEST_CASE("editor: touch selection mode toggles by tap; turning it off keeps the selection",
          "[unit]") {
    TwoKnobs s;
    s.tap(50, 50, PointerKind::touch, shift());  // Shift means nothing to touch
    s.tap(240, 50, PointerKind::touch, shift());
    CHECK(s.canvas.selectedControls() == Ids{kKnob2});
    s.canvas.setSelectMode(true);
    CHECK(s.canvas.selectMode());
    s.tap(50, 50, PointerKind::touch);
    CHECK(s.canvas.selectedControls() == Ids{kKnob1, kKnob2});
    s.tap(240, 50, PointerKind::touch);
    CHECK(s.canvas.selectedControls() == Ids{kKnob1});
    s.canvas.setSelectMode(false);
    CHECK(s.canvas.selectedControls() == Ids{kKnob1});
}

TEST_CASE("editor: marquee selects intersecting controls live; Shift adds", "[unit]") {
    TwoKnobs s;
    s.pointer(PointerPhase::down, 10, 200);
    s.pointer(PointerPhase::move, 60, 60);  // touches knob-1 only
    CHECK(s.canvas.selectedControls() == Ids{kKnob1});
    REQUIRE(s.canvas.overlay().marquee.has_value());
    CHECK(*s.canvas.overlay().marquee == foundation::Rect{10, 60, 50, 140});
    s.pointer(PointerPhase::move, 250, 60);  // live: now both
    CHECK(s.canvas.selectedControls() == Ids{kKnob1, kKnob2});
    CHECK(s.canvas.overlay().selected.size() == 2);
    CHECK_FALSE(s.canvas.overlay().handlesVisible);  // resize only for one
    s.pointer(PointerPhase::up, 250, 60);
    CHECK_FALSE(s.canvas.overlay().marquee.has_value());
    CHECK_FALSE(s.facade.canUndo());

    s.tap(240, 50);
    s.pointer(PointerPhase::down, 10, 200, PointerKind::mouse, shift());
    s.pointer(PointerPhase::move, 30, 30, PointerKind::mouse, shift());
    s.pointer(PointerPhase::up, 30, 30, PointerKind::mouse, shift());
    CHECK(s.canvas.selectedControls() == Ids{kKnob1, kKnob2});

    // Touch outside selection mode draws no marquee; in it, it adds.
    s.canvas.clearSelection();
    s.pointer(PointerPhase::down, 10, 200, PointerKind::touch);
    s.pointer(PointerPhase::move, 250, 60, PointerKind::touch);
    s.pointer(PointerPhase::up, 250, 60, PointerKind::touch);
    CHECK(s.canvas.selectedControls().empty());
    s.canvas.setSelectMode(true);
    s.pointer(PointerPhase::down, 10, 200, PointerKind::touch);
    s.pointer(PointerPhase::move, 60, 60, PointerKind::touch);
    s.pointer(PointerPhase::up, 60, 60, PointerKind::touch);
    CHECK(s.canvas.selectedControls() == Ids{kKnob1});
}

TEST_CASE("editor: a cancelled marquee restores the selection before it", "[unit]") {
    TwoKnobs s;
    s.tap(240, 50);
    s.pointer(PointerPhase::down, 10, 200, PointerKind::mouse, shift());
    s.pointer(PointerPhase::move, 60, 60, PointerKind::mouse, shift());
    CHECK(s.canvas.selectedControls().size() == 2);
    s.pointer(PointerPhase::cancel, 60, 60);
    CHECK(s.canvas.selectedControls() == Ids{kKnob2});
}

TEST_CASE("editor: select all, clear, and clearing on page switch and Performance", "[unit]") {
    TwoKnobs s;
    int notified = 0;
    auto connection = s.canvas.selectionChanged.connect([&] { ++notified; });
    s.canvas.selectAll();
    CHECK(s.canvas.selectedControls() == Ids{kKnob1, kKnob2});
    s.canvas.clearSelection();
    CHECK(s.canvas.selectedControls().empty());
    CHECK(notified == 2);

    CHECK(s.canvas.pages() == std::vector<PageTab>{{"Page 1", true}, {"Page 2", false}});
    s.canvas.selectAll();
    s.canvas.selectPage(1);
    CHECK(s.canvas.selectedControls().empty());
    CHECK(s.canvas.pages() == std::vector<PageTab>{{"Page 1", false}, {"Page 2", true}});
    s.canvas.selectAll();
    CHECK(s.canvas.selectedControls().empty());  // the page is empty
    s.canvas.selectPage(0);

    s.canvas.selectAll();
    s.facade.enterPerformance();
    CHECK(s.canvas.selectedControls().empty());
}

TEST_CASE("editor: deletion clears; undo and redo keep only ids that exist", "[unit]") {
    Session s;
    s.canvas.addControl("knob");  // knob-2, selected
    s.canvas.selectAll();
    REQUIRE(s.canvas.selectedControls() == Ids{kKnob1, kKnob2});
    s.facade.undo();  // the add goes
    CHECK(s.canvas.selectedControls() == Ids{kKnob1});
    s.facade.redo();
    CHECK(s.canvas.selectedControls() == Ids{kKnob1});
    s.canvas.selectAll();
    s.canvas.deleteSelection();
    CHECK(s.canvas.selectedControls().empty());
    CHECK(s.facade.project().pages.front().controls.empty());
    s.facade.undo();
    CHECK(s.facade.project().pages.front().controls.size() == 2);
}

TEST_CASE("editor: the whole selection moves as one undo step", "[unit]") {
    TwoKnobs s;
    s.canvas.selectAll();
    s.pointer(PointerPhase::down, 50, 50);  // on knob-1, a member: the selection stays
    s.pointer(PointerPhase::move, 60, 50);
    s.pointer(PointerPhase::move, 75, 61);
    s.pointer(PointerPhase::up, 75, 61);
    CHECK(s.canvas.selectedControls() == Ids{kKnob1, kKnob2});
    CHECK(s.placement(kKnob1) == model::Placement{40, 24, 80, 80});
    CHECK(s.placement(kKnob2) == model::Placement{224, 24, 80, 80});
    s.facade.undo();
    CHECK(s.placement(kKnob1) == model::Placement{16, 16, 80, 80});
    CHECK(s.placement(kKnob2) == model::Placement{200, 16, 80, 80});
    CHECK_FALSE(s.facade.canUndo());

    // Clamped as a group: knob-2's right edge stops at the canvas edge.
    s.canvas.selectAll();
    s.pointer(PointerPhase::down, 50, 50);
    s.pointer(PointerPhase::move, 2000, 50);
    s.pointer(PointerPhase::up, 2000, 50);
    CHECK(s.placement(kKnob2).x == 1024 - 80);
    CHECK(s.placement(kKnob1).x == 1024 - 80 - 184);
}

TEST_CASE("editor: nudges move without snapping, clamp, and coalesce within 1 s", "[unit]") {
    TwoKnobs s;
    s.canvas.selectAll();
    s.canvas.nudge(1, 0);
    s.clock.advance(std::chrono::milliseconds(500));
    s.canvas.nudge(0, 3);
    s.clock.advance(std::chrono::milliseconds(900));  // within 1 s of the previous nudge
    s.canvas.nudge(-2, 0);
    CHECK(s.placement(kKnob1) == model::Placement{15, 19, 80, 80});
    CHECK(s.placement(kKnob2) == model::Placement{199, 19, 80, 80});
    s.facade.undo();
    CHECK(s.placement(kKnob1) == model::Placement{16, 16, 80, 80});
    CHECK_FALSE(s.facade.canUndo());

    s.canvas.nudge(-100, -100);  // clamped at the top-left
    CHECK(s.placement(kKnob1) == model::Placement{0, 0, 80, 80});
    s.clock.advance(std::chrono::milliseconds(1100));
    s.canvas.nudge(5, 0);  // a new step
    s.facade.undo();
    CHECK(s.placement(kKnob1) == model::Placement{0, 0, 80, 80});
    CHECK(s.facade.canUndo());
}

TEST_CASE("editor: addControlAt centres and snaps; outside the canvas adds nothing", "[unit]") {
    Session s;
    s.canvas.addControlAt("knob", {203, 205});  // centred: 163, 165 → snapped 160, 168
    REQUIRE(s.canvas.selection() == kKnob2);
    CHECK(s.placement(kKnob2) == model::Placement{160, 168, 80, 80});
    s.canvas.addControlAt("knob", {1020, 760});  // clamped into the canvas
    CHECK(s.placement(model::ControlId{"knob-3"}) == model::Placement{944, 688, 80, 80});
    s.canvas.addControlAt("knob", {1030, 100});
    s.canvas.addControlAt("nope", {100, 100});
    CHECK(s.facade.project().pages.front().controls.size() == 3);
}

TEST_CASE("editor: add with no project open does nothing (review 9)", "[unit]") {
    Session s;
    REQUIRE(s.facade.closeProject().ok());
    s.canvas.addControl("knob");
    s.canvas.addControlAt("knob", {100, 100});
    s.canvas.nudge(1, 1);
    s.canvas.paste();
    CHECK(s.canvas.selectedControls().empty());
    CHECK(s.canvas.pages().empty());
    CHECK_FALSE(s.canvas.addPage().ok());
}

TEST_CASE("editor: nothing to paste before a copy", "[unit]") {
    Session s;
    CHECK_FALSE(s.canvas.canPaste());
    s.canvas.copy();  // nothing selected
    CHECK_FALSE(s.canvas.canPaste());
}

TEST_CASE("editor: paste offsets n x 16 per content and page; pasted controls are selected",
          "[unit]") {
    TwoKnobs s;
    s.tap(50, 50);
    s.canvas.copy();
    REQUIRE(s.canvas.canPaste());
    s.canvas.paste();  // source page: n = 1
    REQUIRE(s.canvas.selectedControls().size() == 1);
    const auto first = s.canvas.selectedControls().front();
    CHECK(first != kKnob1);
    CHECK(s.placement(first) == model::Placement{32, 32, 80, 80});
    s.canvas.paste();  // n = 2
    CHECK(s.placement(s.canvas.selectedControls().front()) == model::Placement{48, 48, 80, 80});
    s.canvas.selectPage(1);
    s.canvas.paste();  // another page: n = 0
    CHECK(s.placement(s.canvas.selectedControls().front()) == model::Placement{16, 16, 80, 80});
    s.canvas.paste();  // n = 1 there
    CHECK(s.placement(s.canvas.selectedControls().front()) == model::Placement{32, 32, 80, 80});
    s.facade.undo();
    CHECK(s.facade.project().pages[1].controls.size() == 1);  // one undo step per paste
}

TEST_CASE("editor: duplicate keeps the clipboard; cut deletes and pastes back", "[unit]") {
    TwoKnobs s;
    s.tap(240, 50);
    s.canvas.copy();
    const auto clip = *s.facade.clipboard();
    s.tap(50, 50);
    s.canvas.duplicate();
    REQUIRE(s.canvas.selectedControls().size() == 1);
    CHECK(s.placement(s.canvas.selectedControls().front()) == model::Placement{32, 32, 80, 80});
    CHECK(*s.facade.clipboard() == clip);

    s.tap(20, 20);  // knob-1 only, below the duplicate
    s.canvas.cut();
    CHECK_FALSE(model::findControl(s.facade.project(), kKnob1).has_value());
    s.canvas.paste();  // source page: n = 1
    CHECK(s.placement(s.canvas.selectedControls().front()) == model::Placement{32, 32, 80, 80});
}

TEST_CASE("editor: pages add, rename, move, delete, each one undo step", "[unit]") {
    TwoKnobs s;
    REQUIRE(s.canvas.renamePage(1, "  Drums ").ok());
    REQUIRE(s.canvas.addPage().ok());  // "Page 2" is free again
    CHECK(s.canvas.pages() ==
          std::vector<PageTab>{{"Page 1", false}, {"Drums", false}, {"Page 2", true}});
    REQUIRE(s.canvas.movePage(2, 0).ok());  // the edited page stays edited
    CHECK(s.canvas.pages() ==
          std::vector<PageTab>{{"Page 2", true}, {"Page 1", false}, {"Drums", false}});
    s.canvas.selectPage(1);
    s.canvas.selectAll();
    REQUIRE(s.canvas.deletePage(1).ok());  // the edited page: its successor becomes edited
    CHECK(s.canvas.pages() == std::vector<PageTab>{{"Page 2", false}, {"Drums", true}});
    CHECK(s.canvas.selectedControls().empty());
    s.facade.undo();  // the page comes back with its controls
    CHECK(s.facade.project().pages.size() == 3);
    CHECK(model::findControl(s.facade.project(), kKnob1).has_value());
    s.facade.undo();
    s.facade.undo();  // the add goes; the edited page stays in range
    CHECK(s.facade.project().pages.size() == 2);
    CHECK(s.facade.currentPage() < 2);
    CHECK_FALSE(s.canvas.renamePage(0, "").ok());
    CHECK_FALSE(s.canvas.deletePage(7).ok());
    REQUIRE(s.canvas.deletePage(1).ok());
    CHECK(s.canvas.deletePage(0).error().code == "E_LAST_PAGE");
}

TEST_CASE("editor: inspector shows project fields, one control, or a count", "[unit]") {
    TwoKnobs s;
    InspectorModel inspector{s.facade, s.types, s.theme};
    CHECK(inspector.title() == "Project");
    const auto fields = inspector.fields();
    REQUIRE(fields.size() == 6);  // name, grid, snap, fit, then the page's colour and image
    CHECK(fields[4].key == "page.background.color");
    CHECK(fields[5].key == "page.background.image");
    CHECK(fields[0] == InspectorModel::Field{"project.name", "Name", Kind::text, "Test", {}});
    CHECK(fields[1] == InspectorModel::Field{"grid.size", "Grid size", Kind::integer, "8", {}});
    CHECK(fields[2] ==
          InspectorModel::Field{"grid.snap", "Snap to grid", Kind::toggle, "true", {}});
    CHECK(fields[3] == InspectorModel::Field{
                           "fit", "Canvas fit", Kind::choice, "contain", {"contain", "stretch"}});
    CHECK(inspector.set("grid.size", "eight").error().code == "E_TYPE");
    CHECK(inspector.set("fit", "cover").error().code == "E_ENUM");
    CHECK(inspector.set("nope", "1").error().code == "E_UNKNOWN_KEY");

    inspector.setSelection(Ids{kKnob1});
    CHECK(inspector.title() == "Knob 1");
    CHECK(field(inspector.fields(), "x") != nullptr);
    inspector.setSelection(Ids{kKnob1, kKnob2});
    CHECK(inspector.title() == "2 controls");
    CHECK(inspector.fields().empty());
    CHECK_FALSE(inspector.set("x", "1").ok());
}

TEST_CASE("editor: project fields round trip through the document", "[unit]") {
    Session s;
    InspectorModel inspector{s.facade, s.types, s.theme};
    REQUIRE(inspector.set("project.name", " Live set ").ok());
    REQUIRE(inspector.set("grid.size", "16").ok());
    REQUIRE(inspector.set("grid.snap", "false").ok());
    REQUIRE(inspector.set("fit", "stretch").ok());
    const auto fields = inspector.fields();
    CHECK(fields[0].value == "Live set");
    CHECK(fields[1].value == "16");
    CHECK(fields[2].value == "false");
    CHECK(fields[3].value == "stretch");
    CHECK_FALSE(s.canvas.gridSnap());
    s.facade.undo();
    CHECK(inspector.fields()[3].value == "contain");
}

TEST_CASE("editor: learn needs a selected control and an existing row", "[unit]") {
    Session s;
    BindingEditorModel bindings{s.facade, s.types};
    CHECK(bindings.learn(std::nullopt).error().code == "E_REF_CONTROL");
    bindings.setSelection(kKnob1);
    CHECK(bindings.learn(5).error().code == "E_RANGE");
    CHECK(bindings.learnView() == BindingEditorModel::LearnView{});
}

TEST_CASE("editor: hosted learn hint never says the input is not connected", "[unit]") {
    Session s;
    BindingEditorModel bindings{s.facade, s.types, true};
    bindings.setSelection(kKnob1);
    REQUIRE(bindings.learn(0).ok());
    CHECK(bindings.learnView() == BindingEditorModel::LearnView{true, 0, "Waiting for MIDI\u2026"});
}

TEST_CASE("editor: learn view states, overlay and cancel by selection change", "[unit]") {
    Session s;
    BindingEditorModel bindings{s.facade, s.types};
    bindings.setSelection(kKnob1);
    REQUIRE(bindings.learn(0).ok());
    CHECK(bindings.learnView() ==
          BindingEditorModel::LearnView{true, 0, "No MIDI input connected"});
    (void)s.canvas.onFrame();
    CHECK(s.canvas.overlay().learnArmed == foundation::Rect{14, 14, 84, 84});
    bindings.cancelLearn();
    CHECK_FALSE(bindings.learnView().armed);
    CHECK_FALSE(s.facade.learnTarget().has_value());

    REQUIRE(bindings.learn(std::nullopt).ok());
    CHECK(bindings.learnView().row == std::nullopt);
    bindings.setSelection(std::nullopt);  // UX-LEARN-05
    CHECK_FALSE(s.facade.learnTarget().has_value());
}

TEST_CASE("editor: learn waits for MIDI with an input connected", "[unit]") {
    Session s;
    s.ports.hasInput = true;
    REQUIRE(s.facade.selectInput(routing::EndpointRef{"keys", "Keys"}).ok());
    REQUIRE(s.facade.inputStatus() == routing::PortStatus::connected);
    BindingEditorModel bindings{s.facade, s.types};
    bindings.setSelection(kKnob1);
    REQUIRE(bindings.learn(std::nullopt).ok());
    CHECK(bindings.learnView().text == "Waiting for MIDI\u2026");
}

TEST_CASE("editor: page background fields and edits through the inspector", "[unit]") {
    Session s;
    InspectorModel inspector{s.facade, s.types, s.theme};
    REQUIRE(field(inspector.fields(), "page.background.color") != nullptr);
    CHECK(field(inspector.fields(), "page.background.color")->value.empty());
    CHECK(field(inspector.fields(), "page.background.fit") == nullptr);  // only with an image
    REQUIRE(inspector.set("page.background.color", "#336699").ok());
    REQUIRE(inspector.set("page.background.image", "AAECAw==").ok());
    CHECK(field(inspector.fields(), "page.background.image")->value == "set");
    REQUIRE(inspector.set("page.background.fit", "contain").ok());
    REQUIRE(inspector.set("page.background.dim", "25").ok());
    const auto& bg = s.facade.project().pages.front().background;
    CHECK(*bg.color == "#336699");
    CHECK(bg.fit == model::BackgroundFit::contain);
    CHECK(bg.dim == 0.25);
    CHECK(field(inspector.fields(), "page.background.dim")->value == "25");
    CHECK(inspector.set("page.background.dim", "101").error().code == "E_RANGE");
    CHECK(inspector.set("page.background.fit", "tile").error().code == "E_ENUM");
    s.facade.undo();  // the dim edit alone
    CHECK(s.facade.project().pages.front().background.dim == 0.4);
    REQUIRE(inspector.set("page.background.image", "").ok());
    CHECK(field(inspector.fields(), "page.background.image")->value.empty());
}

TEST_CASE("editor: enum properties show labels and keep their ids", "[unit]") {
    registry::ControlTypeRegistry types;
    control_engine::BehaviorRegistry behaviors;
    controls::registerBuiltinControls(types, behaviors);
    const auto theme = testTheme();
    auto p = model::newProject("T");
    const auto& v = p.layoutVariants.front();
    auto kb = editing::newControl(*types.find("keyboard"), p);
    kb.props = kb.props.with("arpMode", std::string{"upDown"});
    p.pages.front() = model::withPlacement(p.pages.front(), v.id, kb.id, {0, 0, 384, 200});
    p.pages.front().controls.push_back(kb);
    const auto fields = editor::inspectorFields(p, kb.id, types, theme);
    const auto* mode = field(fields, "arpMode");
    REQUIRE(mode != nullptr);
    CHECK(mode->value == "upDown");  // the id: what the JSON keeps and `set` takes
    REQUIRE(mode->choices.size() == mode->choiceLabels.size());
    const auto at =
        std::find(mode->choices.begin(), mode->choices.end(), "upDown") - mode->choices.begin();
    CHECK(mode->choiceLabels[static_cast<std::size_t>(at)] == "Up-Down");
}
