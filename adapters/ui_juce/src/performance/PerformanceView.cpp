#include "ms/ui_juce/performance/PerformanceView.h"

#include "ArpPanel.h"

#include "ms/application/Scenes.h"
#include "ms/presentation/chrome/Chrome.h"
#include "ms/presentation/performance/PerformanceSurfaceModel.h"
#include "ms/ui_juce/chrome/Chrome.h"
#include "ms/ui_juce/render/Render.h"
#include "ms/ui_juce/settings/Settings.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace ms::ui_juce {

namespace {

// Logical points per JUCE wheel unit (one notch is about 0.1 units).
constexpr float kWheelScale = 100.F;

}  // namespace

// The surface fills the safe area below the fixed top strip (UX-PERF-01, -02): numbered page tabs
// at the left, the scribble strip (UX-PERF-18), the connection status, the Settings tap
// control, and the "Hold to edit" and "Hold for projects" controls at the right. Touches on the
// strip never reach the surface and the reverse (UX-PERF-04).
struct PerformanceView::Impl {
    Impl(PerformanceView& o, UiDeps d)
        : owner(o), deps(d),
          model(presentation::ModelDeps{d.facade, d.types, d.theme, d.painters, d.clock}),
          vblank(&o, [this] { onVBlank(); }) {}

    using Hold = presentation::PerformanceSurfaceModel::HoldTarget;
    PerformanceView& owner;
    UiDeps deps;
    presentation::PerformanceSurfaceModel model;
    juce::VBlankAttachment vblank;
    std::set<int> surfacePointers;
    int lockPointer = -1;
    int settingsPointer = -1;  // the pointer pressing the Settings control, -1 when none
    bool wasHeld = false;
    std::unique_ptr<ArpPanel> arpPanel;  // the keyboard's arpeggiator panel while open

    void closeArpPanel() {
        if (arpPanel) {
            owner.removeChildComponent(arpPanel.get());
            arpPanel.reset();
            model.setArpPanelOpen(std::nullopt);
        }
    }

    // Anchored to the ⋯ cell without covering it (presentation::placeArpPanel).
    void openArpPanel(const presentation::PerformanceSurfaceModel::ArpPanelRequest& request) {
        closeArpPanel();
        arpPanel = std::make_unique<ArpPanel>(
            deps,
            presentation::ArpPanelModel{presentation::ModelDeps{deps.facade, deps.types, deps.theme,
                                                                deps.painters, deps.clock},
                                        request.control});
        const auto cell = toJuce(request.cell).translated(surface.getX(), surface.getY());
        const auto placed = presentation::placeArpPanel(
            {static_cast<float>(cell.getX()), static_cast<float>(cell.getY()),
             static_cast<float>(cell.getWidth()), static_cast<float>(cell.getHeight())},
            arpPanel->width(), arpPanel->height(false), arpPanel->height(true),
            {0, 0, static_cast<float>(owner.getWidth()), static_cast<float>(owner.getHeight())},
            static_cast<float>(stripBottom));
        arpPanel->setCompact(placed.compact);
        arpPanel->setBounds(toJuce(placed.bounds));
        owner.addAndMakeVisible(*arpPanel);
        model.setArpPanelOpen(request.control);
    }

    // Strip layout, rebuilt when the window, the tabs or the status text change.
    juce::Rectangle<int> surface, strip, status, scribbleRect, settingsRect, editRect, projectsRect;
    int stripBottom = 0;
    bool compact = false;    // both hold controls show their icon only (narrow window)
    bool statusText = true;  // the port text fits next to the status dot
    std::vector<juce::Rectangle<int>> tabRects;
    std::vector<presentation::PerformanceSurfaceModel::Tab> tabs;
    std::string shownStatus;
    std::optional<presentation::PerformanceSurfaceModel::Scribble> shownScribble;
    ActivityLamps lamps;
    BackdropCache backdrop;

