#include "ms/presentation/monitor/MonitorModel.h"

namespace ms::presentation {

// ponytail: contract stub, R2-07 replaces it
struct MonitorModel::Impl {
    std::vector<Row> rows;
    bool paused = false;
};

// ponytail: contract stub, R2-07 replaces it
MonitorModel::MonitorModel(application::AppFacade& /*facade*/, const foundation::Clock& /*clock*/)
    : impl_(std::make_unique<Impl>()) {}

MonitorModel::~MonitorModel() = default;

// ponytail: contract stub, R2-07 replaces it
void MonitorModel::setFilter(Filter /*filter*/) {}

void MonitorModel::setPaused(bool on) { impl_->paused = on; }

bool MonitorModel::paused() const { return impl_->paused; }

// ponytail: contract stub, R2-07 replaces it
void MonitorModel::clear() { impl_->rows.clear(); }

// ponytail: contract stub, R2-07 replaces it
bool MonitorModel::onFrame() { return false; }

const std::vector<MonitorModel::Row>& MonitorModel::rows() const { return impl_->rows; }

// ponytail: contract stub, R2-07 replaces it
MonitorModel::Row formatMonitorEntry(const application::MonitorEntry& /*entry*/,
                                     foundation::TimePoint /*origin*/) {
    return {};
}

}  // namespace ms::presentation
