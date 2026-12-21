#include "ms/presentation/editor/EditorCanvasModel.h"

#include "ms/editing/Commands.h"
#include "ms/layout/Layout.h"
#include "ms/model/Operations.h"
#include "ms/presentation/editor/EditorRules.h"

#include <cmath>
#include <utility>

namespace ms::presentation {

std::vector<PaletteItem> paletteItems(const registry::ControlTypeRegistry& types) {
    std::vector<PaletteItem> out;
    for (const auto& t : types.all()) {
        if (t.touch || t.id == "label") {
            out.push_back({t.id, t.displayName});
        }
    }
    return out;
}

namespace {

using control_engine::PointerPhase;
using foundation::Point;
using foundation::Rect;

enum class Gesture : std::uint8_t { idle, pressing, moving, resizing };

float themeNumber(const design::ResolvedTheme& theme, std::string_view token, float fallback) {
    return theme.hasNumber(token) ? theme.number(token) : fallback;
}

}  // namespace

struct EditorCanvasModel::Impl {
    explicit Impl(ModelDeps d)
        : deps(d), nextKey(static_cast<editing::CoalesceKey>(d.clock.now().nanoseconds())) {}

    ModelDeps deps;
    foundation::Size viewport;
    SurfaceScene scene;
    EditorOverlay overlay;
    std::optional<model::ControlId> selection;
    std::optional<bool> snapOverride;
    std::size_t page = 0;

    // The gesture in progress (one at a time, UX-GEST-05).
    Gesture gesture = Gesture::idle;
    control_engine::PointerId pointerId = 0;
    control_engine::PointerKind kind = control_engine::PointerKind::mouse;
    Point down;
    model::Placement start;
    editor::Handle handle = editor::Handle::topLeft;
    editing::CoalesceKey nextKey;
    editing::CoalesceKey key = 0;
    bool applied = false;

    [[nodiscard]] bool open() const { return deps.facade.mode() != application::Mode::library; }

    [[nodiscard]] const model::LayoutVariant* variant() const {
        const auto& p = deps.facade.project();
        return p.layoutVariants.empty() ? nullptr : &p.layoutVariants.front();
    }

    [[nodiscard]] model::GridSpec grid() const {
        auto g = variant() != nullptr ? variant()->grid : model::GridSpec{};
        if (snapOverride) {
            g.snap = *snapOverride;
        }
        return g;
    }

    using Signal = foundation::Signal<>;

    void select(std::optional<model::ControlId> id, Signal& changed) {
        if (selection != id) {
            selection = std::move(id);
            changed.emit();
        }
    }

    [[nodiscard]] layout::ResolvedLayout resolve() const {
        const auto* v = variant();
        if (v == nullptr) {
            return {};
        }
        return layout::resolvePage(deps.facade.project(), deps.facade.currentPage(), v->id,
                                   viewport);
    }

    [[nodiscard]] std::optional<Rect> frameOf(const layout::ResolvedLayout& l,
                                              const model::ControlId& id) const {
        for (const auto& c : l.controls) {
            if (c.id == id) {
                return c.frame;
            }
        }
        return std::nullopt;
    }

    [[nodiscard]] Rect outlineOf(Rect frame) const {
        return frame.inset(
            -themeNumber(deps.theme, "component.control.selectionOutlineOffset", 2.F));
    }

    void buildOverlay(const layout::ResolvedLayout& l) {
        EditorOverlay o;
        o.canvasRect = l.canvasRect;
        const auto g = grid();
        o.gridStep = g.size > 0 ? static_cast<float>(g.size) * l.scaleX : 0.F;
        if (selection) {
            if (const auto frame = frameOf(l, *selection)) {
                o.selection = outlineOf(*frame);
                o.handles = editor::handleRects(
                    *o.selection, themeNumber(deps.theme, "component.control.handleSize", 8.F));
                o.handlesVisible = true;
            }
        }
        overlay = o;
    }

    void execute(const editing::EditCommand& command) {
        if (deps.facade.execute(command, key).ok()) {
            applied = true;
        }
    }

