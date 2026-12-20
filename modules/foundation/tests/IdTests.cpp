#include "ms/foundation/Id.h"

#include <catch2/catch_test_macros.hpp>

#include <functional>
#include <string>
#include <type_traits>
#include <unordered_set>

namespace {
struct A {};
struct B {};
using IdA = ms::foundation::Id<A>;
using IdB = ms::foundation::Id<B>;
}  // namespace

TEST_CASE("Ids of different tags do not convert", "[unit][foundation]") {
    STATIC_REQUIRE_FALSE(std::is_convertible_v<IdA, IdB>);
    STATIC_REQUIRE_FALSE(std::is_constructible_v<IdA, IdB>);
    STATIC_REQUIRE_FALSE(std::is_assignable_v<IdA&, IdB>);
    STATIC_REQUIRE_FALSE(std::is_convertible_v<std::string, IdA>);  // explicit construction only
}

TEST_CASE("A default-constructed Id is empty", "[unit][foundation]") {
    REQUIRE(IdA{}.isEmpty());
    REQUIRE(IdA{}.value().empty());
    REQUIRE_FALSE(IdA{"x"}.isEmpty());
}

TEST_CASE("Id validates nothing and keeps its text", "[unit][foundation]") {
    REQUIRE(IdA{"not a valid id!"}.value() == "not a valid id!");
}

TEST_CASE("Ids compare by text and are case-sensitive", "[unit][foundation]") {
    REQUIRE(IdA{"vol-1"} == IdA{"vol-1"});
    REQUIRE(IdA{"vol-1"} != IdA{"Vol-1"});
    REQUIRE(IdA{"a"} < IdA{"b"});
    REQUIRE_FALSE(IdA{"b"} < IdA{"a"});
    REQUIRE(IdA{"a"} <= IdA{"a"});
    REQUIRE(IdA{"a"} >= IdA{"a"});
}

TEST_CASE("Ids hash by text", "[unit][foundation]") {
    REQUIRE(std::hash<IdA>{}(IdA{"k"}) == std::hash<IdA>{}(IdA{"k"}));
    std::unordered_set<IdA> set{IdA{"k"}, IdA{"m"}};
    set.insert(IdA{"k"});
    REQUIRE(set.size() == 2);
}
