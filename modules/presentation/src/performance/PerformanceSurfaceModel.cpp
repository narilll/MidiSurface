#include "ms/presentation/performance/PerformanceSurfaceModel.h"

#include "ms/application/Scenes.h"
#include "ms/control_engine/InputEvents.h"
#include "ms/controls/NoteGeometry.h"
#include "ms/controls/SceneGeometry.h"
#include "ms/layout/Layout.h"
#include "ms/model/Operations.h"
#include "ms/presentation/chrome/Chrome.h"

#include <algorithm>
#include <chrono>
#include <map>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

namespace ms::presentation {

namespace {

using std::chrono::milliseconds;

constexpr milliseconds kExitHold{1000};
constexpr milliseconds kHintDuration{2000};
constexpr float kFallbackFeedbackTickMs = 250.F;

const model::Control* findControl(const std::vector<model::Control>& controls,
                                  const model::ControlId& id) {
    for (const auto& c : controls) {
        if (c.id == id) {
            return &c;
        }
        if (const auto* child = findControl(c.children, id)) {
            return child;
        }
    }
    return nullptr;
}

// "CH2 CC25", "CH1 N36", "CH1 NOTES", "CH1 PC", "CH1 PB", "CH1 AT".
std::string bindingText(const model::Binding& b, int defaultChannel) {
    return std::visit(
        [defaultChannel](const auto& spec) {
            using T = std::decay_t<decltype(spec)>;
            std::string out = "CH" + std::to_string(spec.channel.value_or(defaultChannel)) + " ";
            if constexpr (std::is_same_v<T, model::CcSpec>) {
                return out + "CC" + std::to_string(spec.controller);
            } else if constexpr (std::is_same_v<T, model::NoteSpec>) {
                return out + (spec.note ? "N" + std::to_string(*spec.note) : "NOTES");
            } else if constexpr (std::is_same_v<T, model::ProgramChangeSpec>) {
                return out + "PC" + (spec.program ? std::to_string(*spec.program) : "");
            } else if constexpr (std::is_same_v<T, model::PitchBendSpec>) {
                return out + "PB";
            } else {
                return out + "AT";
            }
        },
        b.message);
}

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
    std::optional<ArpPanelRequest> arpRequest;
    struct SlotPress {  // a pointer down in a sceneMorph slot row or on an end picker
        model::ControlId control;
        int slot = 0;             // 1-based; 0 on an end picker
        std::optional<bool> end;  // the picker: false = left, true = right
        foundation::Rect cell;
        foundation::TimePoint since;
    };
    std::map<control_engine::PointerId, SlotPress> slotPresses;
    std::optional<SceneMenuRequest> sceneMenu;
    std::optional<SceneEndRequest> endMenu;
    std::optional<model::ControlId> arpOpen;
    std::optional<foundation::TimePoint> exitHeldSince;
    bool exitReleasedAfterHold = false;  // released at or after kExitHold, before onFrame saw it
    HoldTarget exitTarget = HoldTarget::edit;  // the control held (or hinted) now
    std::optional<foundation::TimePoint> hintUntil;
    std::optional<model::ControlId> lastTouched;    // the scribble strip's control
    std::optional<foundation::TimePoint> released;  // when lastTouched was let go

