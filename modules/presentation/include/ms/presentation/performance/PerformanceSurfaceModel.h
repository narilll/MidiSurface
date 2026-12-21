#pragma once

#include "ms/control_engine/InputEvents.h"
#include "ms/foundation/Geometry.h"
#include "ms/presentation/ModelDeps.h"
#include "ms/presentation/paint/Scene.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace ms::presentation {

// Performance Mode surface, page tabs, hold-to-exit and connection summary (WP-09). Every
// operation: Thread: main.
class PerformanceSurfaceModel {
public:
    explicit PerformanceSurfaceModel(ModelDeps deps);
    ~PerformanceSurfaceModel();
    PerformanceSurfaceModel(const PerformanceSurfaceModel&) = delete;
    PerformanceSurfaceModel& operator=(const PerformanceSurfaceModel&) = delete;
    PerformanceSurfaceModel(PerformanceSurfaceModel&&) = delete;
    PerformanceSurfaceModel& operator=(PerformanceSurfaceModel&&) = delete;

    void setViewport(foundation::Size surfaceArea);  // the area above the strip
    // Calls facade.frame(), rebuilds the scene; true when it changed (repaint).
    [[nodiscard]] bool onFrame();
    [[nodiscard]] const SurfaceScene& scene() const;
    // `down` binds the pointer to the control under it until up/cancel; outside every control:
    // ignored.
    void pointer(const PointerInput& input);
    // Wheel over the surface (R2-07): hit test, control-local position, facade.wheel.
    void wheel(foundation::Point viewportPoint, const control_engine::WheelEvent& event);

    struct Tab {
        std::string name;
        bool active = false;
        friend bool operator==(const Tab&, const Tab&) = default;
    };
    [[nodiscard]] std::vector<Tab> tabs() const;  // empty when the project has one page
    void selectTab(std::size_t index);

    // Lock control: held 1000 ms → Edit Mode on the next onFrame; released early → hint for 2 s.
    void exitDown();
    void exitUp();
    [[nodiscard]] float exitProgress() const;  // 0-1 while held
    [[nodiscard]] bool showExitHint() const;   // "Hold to edit" in the warning colour

    [[nodiscard]] std::string connectionSummary() const;
    // The capsule's status text: the last device event for motion.duration.toastInfo after it
    // happened (UX-NOTE-03), otherwise shortPortText of the selection.
    [[nodiscard]] std::string capsuleText() const;
    [[nodiscard]] bool connectionProblem() const;  // a selected endpoint is missing

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ms::presentation
