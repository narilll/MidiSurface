#pragma once

#include "ms/application/AppFacade.h"
#include "ms/foundation/Clock.h"
#include "ms/foundation/TimePoint.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ms::presentation {

// MIDI monitor rows of MIDI_SPEC §14.3 (R2-07): direction filter, pause (rows frozen, recording
// continues), clear. Every operation: Thread: main.
class MonitorModel {
public:
    // Everything referenced outlives the model.
    MonitorModel(application::AppFacade& facade, const foundation::Clock& clock);
    ~MonitorModel();
    MonitorModel(const MonitorModel&) = delete;
    MonitorModel& operator=(const MonitorModel&) = delete;
    MonitorModel(MonitorModel&&) = delete;
    MonitorModel& operator=(MonitorModel&&) = delete;

    struct Row {
        std::string time;  // seconds since the model was created, 3 decimals
        std::string direction;
        std::string endpoint;
        std::string control;
        std::string channel;
        std::string type;
        std::string data;
        std::string hex;
        friend bool operator==(const Row&, const Row&) = default;
    };
    enum class Filter : std::uint8_t { both, in, out };

    void setFilter(Filter filter);
    void setPaused(bool on);
    [[nodiscard]] bool paused() const;
    void clear();                  // facade.clearMonitor() and no rows
    [[nodiscard]] bool onFrame();  // appends what is new; true when rows changed
    [[nodiscard]] const std::vector<Row>& rows() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// One row from one entry; `origin` is time 0.
[[nodiscard]] MonitorModel::Row formatMonitorEntry(const application::MonitorEntry& entry,
                                                   foundation::TimePoint origin);

}  // namespace ms::presentation