    int px(const char* token) const { return juce::roundToInt(deps.theme.number(token)); }
    juce::Colour col(const char* token) const { return toColour(deps.theme.colour(token)); }
    static juce::String text(const std::string& s) { return juce::String::fromUTF8(s.c_str()); }

    [[nodiscard]] int holdWidth(const char* label) const {
        return px("space.3") + px("component.chrome.holdIcon") +
               (compact
                    ? 0
                    : px("space.2") + textWidth(legendFont(deps.theme, "type.size.sm"), label)) +
               px("space.3");
    }

    // Settings: icon-only, the hit area is at least 44 pt wide (and the strip's full height).
    [[nodiscard]] int settingsWidth() const {
        return std::max(px("component.chrome.stripControlHeight"), 44);
    }

    // The connection capsule; none in a host (the host does the routing).
    [[nodiscard]] int statusWidth() const {
        return deps.hosted
                   ? 0
                   : linkStatusWidth(deps.theme, statusText ? text(shownStatus) : juce::String{});
    }

    void layout() {
        const auto frame = screenFrameOf(owner, deps.theme, deps.hosted);
        surface = toJuce(frame.surface);
        strip = toJuce(frame.strip);
        stripBottom = strip.getBottom();
        tabs = model.tabs();
        shownStatus = model.capsuleText();
        const int gap = px("space.3");
        int tabsW = 0;
        std::vector<int> widths;
        for (const auto& t : tabs) {
            widths.push_back(stripTabWidth(deps.theme, t.number, text(t.name)));
            tabsW += widths.back();
        }
        const int scribbleW = px("component.chrome.scribbleWidth");
        // Narrow windows (UX-PERF-02): the hold labels go first, then the port text, then the
        // scribble strip shrinks.
        int rightW = 0;
        for (int step = 0; step < 3; ++step) {
            compact = step >= 1;
            statusText = step < 2;
            rightW = statusWidth() + (deps.hosted ? 0 : gap) + settingsWidth() + gap +
                     holdWidth("HOLD TO EDIT") + gap + holdWidth("HOLD FOR PROJECTS");
            if (tabsW + (tabs.empty() ? 0 : gap) + scribbleW + gap + rightW <= strip.getWidth()) {
                break;
            }
        }
        auto row = strip;
        tabRects.clear();
        for (const int w : widths) {
            tabRects.push_back(row.removeFromLeft(w));
        }
        if (!tabs.empty()) {
            row.removeFromLeft(gap);
        }
        const int h = px("component.chrome.stripControlHeight");
        projectsRect = row.removeFromRight(holdWidth("HOLD FOR PROJECTS"));
        row.removeFromRight(gap);
        editRect = row.removeFromRight(holdWidth("HOLD TO EDIT"));
        row.removeFromRight(gap);
        settingsRect = row.removeFromRight(settingsWidth());
        row.removeFromRight(gap);
        status = row.removeFromRight(statusWidth());
        if (!deps.hosted) {
            row.removeFromRight(gap);
        }
        const int sw = std::min(scribbleW, row.getWidth());
        scribbleRect = sw >= px("component.chrome.tabMinWidth")
                           ? row.removeFromLeft(sw).withSizeKeepingCentre(sw, h)
                           : juce::Rectangle<int>{};
    }

    // Long-press on a stored scene slot (UI_UX_SPEC §7.8b): Clear.
    void showSceneMenu(const presentation::PerformanceSurfaceModel::SceneMenuRequest& request) {
        juce::PopupMenu m;
        m.addItem("Clear",
                  [this, request] { deps.facade.sceneDelete(request.control, request.slot); });
        showScenePopup(m, request.cell);
    }

