#pragma once

#include "ms/foundation/Result.h"
#include "ms/model/Project.h"

#include <string_view>

namespace ms::storage {

// Stages 0 and 1 of DATA_MODEL.md §11.1 only (read, structural checks, model construction), without
// model::validateProject or registry::validate. ProjectCodec::decode and the repository's list()
// build on it; unit tests use it as a seam. Errors as in ProjectCodec::decode. Thread: any.
[[nodiscard]] foundation::Result<model::Project> decodeStructural(std::string_view json);

}  // namespace ms::storage
