#include "ms/presentation/notices/NoticeModel.h"

#include <algorithm>
#include <chrono>
#include <optional>
#include <set>

namespace ms::presentation {

namespace {

constexpr std::size_t kMaxToasts = 3;

}  // namespace

struct NoticeModel::Impl {
    Impl(application::AppFacade& f, const design::ResolvedTheme& t, const foundation::Clock& c)
        : facade(f), theme(t), clock(c) {}

    struct Slot {
        Toast toast;
        std::string code;
        std::optional<foundation::TimePoint> expires;  // errors stay
    };

    application::AppFacade& facade;
    const design::ResolvedTheme& theme;
    const foundation::Clock& clock;
    std::uint64_t nextId = 1;
    std::vector<Slot> slots;
    std::set<std::string, std::less<>> dismissed;
    std::vector<Toast> toasts;    // what is shown
    std::vector<Banner> banners;  // what is shown

    [[nodiscard]] std::optional<foundation::TimePoint> expiry(application::Notice::Severity sev) {
        using Severity = application::Notice::Severity;
        if (sev == Severity::error) {
            return std::nullopt;
        }
        const float ms = theme.number(sev == Severity::info ? "motion.duration.toastInfo"
                                                            : "motion.duration.toastWarning");
        return clock.now() + std::chrono::milliseconds{static_cast<long long>(ms)};
    }

    void add(application::Notice notice) {
        // UX-NOTE-02: the same code and text restarts the timer.
        for (auto& slot : slots) {
            if (slot.code == notice.code && slot.toast.text == notice.text) {
                slot.expires = expiry(slot.toast.severity);
                return;
            }
        }
        Slot slot{{nextId++, notice.severity, std::move(notice.text)},
                  std::move(notice.code),
                  expiry(notice.severity)};
        slots.push_back(std::move(slot));
        while (slots.size() > kMaxToasts) {
            // the oldest non-error toast, else the oldest
            auto victim = std::find_if(slots.begin(), slots.end(), [](const Slot& s) {
                return s.toast.severity != application::Notice::Severity::error;
            });
            slots.erase(victim == slots.end() ? slots.begin() : victim);
        }
    }

    [[nodiscard]] std::vector<Banner> evaluateBanners() {
        std::vector<Banner> out;
        if (facade.mode() == application::Mode::library) {
            dismissed.clear();  // the project closed
            return out;
        }
        if (facade.mode() == application::Mode::performance) {
            return out;
        }
        using routing::PortStatus;
        const auto in = facade.inputStatus();
        const auto outStatus = facade.outputStatus();
        const auto show = [&](const char* code, std::string text) {
            if (!dismissed.contains(code)) {
                out.push_back({code, std::move(text)});
            }
        };
        if (in == PortStatus::missing || outStatus == PortStatus::missing) {
            const auto ref =
                in == PortStatus::missing ? facade.selectedInput() : facade.selectedOutput();
            show("portMissing",
                 (ref ? ref->name : std::string{"A selected MIDI port"}) + " is not connected");
        }
        if (in == PortStatus::unmapped && outStatus == PortStatus::unmapped) {
            show("portUnmapped", "No MIDI port selected. Choose one in Connections.");
        }
        if (facade.saveFailing()) {
            show("saveFailed", "The project could not be saved");
        }
        return out;
    }
};

NoticeModel::NoticeModel(application::AppFacade& facade, const design::ResolvedTheme& theme,
                         const foundation::Clock& clock)
    : impl_(std::make_unique<Impl>(facade, theme, clock)) {}

NoticeModel::~NoticeModel() = default;

bool NoticeModel::onFrame() {
    auto& s = *impl_;
    // Performance shows no toasts: notices wait in the facade, their timers not yet started.
    while (s.facade.mode() != application::Mode::performance) {
        auto notice = s.facade.takeNotice();
        if (!notice) {
            break;
        }
        s.add(std::move(*notice));
    }
    const auto now = s.clock.now();
    std::erase_if(s.slots,
                  [&](const Impl::Slot& slot) { return slot.expires && *slot.expires <= now; });

    std::vector<Toast> toasts;
    if (s.facade.mode() != application::Mode::performance) {
        for (const auto& slot : s.slots) {
            toasts.push_back(slot.toast);
        }
    }
    auto banners = s.evaluateBanners();
    const bool changed = toasts != s.toasts || banners != s.banners;
    s.toasts = std::move(toasts);
    s.banners = std::move(banners);
    return changed;
}

const std::vector<NoticeModel::Toast>& NoticeModel::toasts() const { return impl_->toasts; }

const std::vector<NoticeModel::Banner>& NoticeModel::banners() const { return impl_->banners; }

void NoticeModel::dismissToast(std::uint64_t id) {
    auto& s = *impl_;
    std::erase_if(s.slots, [&](const Impl::Slot& slot) { return slot.toast.id == id; });
    std::erase_if(s.toasts, [&](const Toast& t) { return t.id == id; });
}

void NoticeModel::dismissBanner(std::string_view code) {
    auto& s = *impl_;
    s.dismissed.emplace(code);
    std::erase_if(s.banners, [&](const Banner& b) { return b.code == code; });
}

}  // namespace ms::presentation
