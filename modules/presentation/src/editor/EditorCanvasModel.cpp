#include "ms/presentation/editor/EditorCanvasModel.h"

#include "ms/editing/Clipboard.h"
#include "ms/editing/Commands.h"
#include "ms/layout/Layout.h"
#include "ms/model/Operations.h"
#include "ms/presentation/editor/EditorRules.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <set>
#include <utility>

namespace ms::presentation {

std::vector<PaletteItem> paletteItems(const registry::ControlTypeRegistry& types) {
    using model::PropertyBag;
    const auto horizontal = PropertyBag{}.with("orientation", std::string{"horizontal"});
    const auto bipolar = [](PropertyBag b) {
        return b.with("defaultValue", 64.0 / 127.0)
            .with("displayMin", -64.0)
            .with("displayMax", 63.0);
    };
    model::Style centre;
    centre.fillOrigin = "center";
    // UX-PAL-01 order and sections.
    const char* cont = "CONTINUOUS";
    const char* trig = "TRIGGERS";
    const char* lay = "LAYOUT";
    const std::vector<PaletteItem> all{
        {"knob", "Knob", "ctl.knob", {}, {}, cont},
        {"knob", "Knob ±", "ctl.knobBipolar", bipolar({}), centre, cont},
        {"fader", "Fader", "ctl.fader", {}, {}, cont},
        {"fader", "Fader ±", "ctl.faderBipolar", bipolar({}).with("doubleTapReset", true), centre,
         cont},
        {"fader", "Fader H", "ctl.faderH", horizontal, {}, cont},
        {"fader", "Fader ± H", "ctl.faderBipolarH",
         bipolar(horizontal).with("doubleTapReset", true), centre, cont},
        {"xyPad", "XY pad", "ctl.xyPad", {}, {}, cont},
        {"button", "Button", "ctl.button", {}, {}, trig},
        {"drumPad", "Drum pad", "ctl.drumPad", {}, {}, trig},
        {"padGrid", "Drum grid 4×4", "ctl.padGrid", {}, {}, trig},
        {"keyboard", "Keyboard", "ctl.keyboard", {}, {}, "NOTES"},
        {"sceneMorph", "Scene morph", "ctl.sceneMorph", {}, {}, cont},
        {"label", "Label", "ctl.label", {}, {}, lay},
        {"group", "Group", "ctl.group", {}, {}, lay},
    };
    std::vector<PaletteItem> out;
    for (const auto& item : all) {
        if (types.find(item.type) != nullptr) {
            out.push_back(item);
        }
    }
    return out;
}

namespace {

using control_engine::PointerKind;
using control_engine::PointerPhase;
using foundation::Point;
using foundation::Rect;

// pressing: down on a control (`pressed`) or on empty canvas, not yet beyond the slop.
enum class Gesture : std::uint8_t { idle, pressing, moving, resizing, marquee };

float themeNumber(const design::ResolvedTheme& theme, std::string_view token, float fallback) {
    return theme.hasNumber(token) ? theme.number(token) : fallback;
}

bool contains(const std::vector<model::ControlId>& ids, const model::ControlId& id) {
    return std::find(ids.begin(), ids.end(), id) != ids.end();
}

// Bounding box of placements.
model::Placement boundsOf(const std::vector<model::Placement>& list) {
    auto x0 = list.front().x;
    auto y0 = list.front().y;
    auto x1 = x0 + list.front().width;
    auto y1 = y0 + list.front().height;
    for (const auto& p : list) {
        x0 = std::min(x0, p.x);
        y0 = std::min(y0, p.y);
        x1 = std::max(x1, p.x + p.width);
        y1 = std::max(y1, p.y + p.height);
    }
    return {x0, y0, x1 - x0, y1 - y0};
}

std::vector<model::ControlId> topLevelIds(const model::Page& page) {
    std::vector<model::ControlId> out;
    out.reserve(page.controls.size());
    for (const auto& c : page.controls) {
        out.push_back(c.id);
    }
    return out;
}

}  // namespace

struct EditorCanvasModel::Impl {
    Impl(ModelDeps d, foundation::Signal<>& selectionChanged)
        : deps(d), changed(selectionChanged), page(open() ? deps.facade.currentPage() : 0),
          nextKey(static_cast<editing::CoalesceKey>(d.clock.now().nanoseconds())) {

        // ponytail: pruned lazily, not inside the signal: AppFacade::closeProject can emit
        // `changed` (router rematch) after the history is gone but before Mode::library, when
        // project() is invalid. Prune in the slot once the facade emits only consistent states.
        facadeChanged = deps.facade.changed.connect([this] { stale = true; });
    }

