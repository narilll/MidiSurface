#include "PresentationFixture.h"

#include "ms/presentation/library/LibraryModel.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <ctime>

using namespace ms;
using namespace ms::presentation;
using testing::Fixture;

namespace {

struct Lib : Fixture {
    Lib() {
        auto a = testing::makeProject("a", "Alpha");
        a.meta.modifiedAt = "2020-03-05T09:07:00Z";
        repository.projects["a"] = a;
        repository.projects["b"] = testing::makeProject("b", "Beta");
    }
};

}  // namespace

TEST_CASE("library: out-of-range index is an error and is shown", "[unit][presentation]") {
    Lib f;
    LibraryModel model{f.facade};
    const auto result = model.open(99, application::Mode::edit);
    REQUIRE_FALSE(result.ok());
    CHECK(result.error().code == "presentation.library.no_such_item");
    CHECK(model.lastError().has_value());
    CHECK_FALSE(model.remove(99).ok());
}

TEST_CASE("library: lists the projects of the library", "[unit][presentation]") {
    Lib f;
    LibraryModel const model{f.facade};
    REQUIRE(model.items().size() == 2);
    CHECK(model.items()[0].name == "Alpha");
    CHECK(model.items()[0].modified == "Edited 5 Mar 2020, 09:07");
    CHECK(model.items()[1].name == "Beta");
    CHECK(model.items()[1].modified.empty());
    CHECK_FALSE(model.lastError().has_value());
}

TEST_CASE("library: open enters the requested mode", "[unit][presentation]") {
    Lib f;
    LibraryModel model{f.facade};
    REQUIRE(model.open(1, application::Mode::edit).ok());
    CHECK(f.facade.mode() == application::Mode::edit);
    CHECK(f.facade.project().meta.name == "Beta");
}

TEST_CASE("library: create adds an item, remove deletes it", "[unit][presentation]") {
    Lib f;
    LibraryModel model{f.facade};
    REQUIRE(model.create("Gamma").ok());
    REQUIRE(model.items().size() == 3);
    CHECK(f.repository.projects.size() == 3);
    std::size_t gamma = 0;
    for (std::size_t i = 0; i < model.items().size(); ++i) {
        if (model.items()[i].name == "Gamma") {
            gamma = i;
        }
    }
    REQUIRE(model.remove(gamma).ok());
    CHECK(model.items().size() == 2);
    CHECK(f.repository.projects.size() == 2);
    CHECK_FALSE(model.lastError().has_value());
}

// ---- R2-07 ----

TEST_CASE("library: sorted newest first, undated last by name", "[unit][presentation]") {
    Lib f;
    auto c = testing::makeProject("c", "Charlie");
    c.meta.modifiedAt = "2021-01-02T08:00:00Z";
    f.repository.projects["c"] = c;
    f.repository.projects["a0"] = testing::makeProject("a0", "Aardvark");
    LibraryModel const model{f.facade};
    REQUIRE(model.items().size() == 4);
    CHECK(model.items()[0].name == "Charlie");
    CHECK(model.items()[1].name == "Alpha");
    CHECK(model.items()[2].name == "Aardvark");
    CHECK(model.items()[3].name == "Beta");
}

TEST_CASE("library: edited text is today, yesterday or a date", "[unit][presentation]") {
    Fixture f;
    const auto now = std::chrono::system_clock::now();
    const auto stamp = [](std::chrono::system_clock::time_point tp) {
        const auto sec = std::chrono::floor<std::chrono::seconds>(tp);
        const auto day = std::chrono::floor<std::chrono::days>(sec);
        const std::chrono::year_month_day ymd{day};
        const std::chrono::hh_mm_ss hms{sec - day};
        std::tm utc{};
        utc.tm_year = static_cast<int>(ymd.year()) - 1900;
        utc.tm_mon = static_cast<int>(static_cast<unsigned>(ymd.month())) - 1;
        utc.tm_mday = static_cast<int>(static_cast<unsigned>(ymd.day()));
        utc.tm_hour = static_cast<int>(hms.hours().count());
        utc.tm_min = static_cast<int>(hms.minutes().count());
        utc.tm_sec = static_cast<int>(hms.seconds().count());
        char buffer[32];
        std::strftime(buffer, sizeof buffer, "%Y-%m-%dT%H:%M:%SZ", &utc);
        return std::string{buffer};
    };
    auto t = testing::makeProject("t", "T");
    t.meta.modifiedAt = stamp(now);
    auto y = testing::makeProject("y", "Y");
    y.meta.modifiedAt = stamp(now - std::chrono::hours{24});
    auto o = testing::makeProject("o", "O");
    o.meta.modifiedAt = "2020-03-05T09:07:00Z";
    f.repository.projects = {{"t", t}, {"y", y}, {"o", o}};
    LibraryModel const model{f.facade};
    for (const auto& item : model.items()) {
        if (item.name == "T") {
            CHECK(item.modified.starts_with("Edited today, "));
        } else if (item.name == "Y") {
            CHECK(item.modified.starts_with("Edited yesterday, "));
        } else {
            CHECK(item.modified == "Edited 5 Mar 2020, 09:07");
        }
    }
}