    // Tap on an end of the crossfader: the stored scenes by letter.
    void showSceneEndMenu(const presentation::PerformanceSurfaceModel::SceneEndRequest& request) {
        juce::PopupMenu m;
        bool any = false;
        for (int slot = 1; slot <= request.slots; ++slot) {
            if (application::findScene(deps.facade.project(), slot) == nullptr) {
                continue;
            }
            any = true;
            m.addItem(juce::String::charToString(
                          static_cast<juce::juce_wchar>(application::sceneLetter(slot))),
                      true, request.current == application::sceneId(slot), [this, request, slot] {
                          deps.facade.sceneAssign(request.control, request.right, slot);
                      });
        }
        if (!any) {
            m.addItem("No scenes", false, false, nullptr);
        }
        showScenePopup(m, request.cell);
    }

    void showScenePopup(juce::PopupMenu& m, const foundation::Rect& rect) {
        m.setLookAndFeel(&owner.getLookAndFeel());
        const auto cell = toJuce(rect).translated(surface.getX(), surface.getY());
        m.showMenuAsync(
            juce::PopupMenu::Options{}.withTargetScreenArea(owner.localAreaToGlobal(cell)));
    }

    void onVBlank() {
        const bool changed = model.onFrame();
        if (const auto request = model.takeSceneMenuRequest()) {
            showSceneMenu(*request);
        }
        if (const auto request = model.takeSceneEndRequest()) {
            showSceneEndMenu(*request);
        }
        if (arpPanel && arpPanel->stale()) {
            closeArpPanel();  // the keyboard or the project is gone
        }
        const bool held =
            model.exitProgress(Hold::edit) > 0.F || model.exitProgress(Hold::projects) > 0.F;
        const auto scribble = model.scribble();
        const bool lit =
            lamps.update(deps.facade.outputActivity(), deps.facade.inputActivity(),
                         juce::Time::getMillisecondCounterHiRes(),
                         static_cast<double>(deps.theme.number("motion.duration.activity")));
        if (model.tabs() != tabs || model.capsuleText() != shownStatus) {
            layout();
            owner.repaint();
        } else if (changed) {
            owner.repaint();
        } else if (held || wasHeld || lit || scribble != shownScribble ||
                   model.showExitHint(Hold::edit) || model.showExitHint(Hold::projects)) {
            owner.repaint(0, 0, owner.getWidth(), stripBottom);
        }
        shownScribble = scribble;
        wasHeld = held;
    }

    presentation::PointerInput input(const juce::MouseEvent& e,
                                     control_engine::PointerPhase phase) const {
        const auto pos = e.getEventRelativeTo(&owner).position - surface.getPosition().toFloat();
        presentation::PointerInput in;
        in.id = static_cast<control_engine::PointerId>(e.source.getIndex());
        in.phase = phase;
        in.position = {pos.x, pos.y};
        in.time = deps.clock.now();
        in.kind = e.source.isTouch() ? control_engine::PointerKind::touch
                  : e.source.isPen() ? control_engine::PointerKind::pen
                                     : control_engine::PointerKind::mouse;
        in.modifiers = {e.mods.isShiftDown(), e.mods.isAltDown(), e.mods.isCommandDown(),
                        e.mods.isCtrlDown()};
        return in;
    }

    // The `lock` glyph: shackle arc over a body.
    void lockGlyph(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c) const {
        const float stroke = deps.theme.number("stroke.regular");
        const auto body = r.withTrimmedTop(r.getHeight() * 0.42F);
        juce::Path shackle;
        const float w = r.getWidth() * 0.5F;
        shackle.addCentredArc(r.getCentreX(), body.getY(), w / 2, r.getHeight() * 0.3F, 0.F,
                              -juce::MathConstants<float>::halfPi,
                              juce::MathConstants<float>::halfPi, true);
        g.setColour(c);
        g.strokePath(shackle, juce::PathStrokeType(stroke));
        g.drawRoundedRectangle(body.reduced(stroke / 2), deps.theme.number("radius.sm") / 2,
                               stroke);
    }

