#include "PresentationFixture.h"

#include "ms/editing/Commands.h"
#include "ms/presentation/notices/NoticeModel.h"

#include <catch2/catch_test_macros.hpp>

#include <chrono>

using namespace ms;
using namespace ms::presentation;
using namespace std::chrono_literals;
using testing::Fixture;

namespace {

struct Notes : Fixture {
    NoticeModel model{facade, theme, clock};

    Notes() { repository.projects["demo"] = testing::makeProject("demo", "Demo"); }

    // Each open raises one warning toast with the same text.
    void raiseWarning() {
        repository.warnings = {{foundation::IssueSeverity::warning, "W", "/x", "w"}};
        REQUIRE(facade.openProject(model::ProjectId{"demo"}, application::Mode::edit).ok());
    }
    // A failing save raises one error toast.
    void raiseError() {
        REQUIRE(facade.execute(editing::RenameProjectCommand{"Changed"}).ok());
        repository.failSave = true;
        REQUIRE_FALSE(facade.saveNow());
    }
};

}  // namespace

TEST_CASE("notices: a warning toast lasts toastWarning and then goes", "[unit][presentation]") {
    Notes f;
    f.raiseWarning();
    CHECK(f.model.onFrame());
    REQUIRE(f.model.toasts().size() == 1);
    CHECK(f.model.toasts()[0].severity == application::Notice::Severity::warning);
    f.clock.advance(4999ms);
    CHECK_FALSE(f.model.onFrame());
    CHECK(f.model.toasts().size() == 1);
    f.clock.advance(1ms);
    CHECK(f.model.onFrame());
    CHECK(f.model.toasts().empty());
}

TEST_CASE("notices: an error toast stays until dismissed", "[unit][presentation]") {
    Notes f;
    REQUIRE(f.facade.openProject(model::ProjectId{"demo"}, application::Mode::edit).ok());
    f.facade.enterEdit();
    f.raiseError();
    (void)f.model.onFrame();
    REQUIRE(f.model.toasts().size() == 1);
    f.clock.advance(60s);
    (void)f.model.onFrame();
    REQUIRE(f.model.toasts().size() == 1);
    f.model.dismissToast(f.model.toasts()[0].id);
    CHECK(f.model.toasts().empty());
}

TEST_CASE("notices: the same notice restarts the timer instead of adding a toast",
          "[unit][presentation]") {
    Notes f;
    f.raiseWarning();
    (void)f.model.onFrame();
    f.clock.advance(4s);
    f.raiseWarning();
    (void)f.model.onFrame();
    CHECK(f.model.toasts().size() == 1);
    f.clock.advance(4s);  // 8 s after the first, 4 s after the second
    (void)f.model.onFrame();
    CHECK(f.model.toasts().size() == 1);
    f.clock.advance(1s);
    (void)f.model.onFrame();
    CHECK(f.model.toasts().empty());
}

TEST_CASE("notices: at most three toasts, the oldest non-error goes first",
          "[unit][presentation]") {
    Notes f;
    REQUIRE(f.facade.openProject(model::ProjectId{"demo"}, application::Mode::edit).ok());
    f.raiseError();  // error toast
    f.repository.failSave = false;
    // Distinct warning texts: the count of warnings differs per open.
    for (int n = 1; n <= 3; ++n) {
        f.repository.warnings.assign(static_cast<std::size_t>(n),
                                     {foundation::IssueSeverity::warning, "W", "/x", "w"});
        REQUIRE(f.facade.openProject(model::ProjectId{"demo"}, application::Mode::edit).ok());
    }
    (void)f.model.onFrame();
    REQUIRE(f.model.toasts().size() == 3);
    CHECK(f.model.toasts()[0].severity == application::Notice::Severity::error);
    CHECK(f.model.toasts()[1].text.find("2 warning") != std::string::npos);
    CHECK(f.model.toasts()[2].text.find("3 warning") != std::string::npos);
}

TEST_CASE("notices: saveFailed banner follows the facade and can be dismissed",
          "[unit][presentation]") {
    Notes f;
    REQUIRE(f.facade.openProject(model::ProjectId{"demo"}, application::Mode::edit).ok());
    f.raiseError();
    CHECK(f.model.onFrame());
    const auto has = [&](std::string_view code) {
        for (const auto& b : f.model.banners()) {
            if (b.code == code) {
                return true;
            }
        }
        return false;
    };
    CHECK(has("saveFailed"));
    f.model.dismissBanner("saveFailed");
    CHECK_FALSE(has("saveFailed"));
    (void)f.model.onFrame();
    CHECK_FALSE(has("saveFailed"));  // dismissed until the project closes
    f.repository.failSave = false;
    REQUIRE(f.facade.closeProject().ok());
    (void)f.model.onFrame();
    CHECK(f.model.banners().empty());
}

TEST_CASE("notices: portUnmapped shows with a project open and no port, nothing in Performance",
          "[unit][presentation]") {
    Notes f;
    CHECK_FALSE(f.model.onFrame());  // library: no banner
    REQUIRE(f.facade.openProject(model::ProjectId{"demo"}, application::Mode::edit).ok());
    REQUIRE(f.facade.selectInput(std::nullopt).ok());  // None, not the All devices default
    REQUIRE(f.facade.selectOutput(std::nullopt).ok());
    CHECK(f.model.onFrame());
    REQUIRE(f.model.banners().size() == 1);
    CHECK(f.model.banners()[0].code == "portUnmapped");
    f.facade.enterPerformance();
    CHECK(f.model.onFrame());
    CHECK(f.model.banners().empty());
    CHECK(f.model.toasts().empty());
}

TEST_CASE("notices: a notice raised in Performance waits until Performance ends",
          "[unit][presentation]") {
    Notes f;
    f.repository.warnings = {{foundation::IssueSeverity::warning, "W", "/x", "w"}};
    REQUIRE(f.facade.openProject(model::ProjectId{"demo"}, application::Mode::performance).ok());
    (void)f.model.onFrame();
    CHECK(f.model.toasts().empty());
    f.clock.advance(60s);
    (void)f.model.onFrame();
    f.facade.enterEdit();
    (void)f.model.onFrame();
    CHECK(f.model.toasts().size() == 1);
}
