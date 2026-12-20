#include "ms/foundation/Error.h"
#include "ms/foundation/Result.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using ms::foundation::Error;
using ms::foundation::ErrorCategory;
using ms::foundation::hasErrors;
using ms::foundation::IssueSeverity;
using ms::foundation::Result;
using ms::foundation::ValidationIssue;

namespace {

Error makeError(std::string code) {
    return Error{ErrorCategory::validation, std::move(code), "message", "/path", {}};
}

}  // namespace

TEST_CASE("Result holds a value", "[unit][foundation]") {
    const Result<int> r{42};
    REQUIRE(r.ok());
    REQUIRE(r.value() == 42);
}

TEST_CASE("Result holds an error", "[unit][foundation]") {
    const Result<int> r{makeError("storage.io.write_failed")};
    REQUIRE_FALSE(r.ok());
    REQUIRE(r.error().code == "storage.io.write_failed");
    REQUIRE(r.error().category == ErrorCategory::validation);
}

TEST_CASE("Result moves its value out of an rvalue", "[unit][foundation]") {
    Result<std::string> r{std::string("payload")};
    const std::string moved = std::move(r).value();
    REQUIRE(moved == "payload");
}

namespace {
Result<std::vector<std::string>> makeNames() {
    return std::vector<std::string>{"alpha", "beta", "gamma"};
}
Result<std::vector<std::string>> makeFailure() { return makeError("E_NONE"); }
}  // namespace

TEST_CASE("Result keeps a value usable in a range-for over a temporary", "[unit][foundation]") {
    std::string joined;
    for (const auto& name : makeNames().value()) {
        joined += name;
    }
    REQUIRE(joined == "alphabetagamma");
}

TEST_CASE("Result keeps an error usable in a range-for over a temporary", "[unit][foundation]") {
    Error e = makeError("E_LOOP");
    e.issues.push_back({IssueSeverity::error, "E_A", "/a", "a"});
    e.issues.push_back({IssueSeverity::error, "E_B", "/b", "b"});
    const auto fail = [&e]() -> Result<int> { return e; };
    const auto failVoid = [&e]() -> Result<void> { return e; };
    std::string codes;
    for (const auto& issue : fail().error().issues) {
        codes += issue.code;
    }
    for (const auto& issue : failVoid().error().issues) {
        codes += issue.code;
    }
    REQUIRE(codes == "E_AE_BE_AE_B");
    REQUIRE(makeFailure().error().code == "E_NONE");
}

TEST_CASE("map on a named Result transforms only values", "[unit][foundation]") {
    const Result<int> good{21};
    const auto doubled = good.map([](int v) { return v * 2; });
    REQUIRE(doubled.ok());
    REQUIRE(doubled.value() == 42);
    REQUIRE(good.value() == 21);  // the source is untouched

    bool called = false;
    const Result<int> bad{makeError("E_X")};
    const auto failed = bad.map([&called](int v) {
        called = true;
        return v;
    });
    REQUIRE_FALSE(failed.ok());
    REQUIRE(failed.error().code == "E_X");
    REQUIRE_FALSE(called);
}

TEST_CASE("andThen on a named Result stops at the first error", "[unit][foundation]") {
    const auto half = [](int v) -> Result<int> {
        if (v % 2 != 0) {
            return makeError("E_ODD");
        }
        return v / 2;
    };
    const Result<int> good{8};
    REQUIRE(good.andThen(half).andThen(half).value() == 2);

    const Result<int> odd{3};
    const auto failed = odd.andThen(half);
    REQUIRE_FALSE(failed.ok());
    REQUIRE(failed.error().code == "E_ODD");

    int calls = 0;
    const Result<int> bad{makeError("E_FIRST")};
    const auto skipped = bad.andThen([&calls, &half](int v) {
        ++calls;
        return half(v);
    });
    REQUIRE(skipped.error().code == "E_FIRST");
    REQUIRE(calls == 0);
}