    // The `library` glyph: a 2x2 grid of squares.
    void libraryGlyph(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c) const {
        const float gap = deps.theme.number("space.1");
        const float cell = (r.getWidth() - gap) / 2;
        const float stroke = deps.theme.number("stroke.regular");
        g.setColour(c);
        for (int i = 0; i < 4; ++i) {
            const juce::Rectangle<float> sq{r.getX() + (static_cast<float>(i % 2) * (cell + gap)),
                                            r.getY() + (static_cast<float>(i / 2) * (cell + gap)),
                                            cell, cell};
            g.drawRect(sq.reduced(stroke / 2), stroke);
        }
    }

    // The `settings` glyph: a ring with eight teeth.
    void gearGlyph(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c) const {
        const float stroke = deps.theme.number("stroke.regular");
        const auto centre = r.getCentre();
        const float outer = r.getWidth() / 2;
        const float tooth = outer * 0.3F;
        g.setColour(c);
        g.drawEllipse(r.withSizeKeepingCentre(outer * 1.3F, outer * 1.3F), stroke);
        g.drawEllipse(r.withSizeKeepingCentre(outer * 0.6F, outer * 0.6F), stroke);
        for (int i = 0; i < 8; ++i) {
            const float a = juce::MathConstants<float>::twoPi * static_cast<float>(i) / 8.F;
            const auto dir = juce::Point<float>{std::cos(a), std::sin(a)};
            g.drawLine({centre + dir * (outer - tooth), centre + dir * outer}, stroke);
        }
    }

    // The Settings control: outlined square body and a gear; a plain tap, so no ring or label.
    void paintSettings(juce::Graphics& g) const {
        const int h = px("component.chrome.stripControlHeight");
        const auto body = settingsRect.withSizeKeepingCentre(h, h).toFloat().reduced(0.5F);
        if (settingsPointer >= 0) {
            g.setColour(col("color.surface.pressed"));
            g.fillRoundedRectangle(body, deps.theme.number("radius.sm"));
        }
        g.setColour(col("color.border.control"));
        g.drawRoundedRectangle(body, deps.theme.number("radius.sm"),
                               deps.theme.number("stroke.hairline"));
        const float iconSize = deps.theme.number("component.chrome.holdIcon");
        gearGlyph(g,
                  settingsRect.toFloat()
                      .withSizeKeepingCentre(iconSize, iconSize)
                      .reduced(deps.theme.number("space.half")),
                  col("color.text.primary"));
    }

    // A hold control: outlined body, glyph, progress ring while held, caps label (warning after
    // an early release, UX-PERF-09).
    void paintHold(juce::Graphics& g, juce::Rectangle<int> rect, Hold target,
                   const char* label) const {
        const auto progress = model.exitProgress(target);
        const auto body =
            rect.withSizeKeepingCentre(rect.getWidth(), px("component.chrome.stripControlHeight"))
                .toFloat()
                .reduced(0.5F);
        if (progress > 0.F) {
            g.setColour(col("color.surface.pressed"));
            g.fillRoundedRectangle(body, deps.theme.number("radius.sm"));
        }
        g.setColour(col("color.border.control"));
        g.drawRoundedRectangle(body, deps.theme.number("radius.sm"),
                               deps.theme.number("stroke.hairline"));
        auto e = rect.reduced(px("space.3"), 0);
        const float iconSize = deps.theme.number("component.chrome.holdIcon");
        const auto icon = e.removeFromLeft(px("component.chrome.holdIcon"))
                              .toFloat()
                              .withSizeKeepingCentre(iconSize, iconSize);
        const auto glyph = icon.reduced(deps.theme.number("space.half"));
        if (target == Hold::edit) {
            lockGlyph(g, glyph, col("color.text.primary"));
        } else {
            libraryGlyph(g, glyph, col("color.text.primary"));
        }
        if (progress > 0.F) {
            const auto ring = icon.expanded(deps.theme.number("space.half"));
            juce::Path arc;
            arc.addCentredArc(ring.getCentreX(), ring.getCentreY(), ring.getWidth() / 2,
                              ring.getHeight() / 2, 0.F, 0.F,
                              juce::MathConstants<float>::twoPi * progress, true);
            g.setColour(col("color.accent.default"));
            g.strokePath(arc, juce::PathStrokeType(deps.theme.number("stroke.emphasis")));
        }
        if (compact) {
            return;
        }
        e.removeFromLeft(px("space.2"));
        g.setFont(legendFont(deps.theme, "type.size.sm"));
        g.setColour(col(model.showExitHint(target) ? "color.state.warning" : "color.text.primary"));
        g.drawText(label, e, juce::Justification::centredLeft, true);
    }

