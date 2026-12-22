#pragma once

#include "ms/application/Haptics.h"

#include <vector>

namespace ms::application {

// Test double: records every played feel.
class RecordingHaptics final : public Haptics {
public:
    [[nodiscard]] bool available() const override { return isAvailable; }
    void play(control_engine::Feel feel) override { played.push_back(feel); }

    bool isAvailable = true;
    std::vector<control_engine::Feel> played;
};

}  // namespace ms::application