TEST_CASE("map transforms only values", "[unit][foundation]") {
    const auto doubled = Result<int>{21}.map([](int v) { return v * 2; });
    REQUIRE(doubled.ok());
    REQUIRE(doubled.value() == 42);

    const auto text = Result<int>{7}.map([](int v) { return std::to_string(v); });
    REQUIRE(text.value() == "7");

    bool called = false;
    const auto failed = Result<int>{makeError("E_X")}.map([&called](int v) {
        called = true;
        return v;
    });
    REQUIRE_FALSE(failed.ok());
    REQUIRE(failed.error().code == "E_X");
    REQUIRE_FALSE(called);
}

TEST_CASE("andThen stops at the first error", "[unit][foundation]") {
    const auto half = [](int v) -> Result<int> {
        if (v % 2 != 0) {
            return makeError("E_ODD");
        }
        return v / 2;
    };
    REQUIRE(Result<int>{8}.andThen(half).andThen(half).value() == 2);

    int calls = 0;
    const auto counted = [&calls, &half](int v) {
        ++calls;
        return half(v);
    };
    const auto r = Result<int>{6}.andThen(counted).andThen(counted).andThen(counted);
    REQUIRE_FALSE(r.ok());
    REQUIRE(r.error().code == "E_ODD");
    REQUIRE(calls == 2);  // 6 -> 3, then 3 fails, the third step never runs

    const auto first = Result<int>{makeError("E_FIRST")}.andThen(counted);
    REQUIRE(first.error().code == "E_FIRST");
    REQUIRE(calls == 2);
}

TEST_CASE("Result of void succeeds and fails", "[unit][foundation]") {
    const Result<void> good;
    REQUIRE(good.ok());

    const Result<void> bad{makeError("E_VOID")};
    REQUIRE_FALSE(bad.ok());
    REQUIRE(bad.error().code == "E_VOID");

    bool called = false;
    const auto mapped = good.map([&called] {
        called = true;
        return 5;
    });
    REQUIRE(mapped.value() == 5);
    REQUIRE(called);

    called = false;
    REQUIRE_FALSE(bad.map([&called] {
                         called = true;
                         return 5;
                     })
                      .ok());
    REQUIRE_FALSE(called);

    const auto chained = good.andThen([]() -> Result<int> { return 9; });
    REQUIRE(chained.value() == 9);
    REQUIRE_FALSE(bad.andThen([]() -> Result<int> { return 9; }).ok());
}

TEST_CASE("Result accepts a custom error type", "[unit][foundation]") {
    const Result<int, std::string> r{std::string("boom")};
    REQUIRE_FALSE(r.ok());
    REQUIRE(r.error() == "boom");
}

TEST_CASE("Error keeps issues in order", "[unit][foundation]") {
    Error e = makeError("E_VALIDATION");
    e.issues.push_back({IssueSeverity::error, "E_B", "/b", "second letter"});
    e.issues.push_back({IssueSeverity::warning, "W_A", "/a", "first letter"});
    e.issues.push_back({IssueSeverity::error, "E_C", "/c", "third letter"});
    REQUIRE(e.issues.size() == 3);
    REQUIRE(e.issues[0].code == "E_B");
    REQUIRE(e.issues[1].code == "W_A");
    REQUIRE(e.issues[1].severity == IssueSeverity::warning);
    REQUIRE(e.issues[2].path == "/c");
    REQUIRE(e.issues[2].message == "third letter");

    const Result<int> r{e};
    REQUIRE(r.error().issues.size() == 3);
    REQUIRE(r.error().issues[2].code == "E_C");
}

TEST_CASE("hasErrors ignores warnings", "[unit][foundation]") {
    std::vector<ValidationIssue> issues;
    REQUIRE_FALSE(hasErrors(issues));
    issues.push_back({IssueSeverity::warning, "W_PAGE_LAYOUT_MISSING", "/pages/0", "no layout"});
    REQUIRE_FALSE(hasErrors(issues));
    issues.push_back({IssueSeverity::error, "E_UNKNOWN_KEY", "/x", "unknown key"});
    REQUIRE(hasErrors(issues));
}