    ModelDeps deps;
    foundation::Signal<>& changed;
    foundation::Size viewport;
    SurfaceScene scene;
    EditorOverlay overlay;
    std::vector<model::ControlId> selected;  // top-level controls of the page, page order
    bool selectMode = false;
    std::size_t page = 0;
    bool stale = false;  // the facade changed since the last prune

    // The gesture in progress (one at a time, UX-GEST-05).
    Gesture gesture = Gesture::idle;
    control_engine::PointerId pointerId = 0;
    PointerKind kind = PointerKind::mouse;
    Point down;
    std::optional<model::ControlId> pressed;
    std::vector<std::pair<model::ControlId, model::Placement>> starts;  // moving: the selection
    model::Placement start;                                             // resizing
    editor::Handle handle = editor::Handle::topLeft;
    std::vector<model::ControlId> marqueeBase;
    std::optional<Rect> marquee;
    editing::CoalesceKey nextKey;
    editing::CoalesceKey key = 0;
    bool applied = false;

    editing::CoalesceKey nudgeKey = 0;
    std::optional<foundation::TimePoint> lastNudge;

    // Paste count n per clipboard content and page (UX-EDIT-12).
    using PageKey = std::pair<model::ProjectId, model::PageId>;
    std::optional<editing::Clipboard> counted;  // the content the counts belong to
    std::optional<PageKey> source;              // where it was copied (n starts at 1 there)
    std::vector<std::pair<PageKey, int>> pastes;

    foundation::Connection facadeChanged;

    [[nodiscard]] bool open() const { return deps.facade.mode() != application::Mode::library; }

    [[nodiscard]] const model::LayoutVariant* variant() const {
        const auto& p = deps.facade.project();
        return p.layoutVariants.empty() ? nullptr : &p.layoutVariants.front();
    }

    [[nodiscard]] model::GridSpec grid() const {
        return variant() != nullptr ? variant()->grid : model::GridSpec{};
    }

    [[nodiscard]] const model::Page* currentPage() const {
        const auto& p = deps.facade.project();
        const auto i = deps.facade.currentPage();
        return i < p.pages.size() ? &p.pages[i] : nullptr;
    }

    [[nodiscard]] PageKey pageKey() const { return {deps.facade.project().id, currentPage()->id}; }

    // Replaces the selection; keeps page order, drops ids not on the current page.
    void select(const std::vector<model::ControlId>& ids) {
        std::vector<model::ControlId> next;
        if (open()) {
            if (const auto* p = currentPage()) {
                for (const auto& c : p->controls) {
                    if (contains(ids, c.id)) {
                        next.push_back(c.id);
                    }
                }
            }
        }
        if (next != selected) {
            selected = std::move(next);
            changed.emit();
        }
    }

    void refresh() {
        while (stale) {
            stale = false;
            prune();
        }
    }

    // UX-SEL-08 after every facade change: cleared on page switch and outside Edit Mode; ids
    // that no longer exist (delete, undo, redo) leave.
    void prune() {
        auto& f = deps.facade;
        if (f.mode() != application::Mode::edit) {
            select({});
            return;
        }
        const auto& p = f.project();
        if (!p.pages.empty() && f.currentPage() >= p.pages.size()) {
            f.setCurrentPage(p.pages.size() - 1);  // a page went away (undo of add)
            return;                                // marks stale: refresh prunes again
        }
        if (f.currentPage() != page) {
            page = f.currentPage();
            select({});
            return;
        }
        select(selected);
    }

