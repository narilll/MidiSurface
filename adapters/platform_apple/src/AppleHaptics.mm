#include "ms/platform_apple/AppleHaptics.h"

#import <Foundation/Foundation.h>
#if TARGET_OS_IOS
#import <UIKit/UIKit.h>
#endif

namespace ms::platform_apple {

#if TARGET_OS_IOS

struct AppleHaptics::Impl {
    Impl() : phone(UIDevice.currentDevice.userInterfaceIdiom == UIUserInterfaceIdiomPhone) {
        if (phone) {
            light = [[UIImpactFeedbackGenerator alloc] initWithStyle:UIImpactFeedbackStyleLight];
            medium = [[UIImpactFeedbackGenerator alloc] initWithStyle:UIImpactFeedbackStyleMedium];
            selection = [[UISelectionFeedbackGenerator alloc] init];
            [light prepare];
            [medium prepare];
            [selection prepare];
        }
    }

    bool phone;
    UIImpactFeedbackGenerator* light = nil;
    UIImpactFeedbackGenerator* medium = nil;
    UISelectionFeedbackGenerator* selection = nil;
};

bool AppleHaptics::available() const { return impl_->phone; }

void AppleHaptics::play(control_engine::Feel feel) {
    if (!impl_->phone) {
        return;
    }
    switch (feel) {
    case control_engine::Feel::press:
        [impl_->light impactOccurred];
        [impl_->light prepare];
        break;
    case control_engine::Feel::toggle:
        [impl_->medium impactOccurred];
        [impl_->medium prepare];
        break;
    case control_engine::Feel::step:
        [impl_->selection selectionChanged];
        [impl_->selection prepare];
        break;
    case control_engine::Feel::none:
        break;
    }
}

#else  // macOS: no Taptic Engine API; a documented no-op

struct AppleHaptics::Impl {};

bool AppleHaptics::available() const { return false; }

void AppleHaptics::play(control_engine::Feel /*feel*/) {}

#endif

AppleHaptics::AppleHaptics() : impl_(std::make_unique<Impl>()) {}

AppleHaptics::~AppleHaptics() = default;

}  // namespace ms::platform_apple