    void drag(Point position) {
        const auto& project = deps.facade.project();
        const auto* v = variant();
        if (v == nullptr || !selection) {
            return;
        }
        const auto l = resolve();
        const Point delta{(position.x - down.x) / (l.scaleX > 0 ? l.scaleX : 1.F),
                          (position.y - down.y) / (l.scaleY > 0 ? l.scaleY : 1.F)};
        const auto container = editor::containerSize(project, *v, *selection);
        const auto at = model::findControl(project, *selection);
        if (!at) {
            return;
        }
        const auto current = model::placementOf(project.pages[at->page], v->id, *selection);
        if (!current) {
            return;
        }
        if (gesture == Gesture::moving) {
            const auto target = editor::movedPlacement(start, delta, grid(), container);
            if (target.x != current->x || target.y != current->y) {
                execute(editing::MoveControlsCommand(v->id, {*selection}, target.x - current->x,
                                                     target.y - current->y));
            }
            return;
        }
        const auto* control = model::controlAt(project, *at);
        const auto* type = control != nullptr ? deps.types.find(control->type) : nullptr;
        const auto minimum =
            type != nullptr ? editor::minimumSize(*type, *control) : registry::SizeRule{1, 1};
        const auto target =
            editor::resizedPlacement(start, handle, delta, grid(), container, minimum);
        if (target != *current) {
            execute(editing::ResizeControlCommand(v->id, *selection, target));
        }
    }

