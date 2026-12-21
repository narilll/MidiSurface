#include "ms/mapping/CompiledSurface.h"

// ponytail: contract stub, WP-04 replaces it

namespace ms::mapping {

std::uint16_t RangeMapping::toRaw(double /*v*/) const { return min; }

double RangeMapping::toNormalised(std::uint16_t /*raw*/) const { return 0; }

std::uint8_t RangeMapping::noteVelocity(double /*v*/) const { return 1; }

foundation::Result<CompiledSurface> compile(const model::Project& /*project*/,
                                            const registry::ControlTypeRegistry& /*types*/,
                                            std::uint32_t /*generation*/) {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "", "", {}};
}

}  // namespace ms::mapping