TEST_CASE("library: Untitled gets the smallest free number", "[unit][presentation]") {
    Fixture f;
    f.repository.projects["z"] = testing::makeProject("z", "Zed");
    LibraryModel model{f.facade};
    const auto first = model.createUntitled();
    REQUIRE(first.ok());
    REQUIRE(model.createUntitled().ok());
    REQUIRE(model.createUntitled().ok());
    std::vector<std::string> names;
    for (const auto& item : model.items()) {
        names.push_back(item.name);
    }
    std::sort(names.begin(), names.end());
    CHECK(names == std::vector<std::string>{"Untitled", "Untitled 2", "Untitled 3", "Zed"});
    CHECK(model.indexOf(first.value()).has_value());
    CHECK_FALSE(model.indexOf(model::ProjectId{"nope"}).has_value());
}

TEST_CASE("library: rename validates 1-100 characters and trims", "[unit][presentation]") {
    Lib f;
    LibraryModel model{f.facade};
    const auto r = model.rename(0, "   ");
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().message == "Name must have 1\xE2\x80\x93"
                               "100 characters");
    CHECK(model.lastError() == r.error().message);
    CHECK_FALSE(model.rename(0, std::string(101, 'x')).ok());
    CHECK_FALSE(model.rename(9, "x").ok());
    CHECK(model.items()[0].name == "Alpha");
}

TEST_CASE("library: export file name replaces forbidden characters", "[unit][presentation]") {
    Fixture f;
    f.repository.projects["x"] = testing::makeProject("x", "a/b\\c:d*e?f\"g<h>i|j");
    LibraryModel const model{f.facade};
    CHECK(model.exportFileName(0) == "a-b-c-d-e-f-g-h-i-j.midisurface");
    CHECK(model.exportFileName(5).empty());
}

TEST_CASE("library: issue lines show path and message", "[unit][presentation]") {
    foundation::Error e{foundation::ErrorCategory::validation, "E_X", "bad", "", {}};
    e.issues.push_back({foundation::IssueSeverity::error, "E_A", "/pages/0/name", "too long"});
    e.issues.push_back({foundation::IssueSeverity::error, "E_B", "", "not JSON"});
    const auto lines = LibraryModel::issueLines(e);
    REQUIRE(lines.size() == 2);
    CHECK(lines[0] == "/pages/0/name: too long");
    CHECK(lines[1] == "(file): not JSON");
    CHECK(
        LibraryModel::issueLines(foundation::Error{foundation::ErrorCategory::io, "c", "m", "", {}})
            .size() == 1);
}

TEST_CASE("library: rename, duplicate, export and import through the facade",
          "[unit][presentation]") {
    Lib f;
    LibraryModel model{f.facade};
    const auto index = *model.indexOf(model::ProjectId{"b"});
    REQUIRE(model.rename(index, "  Gamma ").ok());
    CHECK(model.items()[*model.indexOf(model::ProjectId{"b"})].name == "Gamma");
    const auto copy = model.duplicate(*model.indexOf(model::ProjectId{"b"}));
    REQUIRE(copy.ok());
    CHECK(model.items().size() == 3);
    const auto json = model.exportBytes(*model.indexOf(model::ProjectId{"b"}));
    REQUIRE(json.ok());
    const auto imported = model.importBytes(json.value(), application::ImportMode::keepBoth);
    REQUIRE(imported.ok());
    CHECK(model.items().size() == 4);
    CHECK_FALSE(model.importBytes(json.value(), application::ImportMode::refuseExisting).ok());
}

TEST_CASE("library: a failed create is shown and refresh clears it", "[unit][presentation]") {
    Lib f;
    LibraryModel model{f.facade};
    f.repository.failSave = true;
    CHECK_FALSE(model.create("New").ok());
    CHECK(model.lastError().has_value());
    f.repository.failSave = false;
    model.refresh();
    CHECK_FALSE(model.lastError().has_value());
    CHECK(model.items().size() == 2);
}

