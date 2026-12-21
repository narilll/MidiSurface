#include "ms/registry/ControlTypeRegistry.h"

#include <catch2/catch_test_macros.hpp>

using namespace ms::registry;

TEST_CASE("contract: registry header compiles and the inline helpers work", "[unit][registry]") {
    ControlTypeRegistry types;
    ControlTypeDefinition knob;
    knob.id = "knob";
    knob.properties.push_back(PropertyDescriptor{
        "decimals", "Decimals", PropertyType::integer, std::int64_t{0}, 0, 4, 0, {}});
    REQUIRE(types.add(knob).ok());
    CHECK_FALSE(types.add(knob).ok());
    REQUIRE(types.find("knob") != nullptr);
    CHECK(types.all().size() == 1);

    const ms::model::PropertyBag props;
    CHECK(effectiveNumber(knob, props.with("decimals", std::int64_t{2}), "decimals") == 2.0);
    CHECK(effectiveNumber(knob, props, "decimals") == 0.0);
    CHECK_FALSE(effectiveBool(knob, props, "missing"));
    CHECK(effectiveString(knob, props, "missing").empty());
}
