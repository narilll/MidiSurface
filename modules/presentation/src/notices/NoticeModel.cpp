#include "ms/presentation/notices/NoticeModel.h"

namespace ms::presentation {

// ponytail: contract stub, R2-07 replaces it
struct NoticeModel::Impl {
    std::vector<Toast> toasts;
    std::vector<Banner> banners;
};

// ponytail: contract stub, R2-07 replaces it
NoticeModel::NoticeModel(application::AppFacade& /*facade*/, const design::ResolvedTheme& /*theme*/,
                         const foundation::Clock& /*clock*/)
    : impl_(std::make_unique<Impl>()) {}

NoticeModel::~NoticeModel() = default;

// ponytail: contract stub, R2-07 replaces it
bool NoticeModel::onFrame() { return false; }

const std::vector<NoticeModel::Toast>& NoticeModel::toasts() const { return impl_->toasts; }

const std::vector<NoticeModel::Banner>& NoticeModel::banners() const { return impl_->banners; }

// ponytail: contract stub, R2-07 replaces it
void NoticeModel::dismissToast(std::uint64_t /*id*/) {}

// ponytail: contract stub, R2-07 replaces it
void NoticeModel::dismissBanner(std::string_view /*code*/) {}

}  // namespace ms::presentation
