#pragma once

// Stress-test knobs of TESTING.md §9: MS_STRESS_ITERATIONS raises the default work count,
// MS_STRESS_SEED replays a seeded run. Test support only.

#include <cstdint>
#include <cstdlib>

namespace ms::foundation {

[[nodiscard]] inline std::uint64_t envNumber(const char* name, std::uint64_t fallback) {
    // NOLINTNEXTLINE(concurrency-mt-unsafe): read once before any worker thread starts
    const char* text = std::getenv(name);
    if (text == nullptr || *text == '\0') {
        return fallback;
    }
    return std::strtoull(text, nullptr, 10);
}

[[nodiscard]] inline std::uint64_t stressIterations(std::uint64_t fallback) {
    return envNumber("MS_STRESS_ITERATIONS", fallback);
}

[[nodiscard]] inline std::uint64_t stressSeed() { return envNumber("MS_STRESS_SEED", 20261221U); }

}  // namespace ms::foundation
