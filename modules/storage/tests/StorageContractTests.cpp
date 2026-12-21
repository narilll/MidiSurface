#include "ms/storage/FileProjectRepository.h"
#include "ms/storage/ProjectCodec.h"
#include "ms/storage/ProjectRepository.h"

#include <catch2/catch_test_macros.hpp>

#include <type_traits>

using namespace ms::storage;

TEST_CASE("contract: storage headers compile", "[unit][storage]") {
    STATIC_REQUIRE(std::is_base_of_v<ProjectRepository, FileProjectRepository>);
    STATIC_REQUIRE(kCurrentSchemaVersion == 1);
    CHECK(ProjectSummary{} == ProjectSummary{});
}