    void pointer(const PointerInput& in, Signal& changed) {
        if (!open()) {
            return;
        }
        if (in.phase == PointerPhase::down) {
            if (gesture != Gesture::idle) {
                return;  // one gesture at a time
            }
            const auto l = resolve();
            pointerId = in.id;
            kind = in.kind;
            down = in.position;
            applied = false;
            key = ++nextKey;
            const auto* v = variant();
            const auto& project = deps.facade.project();
            if (selection && v != nullptr) {
                if (const auto frame = frameOf(l, *selection)) {
                    if (const auto h =
                            editor::handleAt(*frame, outlineOf(*frame), in.position, in.kind)) {
                        const auto at = model::findControl(project, *selection);
                        const auto p =
                            at ? model::placementOf(project.pages[at->page], v->id, *selection)
                               : std::nullopt;
                        if (p) {
                            handle = *h;
                            start = *p;
                            gesture = Gesture::resizing;
                            return;
                        }
                    }
                }
            }
            const auto hit = layout::hitTest(l, in.position);
            select(hit, changed);
            if (hit && v != nullptr) {
                const auto at = model::findControl(project, *hit);
                if (const auto p = at ? model::placementOf(project.pages[at->page], v->id, *hit)
                                      : std::nullopt) {
                    start = *p;
                    gesture = Gesture::pressing;
                }
            }
            return;
        }
        if (gesture == Gesture::idle || in.id != pointerId) {
            return;
        }
        switch (in.phase) {
        case PointerPhase::move: {
            if (gesture == Gesture::pressing) {
                const float slop = kind == control_engine::PointerKind::touch
                                       ? editor::kTouchSlop
                                       : editor::kPointerSlop;
                if (std::hypot(in.position.x - down.x, in.position.y - down.y) <= slop) {
                    return;
                }
                gesture = Gesture::moving;
            }
            drag(in.position);
            return;
        }
        case PointerPhase::up:
            if (gesture != Gesture::pressing) {
                drag(in.position);
            }
            gesture = Gesture::idle;
            return;
        case PointerPhase::cancel:
            // UX-GEST-04: restore the state before the gesture, no undo step left.
            if (applied) {
                deps.facade.undo();
            }
            gesture = Gesture::idle;
            return;
        case PointerPhase::down:
            return;
        }
    }
};

EditorCanvasModel::EditorCanvasModel(ModelDeps deps) : impl_(std::make_unique<Impl>(deps)) {}

EditorCanvasModel::~EditorCanvasModel() = default;

void EditorCanvasModel::setViewport(foundation::Size viewport) { impl_->viewport = viewport; }

bool EditorCanvasModel::onFrame() {
    auto& m = *impl_;
    if (!m.open()) {
        return false;
    }
    m.deps.facade.frame();
    if (!m.open()) {
        return false;
    }
    const auto& project = m.deps.facade.project();
    const auto page = m.deps.facade.currentPage();
    // UX-SEL-08: cleared on page switch and when the control no longer exists (delete, undo).
    if (m.selection && (page != m.page || !model::findControl(project, *m.selection))) {
        m.select(std::nullopt, selectionChanged);
    }
    m.page = page;
    SceneRequest request{&project,         page, m.viewport, &m.deps.types, &m.deps.theme,
                         &m.deps.painters, {}};
    auto& facade = m.deps.facade;
    request.live = [&facade](const model::ControlId& id) {
        const auto live = facade.live(id);
        LiveInput in;
        in.position = {static_cast<float>(live.positions[0]),
                       static_cast<float>(live.positions[1])};
        return in;
    };
    auto scene = buildScene(request);
    const auto before = m.overlay;
    m.buildOverlay(m.resolve());  // geometry from layout, independent of the painters
    const bool changed = !(scene == m.scene) || !(before == m.overlay);
    m.scene = std::move(scene);
    return changed;
}

const SurfaceScene& EditorCanvasModel::scene() const { return impl_->scene; }

const EditorOverlay& EditorCanvasModel::overlay() const { return impl_->overlay; }

void EditorCanvasModel::pointer(const PointerInput& input) {
    impl_->pointer(input, selectionChanged);
}

std::optional<model::ControlId> EditorCanvasModel::selection() const { return impl_->selection; }

void EditorCanvasModel::addControl(std::string_view type) {
    auto& m = *impl_;
    const auto* def = m.deps.types.find(type);
    const auto* v = m.open() ? m.variant() : nullptr;
    const auto& project = m.deps.facade.project();
    const auto page = m.deps.facade.currentPage();
    if (def == nullptr || v == nullptr || page >= project.pages.size()) {
        return;
    }
    auto control = editing::newControl(*def, project);
    const auto id = control.id;
    const auto placement = editor::freePlacement(project.pages[page], *v, def->defaultSize);
    if (m.deps.facade
            .execute(editing::AddControlCommand(project.pages[page].id, std::move(control), v->id,
                                                placement))
            .ok()) {
        m.select(id, selectionChanged);
    }
}

void EditorCanvasModel::deleteSelection() {
    auto& m = *impl_;
    if (!m.open() || !m.selection) {
        return;
    }
    if (m.deps.facade.execute(editing::DeleteControlsCommand({*m.selection})).ok()) {
        m.select(std::nullopt, selectionChanged);
    }
}

bool EditorCanvasModel::gridSnap() const {
    const auto& m = *impl_;
    return m.open() ? m.grid().snap : m.snapOverride.value_or(true);
}

// ponytail: session-only toggle; editing has no command that sets grid.snap of the variant
// (UX-EDIT-28 wants one undo step and a saved value). Header change requested in the WP-10 report.
void EditorCanvasModel::setGridSnap(bool on) { impl_->snapOverride = on; }

// --- R2-06 ---

// ponytail: contract stub, R2-06 replaces it
const std::vector<model::ControlId>& EditorCanvasModel::selectedControls() const {
    static const std::vector<model::ControlId> empty;
    return empty;
}

// ponytail: contract stub, R2-06 replaces it
void EditorCanvasModel::selectAll() {}

// ponytail: contract stub, R2-06 replaces it
void EditorCanvasModel::clearSelection() {}

// ponytail: contract stub, R2-06 replaces it
void EditorCanvasModel::setSelectMode(bool /*on*/) {}

// ponytail: contract stub, R2-06 replaces it
bool EditorCanvasModel::selectMode() const { return false; }

// ponytail: contract stub, R2-06 replaces it
void EditorCanvasModel::nudge(std::int32_t /*dx*/, std::int32_t /*dy*/) {}

// ponytail: contract stub, R2-06 replaces it
void EditorCanvasModel::copy() {}

// ponytail: contract stub, R2-06 replaces it
void EditorCanvasModel::cut() {}

// ponytail: contract stub, R2-06 replaces it
void EditorCanvasModel::paste() {}

// ponytail: contract stub, R2-06 replaces it
void EditorCanvasModel::duplicate() {}

// ponytail: contract stub, R2-06 replaces it
bool EditorCanvasModel::canPaste() const { return false; }

// ponytail: contract stub, R2-06 replaces it
void EditorCanvasModel::addControlAt(std::string_view /*type*/,
                                     foundation::Point /*viewportPoint*/) {}

// ponytail: contract stub, R2-06 replaces it
std::vector<PageTab> EditorCanvasModel::pages() const { return {}; }

// ponytail: contract stub, R2-06 replaces it
void EditorCanvasModel::selectPage(std::size_t /*index*/) {}

// ponytail: contract stub, R2-06 replaces it
foundation::Result<void> EditorCanvasModel::addPage() {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "contract stub", "", {}};
}

// ponytail: contract stub, R2-06 replaces it
foundation::Result<void> EditorCanvasModel::renamePage(std::size_t /*index*/,
                                                       std::string_view /*name*/) {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "contract stub", "", {}};
}

// ponytail: contract stub, R2-06 replaces it
foundation::Result<void> EditorCanvasModel::movePage(std::size_t /*from*/, std::size_t /*to*/) {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "contract stub", "", {}};
}

// ponytail: contract stub, R2-06 replaces it
foundation::Result<void> EditorCanvasModel::deletePage(std::size_t /*index*/) {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "contract stub", "", {}};
}

}  // namespace ms::presentation