TEST_CASE("library: every item operation refuses an index that is not there",
          "[unit][presentation]") {
    Lib f;
    LibraryModel model{f.facade};
    CHECK_FALSE(model.rename(99, "x").ok());
    CHECK_FALSE(model.duplicate(99).ok());
    CHECK_FALSE(model.exportBytes(99).ok());
    CHECK(model.exportBytes(99).error().code == "presentation.library.no_such_item");
}

TEST_CASE("library: the edit time is shown as text whatever the file says",
          "[unit][presentation]") {
    Lib f;
    const auto shown = [&](const std::string& iso) {
        f.repository.projects["a"].meta.modifiedAt = iso;
        LibraryModel const model{f.facade};
        return model.items()[0].modified;
    };
    CHECK(shown("garbage") == "garbage");
    CHECK(shown("2020-13-45T10:00:00Z") == "2020-13-45T10:00:00Z");
    const auto now = std::chrono::system_clock::now();
    const auto day = std::chrono::year_month_day{std::chrono::floor<std::chrono::days>(now)};
    const auto stamp = [](std::chrono::year_month_day d) {
        char text[32];
        std::snprintf(text, sizeof text, "%04d-%02u-%02uT10:30:00Z", static_cast<int>(d.year()),
                      static_cast<unsigned>(d.month()), static_cast<unsigned>(d.day()));
        return std::string{text};
    };
    CHECK(shown(stamp(day)) == "Edited today, 10:30");
    CHECK(shown(stamp(std::chrono::year_month_day{
              std::chrono::sys_days{day} - std::chrono::days{1}})) == "Edited yesterday, 10:30");
    const auto older = shown(
        stamp(std::chrono::year_month_day{std::chrono::sys_days{day} - std::chrono::days{3}}));
    CHECK(older.starts_with("Edited "));
    CHECK(older.ends_with(", 10:30"));
}

TEST_CASE("library: a row carries its meta line, built-in tag and layout thumbnail",
          "[unit][presentation]") {
    Lib f;
    auto c = testing::makeProject("c", "Club", 2);
    c.meta.author = application::kBuiltinAuthor;
    model::Binding b;
    b.source = "value";
    b.message = model::CcSpec{std::uint8_t{3}, 7};
    c.pages[0].controls[0].bindings.push_back(b);  // channel 3; the fader has none
    c.pages[0].controls[0].style.color = "palette.violet";
    auto label = testing::makeControl("l0", "label");
    c.pages[1].controls.push_back(label);  // labels and groups are not counted
    c.pages[0].controls[1].bindings.push_back(b);
    std::get<model::CcSpec>(c.pages[0].controls[1].bindings[0].message).channel.reset();
    f.repository.projects["c"] = c;
    LibraryModel const model{f.facade};
    const auto i = model.indexOf(model::ProjectId{"c"});
    REQUIRE(i.has_value());
    const auto& item = model.items()[*i];
    CHECK(item.builtIn);
    CHECK(item.meta == "2 PAGES \xC2\xB7 4 CONTROLS \xC2\xB7 CH 1\xE2\x80\x93"
                       "3");
    CHECK(item.aspect == 400.F / 300.F);
    using Shape = LibraryModel::Mark::Shape;
    const std::vector<LibraryModel::Mark> expected{
        {{20.F / 400, 20.F / 300, 100.F / 400, 100.F / 300}, Shape::dot, "palette.violet.base"},
        {{200.F / 400, 20.F / 300, 60.F / 400, 200.F / 300}, Shape::bar, "palette.amber.base"}};
    CHECK(item.thumbnail == expected);

    const auto& alpha = model.items()[0];
    CHECK_FALSE(alpha.builtIn);
    CHECK(alpha.meta == "1 PAGE \xC2\xB7 2 CONTROLS \xC2\xB7 CH 1");
}

TEST_CASE("library: a duplicate of a built-in is not tagged built-in", "[unit][presentation]") {
    Lib f;
    auto c = testing::makeProject("c", "Club");
    c.meta.author = application::kBuiltinAuthor;
    f.repository.projects["c"] = c;
    LibraryModel model{f.facade};
    const auto copy = model.duplicate(*model.indexOf(model::ProjectId{"c"}));
    REQUIRE(copy.ok());
    CHECK_FALSE(model.items()[*model.indexOf(copy.value())].builtIn);
}