    // UX-PERF-18: a sunken well with the last touched control's legend, binding and value.
    void paintScribble(juce::Graphics& g) const {
        if (scribbleRect.isEmpty()) {
            return;
        }
        const auto well = scribbleRect.toFloat().reduced(0.5F);
        g.setColour(col("color.surface.sunken"));
        g.fillRoundedRectangle(well, deps.theme.number("radius.sm"));
        g.setColour(col("color.border.default"));
        g.drawRoundedRectangle(well, deps.theme.number("radius.sm"),
                               deps.theme.number("stroke.hairline"));
        if (!shownScribble) {
            return;
        }
        const auto& s = *shownScribble;
        auto r = scribbleRect.reduced(px("space.3"), 0);
        const auto ink = col(s.touched ? "color.text.primary" : "color.text.secondary");
        const auto valueF = valueFont(deps.theme, "type.size.xl", true);
        const auto value = text(s.value);
        g.setColour(ink);
        g.setFont(valueF);
        g.drawText(value, r.removeFromRight(textWidth(valueF, value)),
                   juce::Justification::centredRight, false);
        r.removeFromRight(px("space.2"));
        const auto legendF = legendFont(deps.theme, "type.size.sm");
        const auto legend = text(s.legend).toUpperCase();
        const int lw = std::min(r.getWidth(), textWidth(legendF, legend));
        g.setFont(legendF);
        g.drawText(legend, r.removeFromLeft(lw), juce::Justification::centredLeft, true);
        r.removeFromLeft(px("space.2"));
        const auto bindingF = valueFont(deps.theme, "type.size.2xs");
        if (textWidth(bindingF, text(s.binding)) <= r.getWidth()) {
            g.setFont(bindingF);
            g.setColour(col("color.text.tertiary"));
            g.drawText(text(s.binding), r, juce::Justification::centredLeft, false);
        }
    }

    void paintStripChrome(juce::Graphics& g) const {
        paintStrip(g, deps.theme, owner.getWidth(), stripBottom);
        for (std::size_t i = 0; i < tabRects.size() && i < tabs.size(); ++i) {
            paintStripTab(g, deps.theme, tabRects[i], tabs[i].number, text(tabs[i].name),
                          tabs[i].active);
        }
        paintScribble(g);
        // Connection status: symbol and short port text (display-only, UX-PERF-17).
        const auto state =
            presentation::linkState(deps.facade.inputStatus(), deps.facade.outputStatus());
        if (!deps.hosted) {
            paintLinkStatus(g, deps.theme, status, presentation::linkColourToken(state),
                            statusText ? text(shownStatus) : juce::String{},
                            model.connectionProblem() ? "color.state.warning"
                                                      : "color.text.secondary",
                            lamps.out(), lamps.in());
        }
        paintSettings(g);
        paintHold(g, editRect, Hold::edit, "HOLD TO EDIT");
        paintHold(g, projectsRect, Hold::projects, "HOLD FOR PROJECTS");
    }
};

PerformanceView::PerformanceView(UiDeps deps) : impl_(std::make_unique<Impl>(*this, deps)) {
    setOpaque(true);
    setSize(800, 600);
}

PerformanceView::~PerformanceView() = default;