    // The top-level control of the current page that holds `id` (page scope, UX-SEL-02).
    [[nodiscard]] std::optional<model::ControlId>
    topLevel(const std::optional<model::ControlId>& id) const {
        if (!id) {
            return std::nullopt;
        }
        const auto& project = deps.facade.project();
        const auto path = model::findControl(project, *id);
        if (!path || path->page != deps.facade.currentPage() || path->indices.empty()) {
            return std::nullopt;
        }
        return project.pages[path->page].controls[path->indices.front()].id;
    }

    [[nodiscard]] std::optional<model::Placement> placement(const model::ControlId& id) const {
        const auto* v = variant();
        const auto* p = currentPage();
        return v != nullptr && p != nullptr ? model::placementOf(*p, v->id, id) : std::nullopt;
    }

    [[nodiscard]] registry::SizeRule canvas() const {
        const auto* v = variant();
        return v != nullptr ? registry::SizeRule{v->canvasWidth, v->canvasHeight}
                            : registry::SizeRule{};
    }

    [[nodiscard]] layout::ResolvedLayout resolve() const {
        const auto* v = variant();
        if (v == nullptr) {
            return {};
        }
        return layout::resolvePage(deps.facade.project(), deps.facade.currentPage(), v->id,
                                   viewport);
    }

    [[nodiscard]] static std::optional<Rect> frameOf(const layout::ResolvedLayout& l,
                                                     const model::ControlId& id) {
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
        for (const auto& id : selected) {
            if (const auto frame = frameOf(l, id)) {
                const auto outline = outlineOf(*frame);
                o.selected.push_back(outline);
                o.selection = o.selection ? o.selection->united(outline) : outline;
            }
        }
        if (selected.size() == 1 && o.selection) {
            o.handles = editor::handleRects(
                *o.selection, themeNumber(deps.theme, "component.control.handleSize", 8.F));
            o.handlesVisible = true;
        }
        o.marquee = marquee;
        if (const auto target = deps.facade.learnTarget()) {
            if (const auto frame = frameOf(l, target->control)) {
                o.learnArmed = outlineOf(*frame);
            }
        }
        overlay = o;
    }

    void execute(const editing::EditCommand& command) {
        if (deps.facade.execute(command, key).ok()) {
            applied = true;
        }
    }

    [[nodiscard]] Point canvasDelta(const layout::ResolvedLayout& l, Point position) const {
        return {(position.x - down.x) / (l.scaleX > 0 ? l.scaleX : 1.F),
                (position.y - down.y) / (l.scaleY > 0 ? l.scaleY : 1.F)};
    }

    // The whole selection follows; its bounding box snaps and stays inside the canvas.
    void dragMove(Point position) {
        const auto* v = variant();
        if (v == nullptr || starts.empty()) {
            return;
        }
        const auto current = placement(starts.front().first);
        if (!current) {
            return;
        }
        std::vector<model::Placement> list;
        std::vector<model::ControlId> ids;
        for (const auto& [id, p] : starts) {
            list.push_back(p);
            ids.push_back(id);
        }
        const auto box = boundsOf(list);
        const auto target =
            editor::movedPlacement(box, canvasDelta(resolve(), position), grid(), canvas());
        const auto dx = (target.x - box.x) - (current->x - starts.front().second.x);
        const auto dy = (target.y - box.y) - (current->y - starts.front().second.y);
        if (dx != 0 || dy != 0) {
            execute(editing::MoveControlsCommand(v->id, std::move(ids), dx, dy));
        }
    }

    void dragResize(Point position) {
        const auto& project = deps.facade.project();
        const auto* v = variant();
        if (v == nullptr || selected.size() != 1) {
            return;
        }
        const auto& id = selected.front();
        const auto current = placement(id);
        const auto at = model::findControl(project, id);
        if (!current || !at) {
            return;
        }
        const auto* control = model::controlAt(project, *at);
        const auto* type = control != nullptr ? deps.types.find(control->type) : nullptr;
        const auto minimum =
            type != nullptr ? editor::minimumSize(*type, *control) : registry::SizeRule{1, 1};
        const auto target =
            editor::resizedPlacement(start, handle, canvasDelta(resolve(), position), grid(),
                                     editor::containerSize(project, *v, id), minimum);
        if (target != *current) {
            execute(editing::ResizeControlCommand(v->id, id, target));
        }
    }

