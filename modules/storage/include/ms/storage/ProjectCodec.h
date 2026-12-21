#pragma once

#include "ms/foundation/Error.h"
#include "ms/foundation/Result.h"
#include "ms/model/Project.h"
#include "ms/registry/ControlTypeRegistry.h"

#include <string>
#include <string_view>
#include <vector>

namespace ms::storage {

inline constexpr int kCurrentSchemaVersion = 1;

// No operator==: foundation::ValidationIssue has none.
struct LoadedProject {
    model::Project project;
    std::vector<foundation::ValidationIssue> warnings;
};

// JSON of DATA_MODEL.md <-> model::Project (WP-07). nlohmann/json stays inside storage/src.
// Thread: any.
class ProjectCodec {
public:
    // E_JSON_SYNTAX, E_VERSION_NEWER, structural checks, then model::validateProject and
    // registry::validate. Errors: Error{validation} with at most 100 issues.
    [[nodiscard]] static foundation::Result<LoadedProject>
    decode(std::string_view json, const registry::ControlTypeRegistry& types);
    // Canonical form of DATA_MODEL.md §3.8, schemaVersion kCurrentSchemaVersion.
    [[nodiscard]] static std::string encode(const model::Project& project,
                                            const registry::ControlTypeRegistry& types);
};

}  // namespace ms::storage
