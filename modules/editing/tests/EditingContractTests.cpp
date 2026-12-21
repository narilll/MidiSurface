#include "ms/editing/Commands.h"
#include "ms/editing/DocumentHistory.h"
#include "ms/editing/EditCommand.h"

#include <catch2/catch_test_macros.hpp>

#include <type_traits>

using namespace ms::editing;

TEST_CASE("contract: editing headers compile", "[unit][editing]") {
    STATIC_REQUIRE(std::is_base_of_v<EditCommand, AddControlCommand>);
    STATIC_REQUIRE(std::is_base_of_v<EditCommand, SetBindingsCommand>);
    const ms::registry::ControlTypeRegistry types;
    const DocumentHistory history{ms::model::Project{}, types};
    CHECK_FALSE(history.canUndo());
    CHECK(RenameControlCommand{ms::model::ControlId{"k"}, "Knob"}.name() == "edit.rename");
}