    // UX-SEL-06: every top-level control whose frame intersects the rect, live.
    void dragMarquee(Point position) {
        const Rect r{std::min(down.x, position.x), std::min(down.y, position.y),
                     std::abs(position.x - down.x), std::abs(position.y - down.y)};
        marquee = r;
        auto ids = marqueeBase;
        for (const auto& c : resolve().controls) {
            if (c.depth == 0 && c.frame.intersects(r)) {
                ids.push_back(c.id);
            }
        }
        select(ids);
    }

    void pressDown(const PointerInput& in) {
        const auto* v = variant();
        if (v == nullptr) {
            return;
        }
        const auto l = resolve();
        pointerId = in.id;
        kind = in.kind;
        down = in.position;
        applied = false;
        key = ++nextKey;
        pressed.reset();
        // UX-HIT-01 (1): handles of a single selection.
        if (selected.size() == 1) {
            if (const auto frame = frameOf(l, selected.front())) {
                if (const auto h =
                        editor::handleAt(*frame, outlineOf(*frame), in.position, in.kind)) {
                    if (const auto p = placement(selected.front())) {
                        handle = *h;
                        start = *p;
                        gesture = Gesture::resizing;
                        return;
                    }
                }
            }
        }
        const bool pointerDevice = in.kind != PointerKind::touch;
        const auto hit = topLevel(layout::hitTest(l, in.position));
        if (hit) {
            // UX-SEL-04 (Shift/⌘-click), UX-SEL-05 (tap in selection mode): toggle.
            if (selectMode || (pointerDevice && (in.modifiers.shift || in.modifiers.command))) {
                auto ids = selected;
                if (contains(ids, *hit)) {
                    std::erase(ids, *hit);
                } else {
                    ids.push_back(*hit);
                }
                select(ids);
                return;
            }
            if (!contains(selected, *hit)) {
                select({*hit});  // UX-SEL-03
            }
            pressed = hit;
            starts.clear();
            for (const auto& id : selected) {
                if (const auto p = placement(id)) {
                    starts.emplace_back(id, *p);
                }
            }
            gesture = Gesture::pressing;
            return;
        }
        // Empty canvas: clears (UX-SEL-03) unless the marquee adds (UX-SEL-06).
        const bool adds = selectMode || (pointerDevice && in.modifiers.shift);
        if (!adds) {
            select({});
        }
        // ponytail: touch marquee only in selection mode; the long-press marquee is not built.
        if (pointerDevice || selectMode) {
            marqueeBase = selected;
            gesture = Gesture::pressing;
        }
    }

    void pointer(const PointerInput& in) {
        if (deps.facade.mode() != application::Mode::edit) {
            return;
        }
        if (in.phase == PointerPhase::down) {
            if (gesture == Gesture::idle) {
                pressDown(in);
            }
            return;  // one gesture at a time
        }
        if (gesture == Gesture::idle || in.id != pointerId) {
            return;
        }
        switch (in.phase) {
        case PointerPhase::move:
            if (gesture == Gesture::pressing) {
                const float slop =
                    kind == PointerKind::touch ? editor::kTouchSlop : editor::kPointerSlop;
                if (std::hypot(in.position.x - down.x, in.position.y - down.y) <= slop) {
                    return;
                }
                gesture = pressed ? Gesture::moving : Gesture::marquee;
            }
            drag(in.position);
            return;
        case PointerPhase::up:
            if (gesture == Gesture::pressing && pressed && selected.size() > 1) {
                select({*pressed});  // a tap on a member of a multi-selection (UX-SEL-03)
            } else if (gesture != Gesture::pressing) {
                drag(in.position);
            }
            marquee.reset();
            gesture = Gesture::idle;
            return;
        case PointerPhase::cancel:
            // UX-GEST-04: restore the state before the gesture, no undo step left.
            if (applied) {
                deps.facade.undo();
            }
            if (gesture == Gesture::marquee) {
                select(marqueeBase);
            }
            marquee.reset();
            gesture = Gesture::idle;
            return;
        case PointerPhase::down:
            return;
        }
    }

