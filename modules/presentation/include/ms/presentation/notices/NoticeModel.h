#pragma once

#include "ms/application/AppFacade.h"
#include "ms/design/Theme.h"
#include "ms/foundation/Clock.h"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ms::presentation {

// Toasts and banners of UI_UX_SPEC §11 (R2-07): toasts expire after motion.duration.toastInfo /
// toastWarning (errors stay), at most three; banners portMissing, portUnmapped, saveFailed,
// dismissed until the project closes; nothing shown in Performance. Every operation: Thread: main.
class NoticeModel {
public:
    // Everything referenced outlives the model.
    NoticeModel(application::AppFacade& facade, const design::ResolvedTheme& theme,
                const foundation::Clock& clock);
    ~NoticeModel();
    NoticeModel(const NoticeModel&) = delete;
    NoticeModel& operator=(const NoticeModel&) = delete;
    NoticeModel(NoticeModel&&) = delete;
    NoticeModel& operator=(NoticeModel&&) = delete;

    struct Toast {
        std::uint64_t id = 0;
        application::Notice::Severity severity{};
        std::string text;
        friend bool operator==(const Toast&, const Toast&) = default;
    };
    struct Banner {
        std::string code;  // "portMissing", "portUnmapped", "saveFailed"
        std::string text;
        friend bool operator==(const Banner&, const Banner&) = default;
    };

    // Takes the facade's notices, expires toasts, re-evaluates banners; true when changed.
    [[nodiscard]] bool onFrame();
    [[nodiscard]] const std::vector<Toast>& toasts() const;  // oldest first
    [[nodiscard]] const std::vector<Banner>& banners() const;
    void dismissToast(std::uint64_t id);
    void dismissBanner(std::string_view code);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ms::presentation
