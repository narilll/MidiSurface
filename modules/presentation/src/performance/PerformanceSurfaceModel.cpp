#include "ms/presentation/performance/PerformanceSurfaceModel.h"

#include "ms/control_engine/InputEvents.h"
#include "ms/layout/Layout.h"
#include "ms/presentation/chrome/Chrome.h"

#include <algorithm>
#include <chrono>
#include <map>
#include <optional>

namespace ms::presentation {

namespace {

using std::chrono::milliseconds;

constexpr milliseconds kExitHold{1000};
constexpr milliseconds kHintDuration{2000};
constexpr float kFallbackFeedbackTickMs = 250.F;

}  // namespace

struct PerformanceSurfaceModel::Impl {
    explicit Impl(ModelDeps d) : deps(d) {}

    struct Bound {
        model::ControlId control;
        foundation::Rect frame;
    };

    ModelDeps deps;
    foundation::Size viewport;
    SurfaceScene scene;
    std::map<control_engine::PointerId, Bound> pointers;
    std::optional<foundation::TimePoint> exitHeldSince;
    bool exitReleasedAfterHold = false;  // released at or after kExitHold, before onFrame saw it
    HoldTarget exitTarget = HoldTarget::edit;  // the control held (or hinted) now
    std::optional<foundation::TimePoint> hintUntil;

    [[nodiscard]] bool inProject() const {
        return deps.facade.mode() != application::Mode::library;
    }

    [[nodiscard]] milliseconds feedbackTick() const {
        const float ms = deps.theme.hasNumber("motion.duration.feedbackTick")
                             ? deps.theme.number("motion.duration.feedbackTick")
                             : kFallbackFeedbackTickMs;
        return milliseconds{static_cast<long long>(ms)};
    }

    [[nodiscard]] LiveInput liveOf(const model::ControlId& id) const {
        const auto live = deps.facade.live(id);
        LiveInput in;
        in.position = {static_cast<float>(live.positions[0]),
                       static_cast<float>(live.positions[1])};
        in.notes = live.notes;
        in.octave = live.octave;
        if (live.touched) {
            in.state = ControlVisualState::touched;
        } else if (live.lastInbound && deps.clock.now() - *live.lastInbound < feedbackTick()) {
            in.state = ControlVisualState::feedback;
        }
        return in;
    }