    void drag(Point position) {
        switch (gesture) {
        case Gesture::moving:
            dragMove(position);
            return;
        case Gesture::resizing:
            dragResize(position);
            return;
        case Gesture::marquee:
            dragMarquee(position);
            return;
        case Gesture::idle:
        case Gesture::pressing:
            return;
        }
    }

    // Adds a control of the palette item at `place` (canvas pt) and selects it. An empty title
    // keeps the name newControl gives; otherwise "<title> n", the smallest free n (UX-PAL-03).
    template <class PlaceFn>
    void add(const PaletteItem& item, PlaceFn place) {
        if (!open()) {
            return;  // review 9: project() only with a project open
        }
        const auto* def = deps.types.find(item.type);
        const auto* v = variant();
        const auto* p = currentPage();
        if (def == nullptr || v == nullptr || p == nullptr) {
            return;
        }
        auto size = def->defaultSize;
        const auto* o = item.props.find("orientation");
        if (o != nullptr && std::get_if<std::string>(o) != nullptr &&
            std::get<std::string>(*o) == "horizontal") {
            std::swap(size.width, size.height);
        }
        const auto placementOrNone = place(*p, *v, size);
        if (!placementOrNone) {
            return;
        }
        auto control = editing::newControl(*def, deps.facade.project());
        for (const auto& [propKey, propValue] : item.props.entries) {
            control.props = control.props.with(propKey, propValue);
        }
        control.style = item.style;
        if (!item.title.empty()) {
            control.name = freeName(item.title);
            if (registry::descriptor(*def, "label") != nullptr) {
                control.props = control.props.with("label", control.name);
            }
        }
        const auto id = control.id;
        if (deps.facade
                .execute(
                    editing::AddControlCommand(p->id, std::move(control), v->id, *placementOrNone))
                .ok()) {
            select({id});
        }
    }

    [[nodiscard]] std::string freeName(const std::string& title) const {
        std::set<std::string> used;
        for (const auto& pg : deps.facade.project().pages) {
            for (const auto* c : model::controlsInDrawOrder(pg)) {
                used.insert(c->name);
            }
        }
        int n = 1;
        while (used.contains(title + " " + std::to_string(n))) {
            ++n;
        }
        return title + " " + std::to_string(n);
    }

    // Pastes `clip` at `offset`; the controls new after it become the selection.
    bool pasteAt(const editing::Clipboard& clip, std::int32_t offset) {
        const auto* v = variant();
        const auto* p = currentPage();
        if (v == nullptr || p == nullptr) {
            return false;
        }
        const auto before = topLevelIds(*p);
        if (!deps.facade.execute(editing::PasteControlsCommand(clip, p->id, v->id, offset)).ok()) {
            return false;
        }
        std::vector<model::ControlId> added;
        for (const auto& id : topLevelIds(*currentPage())) {
            if (!contains(before, id)) {
                added.push_back(id);
            }
        }
        select(added);
        return true;
    }

    [[nodiscard]] std::optional<editing::Clipboard> copySelection() const {
        const auto* v = variant();
        const auto* p = currentPage();
        if (!open() || v == nullptr || p == nullptr || selected.empty()) {
            return std::nullopt;
        }
        auto clip = editing::copyControls(deps.facade.project(), p->id, v->id, selected);
        if (clip.controls.empty()) {
            return std::nullopt;
        }
        return clip;
    }

