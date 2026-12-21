#include "ms/design/Theme.h"

// ponytail: contract stub, WP-06 replaces it (a small table so others can run)

namespace ms::design {

ResolvedTheme builtinDark() {
    return ResolvedTheme{{
                             {"color.surface.base", Rgba{0x0E, 0x0F, 0x12, 255}},
                             {"color.surface.chrome", Rgba{0x14, 0x16, 0x1A, 255}},
                             {"color.surface.raised", Rgba{0x1A, 0x1C, 0x21, 255}},
                             {"color.text.primary", Rgba{0xEC, 0xEE, 0xF2, 255}},
                             {"color.text.secondary", Rgba{0xA9, 0xAE, 0xB8, 255}},
                             {"palette.amber.base", Rgba{0xFF, 0xB2, 0x24, 255}},
                             {"palette.amber.dim", Rgba{0x4C, 0x3D, 0x22, 255}},
                             {"palette.amber.bright", Rgba{0xFF, 0xC5, 0x5B, 255}},
                             {"palette.amber.onColor", Rgba{0x0E, 0x0F, 0x12, 255}},
                         },
                         {}};
}

}  // namespace ms::design
