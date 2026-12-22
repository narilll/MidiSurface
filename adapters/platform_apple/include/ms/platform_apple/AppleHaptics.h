#pragma once

#include "ms/application/Haptics.h"

#include <memory>

namespace ms::platform_apple {

// Haptics over UIKit's feedback generators: Light impact (press), Medium impact (toggle) and
// selection (step), prepared at construction and after every play. Available only on an iPhone
// (`userInterfaceIdiom == phone`); on an iPad and on macOS `available()` is false and `play` does
// nothing. The iOS "System Haptics" switch is honoured by UIKit. Construct, use and destroy on
// main.
class AppleHaptics final : public application::Haptics {
public:
    AppleHaptics();
    ~AppleHaptics() override;
    AppleHaptics(const AppleHaptics&) = delete;
    AppleHaptics& operator=(const AppleHaptics&) = delete;
    AppleHaptics(AppleHaptics&&) = delete;
    AppleHaptics& operator=(AppleHaptics&&) = delete;

    [[nodiscard]] bool available() const override;
    void play(control_engine::Feel feel) override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ms::platform_apple
