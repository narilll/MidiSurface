#include "ms/presentation/paint/Painters.h"

// ponytail: contract stub, WP-06 replaces it

namespace ms::presentation {

void registerBuiltinPainters(PainterRegistry& /*registry*/) {}

std::string formatValue(double /*position*/, double /*displayMin*/, double /*displayMax*/,
                        int /*decimals*/, std::string_view /*unit*/) {
    return {};
}

}  // namespace ms::presentation