    // Switches to the page with `id`, else to `fallback` (clamped).
    void goToPage(const model::PageId& id, std::size_t fallback) {
        const auto& pages = deps.facade.project().pages;
        for (std::size_t i = 0; i < pages.size(); ++i) {
            if (pages[i].id == id) {
                deps.facade.setCurrentPage(i);
                return;
            }
        }
        if (!pages.empty()) {
            deps.facade.setCurrentPage(std::min(fallback, pages.size() - 1));
        }
    }
};

EditorCanvasModel::EditorCanvasModel(ModelDeps deps)
    : impl_(std::make_unique<Impl>(deps, selectionChanged)) {}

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
    m.stale = true;
    m.refresh();
    const auto& project = m.deps.facade.project();
    SurfaceScene scene;
    if (m.currentPage() != nullptr) {
        SceneRequest request{&project,
                             m.deps.facade.currentPage(),
                             m.viewport,
                             &m.deps.types,
                             &m.deps.theme,
                             &m.deps.painters,
                             {}};
        request.scaleDrawing = true;
        auto& facade = m.deps.facade;
        request.live = [&facade](const model::ControlId& id) {
            const auto live = facade.live(id);
            LiveInput in;
            in.position = {static_cast<float>(live.positions[0]),
                           static_cast<float>(live.positions[1])};
            return in;
        };
        scene = buildScene(request);
    }
    const auto before = m.overlay;
    m.buildOverlay(m.resolve());  // geometry from layout, independent of the painters
    const bool changed = !(scene == m.scene) || !(before == m.overlay);
    m.scene = std::move(scene);
    return changed;
}

const SurfaceScene& EditorCanvasModel::scene() const { return impl_->scene; }

const EditorOverlay& EditorCanvasModel::overlay() const { return impl_->overlay; }

void EditorCanvasModel::pointer(const PointerInput& input) {
    impl_->refresh();
    impl_->pointer(input);
}

std::optional<model::ControlId> EditorCanvasModel::selection() const {
    impl_->refresh();
    const auto& s = impl_->selected;
    return s.size() == 1 ? std::optional{s.front()} : std::nullopt;
}

const std::vector<model::ControlId>& EditorCanvasModel::selectedControls() const {
    impl_->refresh();
    return impl_->selected;
}

void EditorCanvasModel::selectAll() {
    impl_->refresh();
    auto& m = *impl_;
    if (m.open() && m.currentPage() != nullptr) {
        m.select(topLevelIds(*m.currentPage()));  // UX-SEL-07
    }
}

void EditorCanvasModel::clearSelection() {
    impl_->refresh();
    impl_->select({});
}

void EditorCanvasModel::setSelectMode(bool on) { impl_->selectMode = on; }

bool EditorCanvasModel::selectMode() const { return impl_->selectMode; }

void EditorCanvasModel::nudge(std::int32_t dx, std::int32_t dy) {
    impl_->refresh();
    auto& m = *impl_;
    const auto* v = m.open() ? m.variant() : nullptr;
    if (v == nullptr || m.selected.empty()) {
        return;
    }
    std::vector<model::Placement> list;
    for (const auto& id : m.selected) {
        if (const auto p = m.placement(id)) {
            list.push_back(*p);
        }
    }
    if (list.empty()) {
        return;
    }
    // UX-EDIT-07: clamped into the canvas, never snapped.
    const auto box = boundsOf(list);
    const auto c = m.canvas();
    dx = std::clamp(box.x + dx, 0, std::max(0, c.width - box.width)) - box.x;
    dy = std::clamp(box.y + dy, 0, std::max(0, c.height - box.height)) - box.y;
    if (dx == 0 && dy == 0) {
        return;
    }
    const auto now = m.deps.clock.now();
    if (!m.lastNudge || now - *m.lastNudge > editor::kNudgeCoalesce) {
        m.nudgeKey = ++m.nextKey;
    }
    m.lastNudge = now;
    static_cast<void>(
        m.deps.facade.execute(editing::MoveControlsCommand(v->id, m.selected, dx, dy), m.nudgeKey));
}

void EditorCanvasModel::copy() {
    impl_->refresh();
    auto& m = *impl_;
    auto clip = m.copySelection();
    if (!clip) {
        return;
    }
    m.counted = *clip;
    m.source = m.pageKey();
    m.pastes.clear();
    m.deps.facade.setClipboard(std::move(*clip));
}

