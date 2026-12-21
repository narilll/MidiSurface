#include "PresentationFixture.h"

#include "ms/presentation/library/LibraryModel.h"

#include <catch2/catch_test_macros.hpp>

using namespace ms;
using namespace ms::presentation;
using testing::Fixture;

namespace {

struct Lib : Fixture {
    Lib() {
        auto a = testing::makeProject("a", "Alpha");
        a.meta.modifiedAt = "2026-12-21T10:30:00Z";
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

TEST_CASE("library: lists the projects of the library",
          "[unit][presentation][.pending][needs:WP-08]") {
    Lib f;
    LibraryModel model{f.facade};
    REQUIRE(model.items().size() == 2);
    CHECK(model.items()[0].name == "Alpha");
    CHECK(model.items()[0].modified == "2026-12-21 10:30");
    CHECK(model.items()[1].name == "Beta");
    CHECK(model.items()[1].modified.empty());
    CHECK_FALSE(model.lastError().has_value());
}

TEST_CASE("library: open enters the requested mode",
          "[unit][presentation][.pending][needs:WP-08]") {
    Lib f;
    LibraryModel model{f.facade};
    REQUIRE(model.open(1, application::Mode::edit).ok());
    CHECK(f.facade.mode() == application::Mode::edit);
    CHECK(f.facade.project().meta.name == "Beta");
}

TEST_CASE("library: create adds an item, remove deletes it",
          "[unit][presentation][.pending][needs:WP-08]") {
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