    void touch(const model::ControlId& id, bool hold) {
        lastTouched = id;
        released.reset();
        if (!hold) {
            released = deps.clock.now();
        }
    }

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
        in.hold = live.hold;
        in.arp = live.arp;
        in.more = arpOpen && *arpOpen == id;
        in.repeat = live.repeat;
        in.repeating = live.repeating;
        in.rate = live.rate;
        in.synced = live.synced;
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
        s.slotPresses.clear();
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
    const auto longPress =
        milliseconds{static_cast<long long>(s.deps.theme.number("motion.duration.longPress"))};
    for (auto it = s.slotPresses.begin(); it != s.slotPresses.end();) {
        if (s.deps.clock.now() - it->second.since < longPress) {
            ++it;
            continue;
        }
        if (it->second.end) {  // a picker waits for its tap
            ++it;
            continue;
        }
        // The hold is over: no tap follows. An empty slot does nothing on a hold.
        if (application::findScene(s.deps.facade.project(), it->second.slot) != nullptr) {
            s.sceneMenu = SceneMenuRequest{it->second.control, it->second.slot, it->second.cell};
        }
        it = s.slotPresses.erase(it);
    }
    s.deps.facade.frame();
    auto next = s.build();
    if (next == s.scene) {
        return false;
    }
    s.scene = std::move(next);
    return true;
}

std::optional<PerformanceSurfaceModel::ArpPanelRequest>
PerformanceSurfaceModel::takeArpPanelRequest() {
    return std::exchange(impl_->arpRequest, std::nullopt);
}

std::optional<PerformanceSurfaceModel::SceneMenuRequest>
PerformanceSurfaceModel::takeSceneMenuRequest() {
    return std::exchange(impl_->sceneMenu, std::nullopt);
}

std::optional<PerformanceSurfaceModel::SceneEndRequest>
PerformanceSurfaceModel::takeSceneEndRequest() {
    return std::exchange(impl_->endMenu, std::nullopt);
}

void PerformanceSurfaceModel::setArpPanelOpen(std::optional<model::ControlId> keyboard) {
    impl_->arpOpen = std::move(keyboard);
}

const SurfaceScene& PerformanceSurfaceModel::scene() const { return impl_->scene; }

void PerformanceSurfaceModel::pointer(const PointerInput& input) {
    auto& s = *impl_;
    using control_engine::PointerPhase;
    if (const auto press = s.slotPresses.find(input.id); press != s.slotPresses.end()) {
        if (input.phase == PointerPhase::up || input.phase == PointerPhase::cancel) {
            const auto p = press->second;
            s.slotPresses.erase(press);
            if (input.phase == PointerPhase::up && p.cell.contains(input.position)) {
                if (p.end) {
                    const auto path = model::findControl(s.deps.facade.project(), p.control);
                    const auto* c =
                        path ? model::controlAt(s.deps.facade.project(), *path) : nullptr;
                    const auto* type = c != nullptr ? s.deps.types.find(c->type) : nullptr;
                    if (type != nullptr) {
                        s.endMenu = SceneEndRequest{
                            p.control, *p.end,
                            static_cast<int>(registry::effectiveNumber(*type, c->props, "slots")),
                            registry::effectiveString(*type, c->props,
                                                      *p.end ? "sceneB" : "sceneA"),
                            p.cell};
                    }
                } else {
                    s.deps.facade.sceneTap(p.control, p.slot);
                }
            }
        }
        return;
    }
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
        const auto path = model::findControl(s.deps.facade.project(), *hit);
        const auto* control = path ? model::controlAt(s.deps.facade.project(), *path) : nullptr;
        if (control != nullptr && control->type == "sceneMorph") {
            const auto* type = s.deps.types.find(control->type);
            const foundation::Size size{frame->frame.width, frame->frame.height};
            const foundation::Point local{input.position.x - frame->frame.x,
                                          input.position.y - frame->frame.y};
            const auto count =
                static_cast<int>(registry::effectiveNumber(*type, control->props, "slots"));
            if (const auto index = controls::sceneSlotAt(size, count, local)) {
                auto cell = controls::sceneSlotRect(size, count, *index);
                cell.x += frame->frame.x;
                cell.y += frame->frame.y;
                s.slotPresses.emplace(
                    input.id, Impl::SlotPress{*hit, *index + 1, std::nullopt, cell, input.time});
                return;
            }
            if (const auto end = controls::sceneEndAt(size, local)) {
                const auto layout = controls::sceneMorphLayout(size);
                auto cell = *end ? layout.endRight : layout.endLeft;
                cell.x += frame->frame.x;
                cell.y += frame->frame.y;
                s.slotPresses.emplace(input.id, Impl::SlotPress{*hit, 0, end, cell, input.time});
                return;
            }
        }
        it = s.pointers.emplace(input.id, Impl::Bound{*hit, frame->frame}).first;
        s.touch(*hit, true);
        if (control != nullptr && control->type == "keyboard") {
            const auto more =
                controls::keyboardLayout({frame->frame.width, frame->frame.height}).more;
            if (more.contains(
                    {input.position.x - frame->frame.x, input.position.y - frame->frame.y})) {
                s.arpRequest = ArpPanelRequest{
                    *hit,
                    {frame->frame.x + more.x, frame->frame.y + more.y, more.width, more.height}};
            }
        }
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
        const auto control = bound.control;
        s.pointers.erase(it);
        const bool held = std::any_of(s.pointers.begin(), s.pointers.end(),
                                      [&](const auto& p) { return p.second.control == control; });
        if (control == s.lastTouched && !held) {
            s.released = s.deps.clock.now();
        }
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
        out.push_back({pages[i].name, i == current, i + 1});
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
    s.lastTouched.reset();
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
    s.touch(*hit, false);
}

std::optional<PerformanceSurfaceModel::Scribble> PerformanceSurfaceModel::scribble() const {
    const auto& s = *impl_;
    if (!s.lastTouched || !s.inProject()) {
        return std::nullopt;
    }
    const auto hold = std::chrono::milliseconds{
        static_cast<long long>(s.deps.theme.number("motion.duration.scribbleHold"))};
    if (s.released && s.deps.clock.now() - *s.released >= hold) {
        return std::nullopt;
    }
    const auto& project = s.deps.facade.project();
    const auto page = s.deps.facade.currentPage();
    const auto* c = page < project.pages.size()
                        ? findControl(project.pages[page].controls, *s.lastTouched)
                        : nullptr;
    const auto* def = c != nullptr ? s.deps.types.find(c->type) : nullptr;
    if (def == nullptr) {
        return std::nullopt;
    }
    const auto live = s.deps.facade.live(c->id);
    const std::array<float, 2> position{static_cast<float>(live.positions[0]),
                                        static_cast<float>(live.positions[1])};
    Scribble out;
    out.legend = c->name;
    if (!c->bindings.empty()) {
        out.binding = bindingText(c->bindings.front(), project.defaults.channel);
    }
    out.value =
        c->type == "button" ? (position[0] >= 0.5F ? "ON" : "OFF") : valueText(*def, *c, position);
    out.touched = !s.released;
    return out;
}

}  // namespace ms::presentation
