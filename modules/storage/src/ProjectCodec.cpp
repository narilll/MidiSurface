#include "ms/storage/ProjectCodec.h"

// ponytail: contract stub, WP-07 replaces it

namespace ms::storage {

foundation::Result<LoadedProject> ProjectCodec::decode(std::string_view /*json*/,
                                                       const registry::ControlTypeRegistry& /*t*/) {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "", "", {}};
}

std::string ProjectCodec::encode(const model::Project& /*project*/,
                                 const registry::ControlTypeRegistry& /*types*/) {
    return {};
}

}  // namespace ms::storage
