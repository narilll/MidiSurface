#include "ms/foundation/Geometry.h"
#include "ms/foundation/Numeric.h"

#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <type_traits>

using ms::foundation::clamp01;
using ms::foundation::Point;
using ms::foundation::Rect;
using ms::foundation::Size;

namespace {
constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();
}  // namespace

TEST_CASE("Point, Size and Rect are plain aggregates that normalise nothing",
          "[unit][foundation]") {
    REQUIRE(Point{} == Point{0, 0});
    REQUIRE(Size{} == Size{0, 0});
    REQUIRE(Rect{} == Rect{0, 0, 0, 0});
    const Rect negative{1, 2, -3, -4};
    REQUIRE(negative.width == -3.0F);
    REQUIRE(negative.height == -4.0F);
    REQUIRE(Point{1, 2} != Point{1, 3});
    REQUIRE(Size{1, 2} != Size{2, 2});
    REQUIRE(Rect{1, 2, 3, 4} != Rect{1, 2, 3, 5});
}

TEST_CASE("Rect is empty when width or height is zero or negative", "[unit][foundation]") {
    REQUIRE_FALSE(Rect{0, 0, 1, 1}.isEmpty());
    REQUIRE(Rect{0, 0, 0, 1}.isEmpty());
    REQUIRE(Rect{0, 0, 1, 0}.isEmpty());
    REQUIRE(Rect{0, 0, -1, 1}.isEmpty());
    REQUIRE(Rect{0, 0, 1, -1}.isEmpty());
    REQUIRE(Rect{}.isEmpty());
}

TEST_CASE("Rect contains its edges as specified", "[unit][foundation]") {
    const Rect r{10, 20, 30, 40};            // x in [10, 40), y in [20, 60)
    REQUIRE(r.contains({10, 20}));           // left and top edges are inside
    REQUIRE(r.contains({39.5F, 59.5F}));     // just inside right and bottom
    REQUIRE_FALSE(r.contains({40, 30}));     // right edge is outside
    REQUIRE_FALSE(r.contains({20, 60}));     // bottom edge is outside
    REQUIRE_FALSE(r.contains({9.5F, 30}));   // left of the rect
    REQUIRE_FALSE(r.contains({20, 19.5F}));  // above the rect
    REQUIRE(r.contains({25, 40}));
}

TEST_CASE("Two adjacent rects never both contain a point", "[unit][foundation]") {
    const Rect left{0, 0, 10, 10};
    const Rect right{10, 0, 10, 10};
    for (const float px : {0.0F, 9.5F, 10.0F, 19.5F}) {
        const Point p{px, 5};
        REQUIRE_FALSE((left.contains(p) && right.contains(p)));
    }
    REQUIRE(right.contains({10, 5}));
    REQUIRE_FALSE(left.contains({10, 5}));
}

TEST_CASE("An empty Rect contains nothing", "[unit][foundation]") {
    REQUIRE_FALSE(Rect{5, 5, 0, 0}.contains({5, 5}));
    REQUIRE_FALSE(Rect{5, 5, 0, 10}.contains({5, 6}));
    REQUIRE_FALSE(Rect{5, 5, -10, 10}.contains({0, 6}));
    REQUIRE_FALSE(Rect{5, 5, -10, 10}.contains({5, 6}));
}

TEST_CASE("Rect intersects only on an overlap of positive area", "[unit][foundation]") {
    const Rect a{0, 0, 10, 10};
    REQUIRE(a.intersects({5, 5, 10, 10}));
    REQUIRE(a.intersects({2, 2, 1, 1}));            // inside
    REQUIRE(a.intersects({-5, -5, 20, 20}));        // covering
    REQUIRE_FALSE(a.intersects({10, 0, 10, 10}));   // touches on the right edge
    REQUIRE_FALSE(a.intersects({-10, 0, 10, 10}));  // touches on the left edge
    REQUIRE_FALSE(a.intersects({0, 10, 10, 10}));   // touches on the bottom edge
    REQUIRE_FALSE(a.intersects({0, -10, 10, 10}));  // touches on the top edge
    REQUIRE_FALSE(a.intersects({20, 20, 5, 5}));    // apart
    REQUIRE_FALSE(a.intersects({10, 10, 5, 5}));    // corner touch
}

TEST_CASE("An empty Rect intersects nothing", "[unit][foundation]") {
    const Rect a{0, 0, 10, 10};
    REQUIRE_FALSE(a.intersects({5, 5, 0, 0}));
    REQUIRE_FALSE(Rect{5, 5, 0, 0}.intersects(a));
    REQUIRE_FALSE(a.intersects({5, 5, 0, 3}));
    REQUIRE_FALSE(a.intersects({5, 5, -20, 20}));
    REQUIRE_FALSE(Rect{}.intersects(Rect{}));
}

TEST_CASE("Rect union and intersection", "[unit][foundation]") {
    const Rect a{0, 0, 10, 10};
    const Rect b{5, 5, 10, 10};
    REQUIRE(a.intersection(b) == Rect{5, 5, 5, 5});
    REQUIRE(b.intersection(a) == Rect{5, 5, 5, 5});
    REQUIRE(a.united(b) == Rect{0, 0, 15, 15});
    REQUIRE(b.united(a) == Rect{0, 0, 15, 15});
    REQUIRE(a.intersection({2, 3, 1, 1}) == Rect{2, 3, 1, 1});
    REQUIRE(a.united({-5, 2, 3, 3}) == Rect{-5, 0, 15, 10});
    REQUIRE(a.united({2, 3, 1, 1}) == a);
}

