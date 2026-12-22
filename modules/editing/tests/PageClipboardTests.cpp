#include "ms/editing/Clipboard.h"
#include "ms/editing/Commands.h"
#include "ms/editing/DocumentHistory.h"
#include "ms/model/Operations.h"

#include <catch2/catch_test_macros.hpp>

#include <set>

using namespace ms::editing;
using namespace ms::model;

namespace {

const LayoutVariantId kVariant{"default"};

Control knob(const std::string& id, int cc) {
    Control c;
    c.id = ControlId{id};
    c.type = "knob";
    c.name = id;
    Binding b;
    b.id = BindingId{"b1"};
    b.source = "value";
    b.message = CcSpec{std::nullopt, static_cast<std::uint8_t>(cc)};
    c.bindings.push_back(b);
    return c;
}

Project withKnob() {
    Project p = newProject("T");
    return AddControlCommand(p.pages[0].id, knob("knob-1", 21), kVariant, {10, 10, 100, 100})
        .apply(p)
        .value();
}

Project withGroup() {
    Project p = newProject("T");
    Control g;
    g.id = ControlId{"group-1"};
    g.type = "group";
    g.children.push_back(knob("knob-1", 22));
    p = AddControlCommand(p.pages[0].id, g, kVariant, {100, 100, 300, 200}).apply(p).value();
    p.pages[0] = withPlacement(p.pages[0], kVariant, ControlId{"knob-1"}, {5, 6, 50, 50});
    return p;
}

std::vector<std::string> allIds(const Project& p) {
    std::vector<std::string> ids;
    for (const auto& pg : p.pages) {
        for (const auto* c : controlsInDrawOrder(pg)) {
            ids.push_back(c->id.value());
        }
    }
    return ids;
}

}  // namespace

TEST_CASE("editing: AddPage adds an empty layout per variant", "[unit][editing]") {
    Project const p = newProject("T");
    const auto out = AddPageCommand(PageId{"page-2"}, "  Two  ").apply(p);
    REQUIRE(out.ok());
    REQUIRE(out.value().pages.size() == 2);
    CHECK(out.value().pages[1].name == "Two");
    REQUIRE(out.value().pages[1].layouts.size() == 1);
    CHECK(out.value().pages[1].layouts[0].first == kVariant);
    CHECK(out.value().pages[1].controls.empty());
    CHECK(validateProject(out.value()).ok());
    CHECK_FALSE(AddPageCommand(PageId{"page-1"}, "x").apply(p).ok());  // duplicate id
}

TEST_CASE("editing: page and project name rules", "[unit][editing]") {
    Project p = newProject("T");
    CHECK(AddPageCommand(PageId{"a"}, std::string(64, 'x')).apply(p).ok());
    CHECK(AddPageCommand(PageId{"a"}, "").apply(p).error().code == "E_LENGTH");
    CHECK(AddPageCommand(PageId{"a"}, "   ").apply(p).error().code == "E_LENGTH");
    CHECK(AddPageCommand(PageId{"a"}, std::string(65, 'x')).apply(p).error().code == "E_LENGTH");
    CHECK(RenamePageCommand(p.pages[0].id, "").apply(p).error().code == "E_LENGTH");
    CHECK(RenamePageCommand(p.pages[0].id, "New").apply(p).value().pages[0].name == "New");
    CHECK(RenamePageCommand(PageId{"nope"}, "New").apply(p).error().code == "edit.unknown_page");
    CHECK(RenameProjectCommand(std::string(100, 'x')).apply(p).ok());
    CHECK(RenameProjectCommand(std::string(101, 'x')).apply(p).error().code == "E_LENGTH");
    CHECK(RenameProjectCommand(" \t ").apply(p).error().code == "E_LENGTH");
    CHECK(RenameProjectCommand(" Live ").apply(p).value().meta.name == "Live");
    // 100 two-byte characters count as 100
    std::string multi;
    for (int i = 0; i < 100; ++i) {
        multi += "\xC3\xA9";
    }
    CHECK(RenameProjectCommand(multi).apply(p).ok());
}

TEST_CASE("editing: the last page cannot be deleted", "[unit][editing]") {
    Project p = newProject("T");
    CHECK(DeletePageCommand(p.pages[0].id).apply(p).error().code == "E_LAST_PAGE");
    p = AddPageCommand(PageId{"page-2"}, "Two").apply(p).value();
    const auto out = DeletePageCommand(PageId{"page-1"}).apply(p);
    REQUIRE(out.ok());
    CHECK(out.value().pages.size() == 1);
    CHECK(out.value().pages[0].id == PageId{"page-2"});
    CHECK(DeletePageCommand(PageId{"zzz"}).apply(p).error().code == "edit.unknown_page");
}

