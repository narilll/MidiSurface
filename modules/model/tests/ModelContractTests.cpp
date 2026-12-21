#include "ms/model/Operations.h"
#include "ms/model/Project.h"

#include <catch2/catch_test_macros.hpp>

using namespace ms::model;

TEST_CASE("contract: model headers compile and the inline helpers work", "[unit][model]") {
    const PropertyBag bag = PropertyBag{}.with("label", std::string{"Cutoff"}).with("label", true);
    REQUIRE(bag.entries.size() == 1);
    CHECK(*bag.find("label") == PropertyValue{true});
    CHECK(bag.find("missing") == nullptr);

    Binding binding;
    binding.message = ProgramChangeSpec{std::nullopt, std::uint8_t{1}};
    CHECK(valueKind(binding) == BindingValueKind::event);
    binding.message = CcSpec{std::nullopt, 74};
    CHECK(valueKind(binding) == BindingValueKind::value);

    const Project project;
    CHECK(project == Project{});
}