TEST_CASE("Rect intersection is all zero when the rects do not overlap", "[unit][foundation]") {
    const Rect a{0, 0, 10, 10};
    REQUIRE(a.intersection({10, 0, 10, 10}) == Rect{});  // touching
    REQUIRE(a.intersection({50, 50, 5, 5}) == Rect{});   // apart
    REQUIRE(a.intersection({5, 5, 0, 0}) == Rect{});     // empty operand
    REQUIRE(Rect{3, 3, 0, 5}.intersection(a) == Rect{});
}

TEST_CASE("Rect union ignores an empty operand", "[unit][foundation]") {
    const Rect a{1, 2, 3, 4};
    const Rect empty{100, 100, 0, 5};
    REQUIRE(a.united(empty) == a);
    REQUIRE(empty.united(a) == a);
    REQUIRE(a.united(Rect{100, 100, -5, -5}) == a);
    REQUIRE(empty.united(Rect{7, 7, 0, 0}) == empty);  // both empty: the first comes back
    REQUIRE(Rect{}.united(Rect{1, 1, 0, 0}) == Rect{});
}

TEST_CASE("Rect inset moves each side inwards", "[unit][foundation]") {
    REQUIRE(Rect{0, 0, 10, 20}.inset(2) == Rect{2, 2, 6, 16});
    REQUIRE(Rect{0, 0, 10, 20}.inset(0) == Rect{0, 0, 10, 20});
    REQUIRE(Rect{5, 5, 10, 20}.inset(-2) == Rect{3, 3, 14, 24});  // negative grows
}

TEST_CASE("Rect inset collapses an axis to its centre", "[unit][foundation]") {
    REQUIRE(Rect{0, 0, 10, 20}.inset(5) == Rect{5, 5, 0, 10});   // exactly twice on x
    REQUIRE(Rect{0, 0, 10, 20}.inset(8) == Rect{5, 8, 0, 4});    // x collapses, y shrinks
    REQUIRE(Rect{0, 0, 10, 20}.inset(12) == Rect{5, 10, 0, 0});  // both collapse
    REQUIRE(Rect{0, 0, 20, 10}.inset(8) == Rect{8, 5, 4, 0});    // y collapses, x shrinks
    REQUIRE(Rect{0, 0, -4, 10}.inset(1) == Rect{-2, 1, 0, 8});   // negative size keeps centre
}

template <class T>
static void checkClamp01() {
    constexpr T inf = std::numeric_limits<T>::infinity();
    REQUIRE(clamp01(std::numeric_limits<T>::quiet_NaN()) == T{0});
    REQUIRE(clamp01(-inf) == T{0});
    REQUIRE(clamp01(inf) == T{1});
    REQUIRE(clamp01(T{-0.25}) == T{0});
    REQUIRE(clamp01(T{1.25}) == T{1});
    REQUIRE(clamp01(T{0}) == T{0});
    REQUIRE(clamp01(T{1}) == T{1});
    REQUIRE(clamp01(T{0.5}) == T{0.5});
    STATIC_REQUIRE(std::is_same_v<decltype(clamp01(T{})), T>);
}

TEST_CASE("clamp01 clamps NaN to 0", "[unit][foundation]") {
    REQUIRE(clamp01(kNaN) == 0.0F);
    REQUIRE(clamp01(std::numeric_limits<double>::quiet_NaN()) == 0.0);
}

TEST_CASE("clamp01 maps the infinities and clamps the rest for float", "[unit][foundation]") {
    checkClamp01<float>();
}

TEST_CASE("clamp01 maps the infinities and clamps the rest for double", "[unit][foundation]") {
    checkClamp01<double>();
}

TEST_CASE("A Rect with a NaN size is empty and behaves as such", "[unit][foundation]") {
    const Rect a{0, 0, 10, 10};
    const Rect nanWidth{0, 0, kNaN, 5};
    const Rect nanHeight{0, 0, 5, kNaN};
    for (const Rect& n : {nanWidth, nanHeight}) {
        REQUIRE(n.isEmpty());
        REQUIRE_FALSE(n.contains({1, 1}));
        REQUIRE_FALSE(n.intersects(a));
        REQUIRE_FALSE(a.intersects(n));
        REQUIRE(n.intersection(a) == Rect{});
        REQUIRE(a.united(n) == a);
        REQUIRE(n.united(a) == a);
    }
}

TEST_CASE("Point, Size and Rect compare field by field", "[unit][foundation]") {
    REQUIRE(Point{1, 2} != Point{0, 2});
    REQUIRE(Size{1, 2} != Size{1, 3});
    REQUIRE(Rect{1, 2, 3, 4} != Rect{0, 2, 3, 4});
    REQUIRE(Rect{1, 2, 3, 4} != Rect{1, 0, 3, 4});
    REQUIRE(Rect{1, 2, 3, 4} != Rect{1, 2, 0, 4});
    REQUIRE(Rect{1, 2, 3, 4} == Rect{1, 2, 3, 4});
    REQUIRE(Point{1, 2} == Point{1, 2});
    REQUIRE(Size{1, 2} == Size{1, 2});
}
