#pragma once

#include "ms/control_engine/InputEvents.h"
#include "ms/foundation/Geometry.h"
#include "ms/presentation/ModelDeps.h"
#include "ms/presentation/paint/Scene.h"

#include <cstddef>
#include <memory>
#include <optional>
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
    // A touch on a keyboard's ⋯ cell asks for its arpeggiator panel (UI_UX_SPEC.md §7.8); the
    // view takes the request once. `cell` is the ⋯ cell in viewport pt.
    struct ArpPanelRequest {
        model::ControlId control;
        foundation::Rect cell;
    };
    [[nodiscard]] std::optional<ArpPanelRequest> takeArpPanelRequest();
    // The keyboard whose panel the view shows (its ⋯ cell is drawn lit), or none.
    void setArpPanelOpen(std::optional<model::ControlId> keyboard);
    // A pointer that starts in a sceneMorph slot row or on an end picker never reaches the
    // engine: a tap on a slot taps it (AppFacade::sceneTap), a hold of motion.duration.longPress
    // on a stored slot asks once, from onFrame, for the Clear menu; a tap on an end picker asks
    // for the list of scenes. `cell` is the slot or picker in viewport pt.
    struct SceneMenuRequest {
        model::ControlId control;
        int slot = 0;  // 1-based
        foundation::Rect cell;
    };
    struct SceneEndRequest {
        model::ControlId control;
        bool right = false;   // false: the scene at the left end (sceneA)
        int slots = 0;        // slots of the control
        std::string current;  // preset id at this end now
        foundation::Rect cell;
    };
    [[nodiscard]] std::optional<SceneMenuRequest> takeSceneMenuRequest();
    [[nodiscard]] std::optional<SceneEndRequest> takeSceneEndRequest();
    // Wheel over the surface (R2-07): hit test, control-local position, facade.wheel.
    void wheel(foundation::Point viewportPoint, const control_engine::WheelEvent& event);

    struct Tab {
        std::string name;
        bool active = false;
        std::size_t number = 0;  // 1-based, printed before the name ("1 PERFORM", UX-PERF-02)
        friend bool operator==(const Tab&, const Tab&) = default;
    };
    [[nodiscard]] std::vector<Tab> tabs() const;  // empty when the project has one page
    void selectTab(std::size_t index);

    // The two hold controls: held 1000 ms → Edit Mode (edit) or the Library (projects, saved
    // first as the editor's "‹ Projects") on the next onFrame; released early → hint for 2 s.
    enum class HoldTarget { edit, projects };
    void exitDown(HoldTarget target = HoldTarget::edit);
    void exitUp();
    [[nodiscard]] float exitProgress(HoldTarget target = HoldTarget::edit) const;  // 0-1 while held
    // The target's label in the warning colour.
    [[nodiscard]] bool showExitHint(HoldTarget target = HoldTarget::edit) const;

    // The scribble strip (UX-PERF-18): the control last touched or wheeled on this page, shown
    // while touched and for motion.duration.scribbleHold after release; nullopt otherwise.
    struct Scribble {
        std::string legend;   // the control's name
        std::string binding;  // first binding, "CH2 CC25" / "CH1 N36" / "CH1 PB"; "" without one
        std::string value;    // the control's value text; button "ON"/"OFF"; "" for none
        bool touched = false;
        friend bool operator==(const Scribble&, const Scribble&) = default;
    };
    [[nodiscard]] std::optional<Scribble> scribble() const;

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