void EditorCanvasModel::cut() {
    impl_->refresh();
    if (impl_->copySelection()) {
        copy();
        deleteSelection();
    }
}

void EditorCanvasModel::paste() {
    impl_->refresh();
    auto& m = *impl_;
    if (!canPaste() || m.currentPage() == nullptr) {
        return;
    }
    const auto& clip = *m.deps.facade.clipboard();
    if (!m.counted || !(*m.counted == clip)) {
        m.counted = clip;  // copied elsewhere: no source page known here
        m.source.reset();
        m.pastes.clear();
    }
    const auto key = m.pageKey();
    auto it = std::find_if(m.pastes.begin(), m.pastes.end(),
                           [&](const auto& e) { return e.first == key; });
    if (it == m.pastes.end()) {
        m.pastes.emplace_back(key, 0);
        it = std::prev(m.pastes.end());
    }
    const int n = (m.source == key ? 1 : 0) + it->second;
    const auto copyOfClip = clip;  // execute may not keep the facade's buffer stable
    if (m.pasteAt(copyOfClip, n * editor::kPasteOffset)) {
        ++it->second;
    }
}

void EditorCanvasModel::duplicate() {
    impl_->refresh();
    auto& m = *impl_;
    if (const auto clip = m.copySelection()) {
        static_cast<void>(m.pasteAt(*clip, editor::kPasteOffset));  // UX-EDIT-14: n = 1
    }
}

bool EditorCanvasModel::canPaste() const {
    impl_->refresh();
    const auto& m = *impl_;
    const auto* clip = m.deps.facade.clipboard();
    if (!m.open() || clip == nullptr || clip->controls.empty() || m.variant() == nullptr) {
        return false;
    }
    // UX-EDIT-13: every top-level control must fit inside the canvas.
    const auto c = m.canvas();
    return std::all_of(clip->controls.begin(), clip->controls.end(), [&](const auto& control) {
        return std::all_of(clip->placements.begin(), clip->placements.end(), [&](const auto& e) {
            return e.first != control.id ||
                   (e.second.width <= c.width && e.second.height <= c.height);
        });
    });
}

void EditorCanvasModel::addControlAt(std::string_view type, foundation::Point viewportPoint) {
    addControlAt(PaletteItem{std::string{type}, {}, {}, {}, {}, {}}, viewportPoint);
}

void EditorCanvasModel::addControlAt(const PaletteItem& item, foundation::Point viewportPoint) {
    impl_->refresh();
    auto& m = *impl_;
    m.add(item,
          [&](const model::Page& /*page*/, const model::LayoutVariant& /*v*/,
              registry::SizeRule size) -> std::optional<model::Placement> {
              const auto l = m.resolve();
              if (!l.canvasRect.contains(viewportPoint)) {
                  return std::nullopt;  // UX-EDIT-03: released outside the canvas
              }
              const auto at = layout::toCanvas(l, viewportPoint);
              const model::Placement centred{
                  static_cast<std::int32_t>(std::lround(at.x)) - (size.width / 2),
                  static_cast<std::int32_t>(std::lround(at.y)) - (size.height / 2), size.width,
                  size.height};
              return editor::movedPlacement(centred, {}, m.grid(), m.canvas());
          });
}

std::vector<PageTab> EditorCanvasModel::pages() const {
    impl_->refresh();
    const auto& m = *impl_;
    std::vector<PageTab> out;
    if (!m.open()) {
        return out;
    }
    const auto& pages = m.deps.facade.project().pages;
    for (std::size_t i = 0; i < pages.size(); ++i) {
        out.push_back({pages[i].name, i == m.deps.facade.currentPage()});
    }
    return out;
}

void EditorCanvasModel::selectPage(std::size_t index) {
    impl_->refresh();
    if (impl_->open()) {
        impl_->deps.facade.setCurrentPage(index);  // cancels learn; prune clears the selection
    }
}

namespace {

foundation::Error noPage() {
    return foundation::Error{
        foundation::ErrorCategory::validation, "E_RANGE", "no such page", "pages", {}};
}

}  // namespace

