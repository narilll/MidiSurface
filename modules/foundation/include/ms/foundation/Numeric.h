#pragma once

namespace ms::foundation {

// NaN and -infinity give 0, +infinity gives 1, otherwise the value clamped to [0, 1].
[[nodiscard]] constexpr float clamp01(float v) noexcept {
    if (!(v > 0.0F)) {  // also catches NaN
        return 0.0F;
    }
    return v > 1.0F ? 1.0F : v;
}

}  // namespace ms::foundation
