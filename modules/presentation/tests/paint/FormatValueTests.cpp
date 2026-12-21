#include "ms/presentation/paint/Painters.h"

#include <catch2/catch_test_macros.hpp>

using namespace ms::presentation;

TEST_CASE("paint: bipolar fader preset default reads 0", "[unit][presentation]") {
    CHECK(formatValue(64.0 / 127.0, -64, 63, 0, "") == "0");
}

TEST_CASE("paint: formatValue value text table (DESIGN_SYSTEM 6.4)", "[unit][presentation]") {
    CHECK(formatValue(0.0, 0, 127, 0, "") == "0");
    CHECK(formatValue(1.0, 0, 127, 0, "") == "127");
    CHECK(formatValue(0.5, 0, 127, 0, "") == "64");    // 63.5 rounds away from zero
    CHECK(formatValue(0.5, -127, 0, 0, "") == "-64");  // -63.5 rounds away from zero
    CHECK(formatValue(0.5, 0, 1, 1, "") == "0.5");
    CHECK(formatValue(0.25, 0, 1, 3, "") == "0.250");     // exactly `decimals` digits
    CHECK(formatValue(0.5, 0, 127, 0, "dB") == "64 dB");  // one space before the unit
    CHECK(formatValue(0.75, -60, 6, 1, "dB") == "-10.5 dB");
    CHECK(formatValue(1.0, 127, 0, 0, "") == "0");  // reversed display range
    CHECK(formatValue(0.0, 127, 0, 0, "") == "127");
    CHECK(formatValue(0.001, -1, 0, 1, "") == "-1.0");
    CHECK(formatValue(0.5, -0.04, 0.04, 1, "") == "0.0");  // rounds to zero: no sign
    CHECK(formatValue(-1.0, 0, 10, 0, "") == "0");         // position clamped
    CHECK(formatValue(2.0, 0, 10, 0, "") == "10");
}

TEST_CASE("paint: formatValue keeps at most 12 glyphs, dropping the unit first",
          "[unit][presentation]") {
    CHECK(formatValue(1.0, 0, 1000000, 4, "") == "1000000.0000");  // exactly 12
    CHECK(formatValue(1.0, 0, 100000, 4, "dB") == "100000.0000");  // unit dropped
    CHECK(formatValue(1.0, 0, 9999, 2, "ms") == "9999.00 ms");
    CHECK(formatValue(1.0, 0, 10000000, 4, "").size() == 12);  // truncated
}
