#include "FacadeImpl.h"

#include "ms/application/AppFacade.h"

#include <deque>

namespace ms::application {

// --- hooks of AppFacade::Impl (FacadeImpl.h) ---

// ponytail: contract stub, R2-05 replaces it
void AppFacade::Impl::onOutbound(const control_engine::OutgoingMidi& /*message*/) {}

// ponytail: contract stub, R2-05 replaces it
void AppFacade::Impl::onInbound(const midi::MidiEvent& /*event*/) {}

// ponytail: contract stub, R2-05 replaces it
void AppFacade::Impl::featuresFrame() {}

// ponytail: contract stub, R2-05 replaces it
void AppFacade::Impl::cancelLearnInternal() {}

// --- learn ---

// ponytail: contract stub, R2-05 replaces it
foundation::Result<void> AppFacade::armLearn(LearnTarget /*target*/) {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "contract stub", "", {}};
}

// ponytail: contract stub, R2-05 replaces it
void AppFacade::cancelLearn() {}

// ponytail: contract stub, R2-05 replaces it
std::optional<LearnTarget> AppFacade::learnTarget() const { return std::nullopt; }

// ponytail: contract stub, R2-05 replaces it
std::string AppFacade::learnMessage() const { return {}; }

// --- monitor ---

// ponytail: contract stub, R2-05 replaces it (the history belongs in FeatureState)
const std::deque<MonitorEntry>& AppFacade::monitor() const {
    static const std::deque<MonitorEntry> empty;
    return empty;
}

// ponytail: contract stub, R2-05 replaces it
std::uint64_t AppFacade::monitorCount() const { return 0; }

// ponytail: contract stub, R2-05 replaces it
void AppFacade::clearMonitor() {}

}  // namespace ms::application