void PerformanceView::resized() {
    impl_->closeArpPanel();  // the keyboard moved; the panel would be off its cell
    impl_->layout();
    impl_->model.setViewport({static_cast<float>(impl_->surface.getWidth()),
                              static_cast<float>(impl_->surface.getHeight())});
}

void PerformanceView::paint(juce::Graphics& g) {
    g.fillAll(impl_->col("color.surface.base"));
    {
        const juce::Graphics::ScopedSaveState state(g);
        g.reduceClipRegion(impl_->surface);
        g.setOrigin(impl_->surface.getPosition());
        renderScene(g, impl_->model.scene(), &impl_->backdrop);
    }
    impl_->paintStripChrome(g);
}

void PerformanceView::mouseDown(const juce::MouseEvent& e) {
    const auto id = e.source.getIndex();
    const auto pos = e.getPosition();
    if (impl_->arpPanel) {
        impl_->closeArpPanel();  // a touch outside the panel (inside it is the panel's own)
        return;
    }
    if (pos.y < impl_->stripBottom) {
        // A hold control's hit area is its width by the strip's full height (UX-PERF-07).
        for (const auto target : {Impl::Hold::edit, Impl::Hold::projects}) {
            const auto& rect = target == Impl::Hold::edit ? impl_->editRect : impl_->projectsRect;
            if (pos.x >= rect.getX() && pos.x < rect.getRight()) {
                impl_->lockPointer = id;
                impl_->model.exitDown(target);
                return;
            }
        }
        if (pos.x >= impl_->settingsRect.getX() && pos.x < impl_->settingsRect.getRight()) {
            impl_->settingsPointer = id;
            repaint(impl_->settingsRect);
            return;
        }
        for (std::size_t i = 0; i < impl_->tabRects.size(); ++i) {
            if (pos.x >= impl_->tabRects[i].getX() && pos.x < impl_->tabRects[i].getRight()) {
                impl_->model.selectTab(i);
                break;
            }
        }
        return;
    }
    impl_->surfacePointers.insert(id);
    impl_->model.pointer(impl_->input(e, control_engine::PointerPhase::down));
    if (const auto request = impl_->model.takeArpPanelRequest()) {
        impl_->openArpPanel(*request);
    }
}

void PerformanceView::mouseDrag(const juce::MouseEvent& e) {
    if (impl_->surfacePointers.contains(e.source.getIndex())) {
        impl_->model.pointer(impl_->input(e, control_engine::PointerPhase::move));
    }
}

void PerformanceView::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
    if (e.getPosition().y < impl_->stripBottom) {
        return;
    }
    const auto pos = e.getEventRelativeTo(this).position - impl_->surface.getPosition().toFloat();
    control_engine::WheelEvent event;
    event.deltaX = w.deltaX * kWheelScale;
    event.deltaY = -w.deltaY * kWheelScale;  // JUCE: positive = up; the engine: positive = down
    event.precise = w.isSmooth;
    event.modifiers = {e.mods.isShiftDown(), e.mods.isAltDown(), e.mods.isCommandDown(),
                       e.mods.isCtrlDown()};
    event.timestamp = impl_->deps.clock.now();
    impl_->model.wheel({pos.x, pos.y}, event);
}

void PerformanceView::mouseUp(const juce::MouseEvent& e) {
    const auto id = e.source.getIndex();
    if (id == impl_->lockPointer) {
        impl_->lockPointer = -1;
        impl_->model.exitUp();
    }
    if (id == impl_->settingsPointer) {
        impl_->settingsPointer = -1;
        repaint(impl_->settingsRect);
        if (impl_->settingsRect.contains(e.getPosition())) {
            showSettings(impl_->deps, *this);
        }
    }
    if (impl_->surfacePointers.erase(id) > 0) {
        impl_->model.pointer(impl_->input(e, control_engine::PointerPhase::up));
    }
}

}  // namespace ms::ui_juce