foundation::Result<void> EditorCanvasModel::addPage() {
    impl_->refresh();
    auto& m = *impl_;
    if (!m.open()) {
        return noPage();
    }
    const auto& project = m.deps.facade.project();
    if (project.pages.size() >= editor::kMaxPages) {
        return foundation::Error{
            foundation::ErrorCategory::validation, "E_RANGE", "at most 100 pages", "pages", {}};
    }
    const model::PageId id{model::newId("page", [&](std::string_view candidate) {
        return std::any_of(project.pages.begin(), project.pages.end(),
                           [&](const model::Page& p) { return p.id.value() == candidate; });
    })};
    auto result = m.deps.facade.execute(editing::AddPageCommand(id, editor::newPageName(project)));
    if (result.ok()) {
        m.goToPage(id, m.deps.facade.project().pages.size() - 1);
    }
    return result;
}

foundation::Result<void> EditorCanvasModel::renamePage(std::size_t index, std::string_view name) {
    impl_->refresh();
    auto& m = *impl_;
    if (!m.open() || index >= m.deps.facade.project().pages.size()) {
        return noPage();
    }
    const auto first = name.find_first_not_of(" \t");
    const auto last = name.find_last_not_of(" \t");
    const std::string trimmed = first == std::string_view::npos
                                    ? std::string{}
                                    : std::string{name.substr(first, last - first + 1)};
    return m.deps.facade.execute(
        editing::RenamePageCommand(m.deps.facade.project().pages[index].id, trimmed));
}

foundation::Result<void> EditorCanvasModel::movePage(std::size_t from, std::size_t to) {
    impl_->refresh();
    auto& m = *impl_;
    if (!m.open()) {
        return noPage();
    }
    const auto& pages = m.deps.facade.project().pages;
    if (from >= pages.size() || to >= pages.size()) {
        return noPage();
    }
    const auto current = pages[m.deps.facade.currentPage()].id;
    auto result = m.deps.facade.execute(editing::MovePageCommand(pages[from].id, to));
    if (result.ok()) {
        m.goToPage(current, 0);  // the edited page stays the edited page
    }
    return result;
}

foundation::Result<void> EditorCanvasModel::deletePage(std::size_t index) {
    impl_->refresh();
    auto& m = *impl_;
    if (!m.open()) {
        return noPage();
    }
    const auto& pages = m.deps.facade.project().pages;
    if (index >= pages.size()) {
        return noPage();
    }
    const auto current = pages[m.deps.facade.currentPage()].id;
    auto result = m.deps.facade.execute(editing::DeletePageCommand(pages[index].id));
    if (result.ok()) {
        m.goToPage(current, index);  // the deleted page was edited: its successor, else the last
    }
    return result;
}

void EditorCanvasModel::addControl(std::string_view type) {
    addControl(PaletteItem{std::string{type}, {}, {}, {}, {}, {}});
}

void EditorCanvasModel::addControl(const PaletteItem& item) {
    impl_->refresh();
    impl_->add(item,
               [](const model::Page& page, const model::LayoutVariant& v,
                  registry::SizeRule size) -> std::optional<model::Placement> {
                   return editor::freePlacement(page, v, size);
               });
}

void EditorCanvasModel::deleteSelection() {
    impl_->refresh();
    auto& m = *impl_;
    if (!m.open() || m.selected.empty()) {
        return;
    }
    if (m.deps.facade.execute(editing::DeleteControlsCommand(m.selected)).ok()) {
        m.select({});
    }
}

bool EditorCanvasModel::gridSnap() const {
    const auto& m = *impl_;
    return m.open() ? m.grid().snap : true;
}

void EditorCanvasModel::setGridSnap(bool on) {
    auto& m = *impl_;
    const auto* v = m.open() ? m.variant() : nullptr;
    if (v == nullptr || v->grid.snap == on) {
        return;
    }
    auto grid = v->grid;
    grid.snap = on;
    static_cast<void>(m.deps.facade.execute(editing::SetGridCommand(v->id, grid)));  // UX-EDIT-28
}

}  // namespace ms::presentation