    [[nodiscard]] SurfaceScene build() const {
        if (!inProject()) {
            return {};
        }
        SceneRequest request;
        request.project = &deps.facade.project();
        request.page = deps.facade.currentPage();
        request.viewport = viewport;
        request.types = &deps.types;
        request.theme = &deps.theme;
        request.painters = &deps.painters;
        request.live = [this](const model::ControlId& id) { return liveOf(id); };
        return buildScene(request);
    }
};

PerformanceSurfaceModel::PerformanceSurfaceModel(ModelDeps deps)
    : impl_(std::make_unique<Impl>(deps)) {}

PerformanceSurfaceModel::~PerformanceSurfaceModel() = default;

void PerformanceSurfaceModel::setViewport(foundation::Size surfaceArea) {
    impl_->viewport = surfaceArea;
}

bool PerformanceSurfaceModel::onFrame() {
    auto& s = *impl_;
    if (s.exitHeldSince &&
        (s.exitReleasedAfterHold || s.deps.clock.now() - *s.exitHeldSince >= kExitHold)) {
        s.exitHeldSince.reset();
        s.exitReleasedAfterHold = false;
        s.pointers.clear();
        if (s.exitTarget == HoldTarget::projects) {
            // A failed save keeps the project open (the facade's notice tells the user).
            if (!s.deps.facade.closeProject().ok()) {
                return false;
            }
        } else {
            s.deps.facade.enterEdit();
        }
        s.scene = {};
        return true;
    }
    s.deps.facade.frame();
    auto next = s.build();
    if (next == s.scene) {
        return false;
    }
    s.scene = std::move(next);
    return true;
}

const SurfaceScene& PerformanceSurfaceModel::scene() const { return impl_->scene; }

void PerformanceSurfaceModel::pointer(const PointerInput& input) {
    auto& s = *impl_;
    using control_engine::PointerPhase;
    auto it = s.pointers.find(input.id);
    if (input.phase == PointerPhase::down) {
        if (it != s.pointers.end()) {
            return;  // a second down of a bound pointer id
        }
        const auto hit = layout::hitTest(s.scene.layout, input.position);
        if (!hit) {
            return;
        }
        const auto frame =
            std::find_if(s.scene.layout.controls.begin(), s.scene.layout.controls.end(),
                         [&](const layout::ResolvedControl& c) { return c.id == *hit; });
        if (frame == s.scene.layout.controls.end()) {
            return;
        }
        it = s.pointers.emplace(input.id, Impl::Bound{*hit, frame->frame}).first;
    } else if (it == s.pointers.end()) {
        return;
    }
    const auto& bound = it->second;
    control_engine::PointerEvent event;
    event.pointerId = input.id;
    event.phase = input.phase;
    event.position = {input.position.x - bound.frame.x, input.position.y - bound.frame.y};
    event.controlSize = {bound.frame.width, bound.frame.height};
    event.timestamp = input.time;
    event.kind = input.kind;
    event.modifiers = input.modifiers;
    s.deps.facade.pointer(bound.control, event);
    if (input.phase == PointerPhase::up || input.phase == PointerPhase::cancel) {
        s.pointers.erase(it);
    }
}

std::vector<PerformanceSurfaceModel::Tab> PerformanceSurfaceModel::tabs() const {
    auto& facade = impl_->deps.facade;
    std::vector<Tab> out;
    if (!impl_->inProject() || facade.project().pages.size() < 2) {
        return out;
    }
    const auto current = facade.currentPage();
    const auto& pages = facade.project().pages;
    for (std::size_t i = 0; i < pages.size(); ++i) {
        out.push_back({pages[i].name, i == current});
    }
    return out;
}

void PerformanceSurfaceModel::selectTab(std::size_t index) {
    auto& s = *impl_;
    if (!s.inProject() || index >= s.deps.facade.project().pages.size() ||
        index == s.deps.facade.currentPage()) {
        return;
    }
    s.pointers.clear();  // the facade cancels the engine's pointers
    s.deps.facade.setCurrentPage(index);
}

void PerformanceSurfaceModel::exitDown(HoldTarget target) {
    auto& s = *impl_;
    if (s.exitHeldSince) {
        return;  // UX-PERF-09: a second touch while holding is ignored
    }
    s.exitHeldSince = s.deps.clock.now();
    s.exitTarget = target;
    s.exitReleasedAfterHold = false;
    s.hintUntil.reset();
}

void PerformanceSurfaceModel::exitUp() {
    auto& s = *impl_;
    if (!s.exitHeldSince) {
        return;
    }
    const auto now = s.deps.clock.now();
    if (now - *s.exitHeldSince >= kExitHold) {
        s.exitReleasedAfterHold = true;  // completed; the next onFrame enters Edit Mode
        return;
    }
    s.exitHeldSince.reset();
    s.hintUntil = now + kHintDuration;
}

float PerformanceSurfaceModel::exitProgress(HoldTarget target) const {
    const auto& s = *impl_;
    if (!s.exitHeldSince || s.exitTarget != target) {
        return 0;
    }
    const auto held =
        std::chrono::duration<float, std::milli>(s.deps.clock.now() - *s.exitHeldSince);
    return std::clamp(held / kExitHold, 0.F, 1.F);
}

bool PerformanceSurfaceModel::showExitHint(HoldTarget target) const {
    const auto& s = *impl_;
    return s.exitTarget == target && s.hintUntil && s.deps.clock.now() < *s.hintUntil;
}

std::string PerformanceSurfaceModel::connectionSummary() const {
    const auto& facade = impl_->deps.facade;
    const auto in = facade.selectedInput();
    const auto out = facade.selectedOutput();
    if (!in && !out) {
        return "No MIDI port";
    }
    return (in ? in->name : "no input") + " \xE2\x86\x92 " + (out ? out->name : "no output");
}

std::string PerformanceSurfaceModel::capsuleText() const {
    const auto& d = impl_->deps;
    if (const auto event = d.facade.lastDeviceEvent()) {
        const auto shown = std::chrono::milliseconds{
            static_cast<long long>(d.theme.number("motion.duration.toastInfo"))};
        if (d.clock.now() - event->time < shown) {
            return event->text;
        }
    }
    return shortPortText(d.facade.selectedInput(), d.facade.selectedOutput());
}

bool PerformanceSurfaceModel::connectionProblem() const {
    const auto& facade = impl_->deps.facade;
    return facade.inputStatus() == routing::PortStatus::missing ||
           facade.outputStatus() == routing::PortStatus::missing;
}

// --- R2-07 ---

void PerformanceSurfaceModel::wheel(foundation::Point viewportPoint,
                                    const control_engine::WheelEvent& event) {
    auto& s = *impl_;
    const auto hit = layout::hitTest(s.scene.layout, viewportPoint);
    if (!hit) {
        return;
    }
    const auto frame = std::find_if(s.scene.layout.controls.begin(), s.scene.layout.controls.end(),
                                    [&](const layout::ResolvedControl& c) { return c.id == *hit; });
    if (frame == s.scene.layout.controls.end()) {
        return;
    }
    auto local = event;
    local.position = {viewportPoint.x - frame->frame.x, viewportPoint.y - frame->frame.y};
    s.deps.facade.wheel(*hit, local);
}

}  // namespace ms::presentation
