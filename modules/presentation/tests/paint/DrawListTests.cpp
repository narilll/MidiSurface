#include "ms/presentation/paint/DrawList.h"

#include <catch2/catch_test_macros.hpp>

using namespace ms::presentation;

TEST_CASE("paint: toText writes one stable line per command", "[unit][presentation]") {
    DrawList list;
    const ms::design::Rgba red{0xFF, 0x00, 0x10, 255};
    const ms::design::Rgba translucent{0x01, 0x02, 0x03, 0x99};
    list.commands.emplace_back(draw::Rectangle{{0, 0, 10, 20.5F}, Fill{red}});
    list.commands.emplace_back(draw::RoundedRectangle{{1, 2, 3, 4}, 8, Stroke{translucent, 1.5F}});
    list.commands.emplace_back(draw::Ellipse{{-0.001F, 0, 28, 28}, Fill{red}});
    list.commands.emplace_back(draw::Arc{{44, 44}, 40.5F, -2.36F, 0, Stroke{red, 7}});
    list.commands.emplace_back(draw::Line{{0, 1}, {2, 3}, Stroke{red, 1}});
    list.commands.emplace_back(draw::Text{
        {0, 0, 50, 18}, "Cut", FontSpec{12, FontWeight::semibold}, red, TextAlign::right});
    CHECK(toText(list) == "rect 0 0 10 20.5 fill #FF0010\n"
                          "rrect 1 2 3 4 r8 stroke #01020399 1.5\n"
                          "ellipse 0 0 28 28 fill #FF0010\n"
                          "arc 44 44 r40.5 -2.36 0 stroke #FF0010 7\n"
                          "line 0 1 2 3 stroke #FF0010 1\n"
                          "text 0 0 50 18 \"Cut\" 12 semibold #FF0010 right\n");
}

TEST_CASE("paint: toText of an empty list is empty", "[unit][presentation]") {
    CHECK(toText(DrawList{}).empty());
}
