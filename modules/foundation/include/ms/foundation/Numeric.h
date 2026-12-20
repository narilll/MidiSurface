#pragma once

#include <concepts>

namespace ms::foundation {

// NaN and -infinity give 0, +infinity gives 1, otherwise the value clamped to [0, 1].
template <std::floating_point T>
[[nodiscard]] constexpr T clamp01(T v) noexcept {
    if (!(v > T{0})) {  // also catches NaN
        return T{0};
    }
    return v > T{1} ? T{1} : v;
}

}  // namespace ms::foundation