TEST_CASE("editing: reorder keeps page ids", "[unit][editing]") {
    Project p = newProject("T");
    p = AddPageCommand(PageId{"b"}, "B").apply(p).value();
    p = AddPageCommand(PageId{"c"}, "C").apply(p).value();
    auto order = [](const Project& q) {
        std::string s;
        for (const auto& pg : q.pages) {
            s += pg.id.value() + ",";
        }
        return s;
    };
    CHECK(order(MovePageCommand(PageId{"c"}, 0).apply(p).value()) == "c,page-1,b,");
    CHECK(order(MovePageCommand(PageId{"page-1"}, 2).apply(p).value()) == "b,c,page-1,");
    CHECK(order(MovePageCommand(PageId{"page-1"}, 99).apply(p).value()) == "b,c,page-1,");
    CHECK(order(MovePageCommand(PageId{"b"}, 1).apply(p).value()) == "page-1,b,c,");
    CHECK_FALSE(MovePageCommand(PageId{"zzz"}, 0).apply(p).ok());
}

TEST_CASE("editing: page commands undo and redo through history", "[unit][editing]") {
    ms::registry::ControlTypeRegistry const types;
    DocumentHistory h{newProject("T"), types};
    REQUIRE(h.apply(AddPageCommand{PageId{"p2"}, "Two"}).ok());
    CHECK(h.current().pages.size() == 2);
    h.undo();
    CHECK(h.current().pages.size() == 1);
    h.redo();
    CHECK(h.current().pages.size() == 2);
}

TEST_CASE("editing: grid and fit", "[unit][editing]") {
    Project const p = newProject("T");
    for (const int size : {4, 8, 16, 24}) {
        CHECK(SetGridCommand(kVariant, {size, false}).apply(p).value().layoutVariants[0].grid ==
              GridSpec{size, false});
    }
    CHECK(SetGridCommand(kVariant, {5, true}).apply(p).error().code == "E_RANGE");
    CHECK(SetGridCommand(LayoutVariantId{"nope"}, {8, true}).apply(p).error().code ==
          "edit.unknown_variant");
    CHECK(SetFitCommand(kVariant, FitMode::stretch).apply(p).value().layoutVariants[0].fit ==
          FitMode::stretch);
    CHECK_FALSE(SetFitCommand(LayoutVariantId{"nope"}, FitMode::stretch).apply(p).ok());
    // undoable
    ms::registry::ControlTypeRegistry const types;
    DocumentHistory h{p, types};
    REQUIRE(h.apply(SetGridCommand{kVariant, {16, true}}).ok());
    h.undo();
    CHECK(h.current().layoutVariants[0].grid.size == 8);
}

TEST_CASE("editing: copyControls keeps page order, children and placements", "[unit][editing]") {
    Project p = withGroup();
    p = AddControlCommand(p.pages[0].id, knob("knob-2", 23), kVariant, {0, 0, 20, 20})
            .apply(p)
            .value();
    const auto cb = copyControls(p, p.pages[0].id, kVariant,
                                 {ControlId{"knob-2"}, ControlId{"group-1"}, ControlId{"knob-1"}});
    // knob-1 is a child, not top-level: ignored
    REQUIRE(cb.controls.size() == 2);
    CHECK(cb.controls[0].id == ControlId{"group-1"});
    CHECK(cb.controls[1].id == ControlId{"knob-2"});
    CHECK(cb.placements.size() == 3);
    CHECK(copyControls(p, PageId{"nope"}, kVariant, {ControlId{"knob-2"}}).controls.empty());
}

TEST_CASE("editing: paste remaps every id including children", "[unit][editing]") {
    Project p = withGroup();
    const auto cb = copyControls(p, p.pages[0].id, kVariant, {ControlId{"group-1"}});
    const auto out = PasteControlsCommand(cb, p.pages[0].id, kVariant, 16).apply(p);
    REQUIRE(out.ok());
    const auto ids = allIds(out.value());
    CHECK(ids.size() == 4);
    CHECK(std::set<std::string>(ids.begin(), ids.end()).size() == 4);
    const auto& pasted = out.value().pages[0].controls[1];
    CHECK(pasted.id == ControlId{"group-2"});
    REQUIRE(pasted.children.size() == 1);
    CHECK(pasted.children[0].id == ControlId{"knob-2"});
    CHECK(pasted.children[0].bindings == p.pages[0].controls[0].children[0].bindings);
    CHECK(*placementOf(out.value().pages[0], kVariant, pasted.id) == Placement{116, 116, 300, 200});
    // child placement stays relative
    CHECK(*placementOf(out.value().pages[0], kVariant, pasted.children[0].id) ==
          Placement{5, 6, 50, 50});
    CHECK(validateProject(out.value()).ok());
}

TEST_CASE("editing: paste twice gives distinct ids", "[unit][editing]") {
    Project p = withKnob();
    const auto cb = copyControls(p, p.pages[0].id, kVariant, {ControlId{"knob-1"}});
    p = PasteControlsCommand(cb, p.pages[0].id, kVariant, 16).apply(p).value();
    p = PasteControlsCommand(cb, p.pages[0].id, kVariant, 32).apply(p).value();
    const auto ids = allIds(p);
    CHECK(ids == std::vector<std::string>{"knob-1", "knob-2", "knob-3"});
}

