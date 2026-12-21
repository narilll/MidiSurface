#include "ms/presentation/performance/PerformanceSurfaceModel.h"

// ponytail: contract stub, WP-09 replaces it

namespace ms::presentation {

struct PerformanceSurfaceModel::Impl {
    SurfaceScene scene;
};

PerformanceSurfaceModel::PerformanceSurfaceModel(ModelDeps /*deps*/)
    : impl_(std::make_unique<Impl>()) {}

PerformanceSurfaceModel::~PerformanceSurfaceModel() = default;

void PerformanceSurfaceModel::setViewport(foundation::Size /*surfaceArea*/) {}

bool PerformanceSurfaceModel::onFrame() { return false; }

const SurfaceScene& PerformanceSurfaceModel::scene() const { return impl_->scene; }

void PerformanceSurfaceModel::pointer(const PointerInput& /*input*/) {}

std::vector<PerformanceSurfaceModel::Tab> PerformanceSurfaceModel::tabs() const { return {}; }

void PerformanceSurfaceModel::selectTab(std::size_t /*index*/) {}

void PerformanceSurfaceModel::exitDown() {}

void PerformanceSurfaceModel::exitUp() {}

float PerformanceSurfaceModel::exitProgress() const { return 0; }

bool PerformanceSurfaceModel::showExitHint() const { return false; }

std::string PerformanceSurfaceModel::connectionSummary() const { return {}; }

bool PerformanceSurfaceModel::connectionProblem() const { return false; }

}  // namespace ms::presentation