TEST_CASE("editing: paste into another project keeps bindings", "[unit][editing]") {
    const Project src = withKnob();
    const auto cb = copyControls(src, src.pages[0].id, kVariant, {ControlId{"knob-1"}});
    Project dst = newProject("Other");
    dst = AddControlCommand(dst.pages[0].id, knob("knob-1", 40), kVariant, {0, 0, 10, 10})
              .apply(dst)
              .value();
    const auto out = PasteControlsCommand(cb, dst.pages[0].id, kVariant, 0).apply(dst);
    REQUIRE(out.ok());
    REQUIRE(out.value().pages[0].controls.size() == 2);
    const auto& pasted = out.value().pages[0].controls[1];
    CHECK(pasted.id == ControlId{"knob-2"});
    CHECK(pasted.bindings == src.pages[0].controls[0].bindings);
    CHECK(*placementOf(out.value().pages[0], kVariant, pasted.id) == Placement{10, 10, 100, 100});
}

TEST_CASE("editing: paste onto another page", "[unit][editing]") {
    Project p = withKnob();
    p = AddPageCommand(PageId{"p2"}, "Two").apply(p).value();
    const auto cb = copyControls(p, p.pages[0].id, kVariant, {ControlId{"knob-1"}});
    const auto out = PasteControlsCommand(cb, PageId{"p2"}, kVariant, 0).apply(p);
    REQUIRE(out.ok());
    CHECK(out.value().pages[1].controls.size() == 1);
    CHECK(out.value().pages[1].controls[0].id == ControlId{"knob-2"});
    CHECK(PasteControlsCommand(cb, PageId{"zz"}, kVariant, 0).apply(p).error().code ==
          "edit.unknown_page");
}

TEST_CASE("editing: paste outside the canvas is clamped into it", "[unit][editing]") {
    Project p = newProject("T");  // 1024 x 768
    p = AddControlCommand(p.pages[0].id, knob("knob-1", 21), kVariant, {900, 700, 100, 60})
            .apply(p)
            .value();
    const auto cb = copyControls(p, p.pages[0].id, kVariant, {ControlId{"knob-1"}});
    const auto out = PasteControlsCommand(cb, p.pages[0].id, kVariant, 48).apply(p);
    REQUIRE(out.ok());
    CHECK(*placementOf(out.value().pages[0], kVariant, ControlId{"knob-2"}) ==
          Placement{924, 708, 100, 60});
    // negative offset at the top left edge
    const auto neg = PasteControlsCommand(cb, p.pages[0].id, kVariant, -5000).apply(p);
    CHECK(*placementOf(neg.value().pages[0], kVariant, ControlId{"knob-2"}) ==
          Placement{0, 0, 100, 60});
}

TEST_CASE("editing: duplicate offsets a multi selection as one block", "[unit][editing]") {
    Project p = withKnob();
    p = AddControlCommand(p.pages[0].id, knob("knob-2", 22), kVariant, {200, 10, 100, 100})
            .apply(p)
            .value();
    const auto cb =
        copyControls(p, p.pages[0].id, kVariant, {ControlId{"knob-1"}, ControlId{"knob-2"}});
    const auto out = PasteControlsCommand(cb, p.pages[0].id, kVariant, 8).apply(p).value();
    CHECK(*placementOf(out.pages[0], kVariant, ControlId{"knob-3"}) == Placement{18, 18, 100, 100});
    CHECK(*placementOf(out.pages[0], kVariant, ControlId{"knob-4"}) ==
          Placement{208, 18, 100, 100});
}

TEST_CASE("editing: setting a page background is validated and undoable", "[unit][editing]") {
    const Project p = newProject("T");
    PageBackground bg;
    bg.color = "#aabbcc";
    bg.image = std::make_shared<const std::string>("AAECAw==");
    bg.dim = 0.6;
    const auto out = SetPageBackgroundCommand(p.pages[0].id, bg).apply(p);
    REQUIRE(out.ok());
    CHECK(*out.value().pages[0].background.color == "#AABBCC");
    CHECK(out.value().pages[0].background.dim == 0.6);
    bg.color = "blue";
    CHECK(SetPageBackgroundCommand(p.pages[0].id, bg).apply(p).error().code == "E_PATTERN");
    bg.color = std::nullopt;
    bg.dim = 1.5;
    CHECK(SetPageBackgroundCommand(p.pages[0].id, bg).apply(p).error().code == "E_RANGE");
    CHECK(SetPageBackgroundCommand(PageId{"nope"}, PageBackground{}).apply(p).error().code ==
          "edit.unknown_page");

    ms::registry::ControlTypeRegistry const types;
    DocumentHistory h{p, types};
    bg.dim = 0.5;
    bg.color = "#112233";
    REQUIRE(h.apply(SetPageBackgroundCommand{p.pages[0].id, bg}).ok());
    CHECK_FALSE(h.current().pages[0].background.empty());
    h.undo();
    CHECK(h.current().pages[0].background.empty());
    h.redo();
    CHECK(*h.current().pages[0].background.color == "#112233");
}
