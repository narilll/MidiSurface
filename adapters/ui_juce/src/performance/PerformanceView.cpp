#include "ms/ui_juce/performance/PerformanceView.h"

#include "ms/presentation/chrome/Chrome.h"
#include "ms/presentation/performance/PerformanceSurfaceModel.h"
#include "ms/ui_juce/chrome/Chrome.h"
#include "ms/ui_juce/render/Render.h"

#include <set>
#include <string>
#include <vector>

namespace ms::ui_juce {

namespace {

// Logical points per JUCE wheel unit (one notch is about 0.1 units).
constexpr float kWheelScale = 100.F;

}  // namespace

// The surface fills the safe area below the top bar row; above it, centred, one floating capsule
// holds the page tabs, the connection status and the "Hold to edit" and "Hold for projects"
// controls (UX-PERF-02, UX-PERF-07). Touches on the capsule never reach the surface and the reverse
// (UX-PERF-04).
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
    Hold lockTarget = Hold::edit;
    bool wasHeld = false;

    // Capsule layout, rebuilt when the window, the tabs or the status text change.
    juce::Rectangle<int> surface, capsule, status, editRect, projectsRect;
    bool compact = false;  // both hold controls show their icon only (narrow window)
    std::vector<juce::Rectangle<int>> tabRects;
    std::vector<int> separators;
    std::vector<presentation::PerformanceSurfaceModel::Tab> tabs;
    std::string statusText;

    int px(const char* token) const { return juce::roundToInt(deps.theme.number(token)); }
    juce::Colour col(const char* token) const { return toColour(deps.theme.colour(token)); }
    juce::Font font(const char* size) const {
        return juce::Font{juce::FontOptions{deps.theme.number(size)}};
    }
    // Rounded up plus a point: drawText curtails text that is a fraction too wide.
    static int width(const juce::Font& f, const juce::String& s) {
        return juce::GlyphArrangement::getStringWidthInt(f, s) + 1;
    }
    static juce::String text(const std::string& s) { return juce::String::fromUTF8(s.c_str()); }

    void layout() {
        const auto frame = screenFrameOf(owner, deps.theme);
        surface = toJuce(frame.surface);
        tabs = model.tabs();
        statusText = model.capsuleText();
        const int pad = px("space.1");
        const int h = px("component.chrome.capsuleHeight");
        const int sep = px("space.3");
        const int item = px("space.4");
        std::vector<int> widths;
        for (const auto& t : tabs) {
            widths.push_back(width(font("type.size.sm"), text(t.name)) + (2 * item));
        }
        const int statusW = px("component.chrome.statusDotDiameter") + px("space.2") +
                            width(font("type.size.sm"), text(statusText)) + (2 * px("space.2"));
        const auto holdW = [&](const char* label) {
            return px("space.4") +
                   (compact ? 0 : px("space.2") + width(font("type.size.sm"), label)) +
                   (2 * px("space.3"));
        };
        const auto bar = toJuce(frame.topBar);
        int total = 0;
        int editW = 0;
        int projectsW = 0;
        // Wider than the bar row with the labels: icons only (UX-PERF-02).
        for (compact = false;; compact = true) {
            editW = holdW("Hold to edit");
            projectsW = holdW("Hold for projects");
            total = pad + statusW + sep + editW + projectsW + pad;
            for (const int w : widths) {
                total += w;
            }
            total += tabs.empty() ? 0 : sep;
            if (compact || total <= bar.getWidth()) {
                break;
            }
        }
        total = std::min(total, bar.getWidth());
        const int x = std::clamp((owner.getWidth() / 2) - (total / 2), bar.getX(),
                                 std::max(bar.getX(), bar.getRight() - total));
        capsule = {x, bar.getCentreY() - (h / 2), total, h};

        auto row = capsule.reduced(pad);
        tabRects.clear();
        separators.clear();
        for (const int w : widths) {
            tabRects.push_back(row.removeFromLeft(w));
        }
        if (!tabs.empty()) {
            separators.push_back(row.removeFromLeft(sep).getCentreX());
        }
        projectsRect = row.removeFromRight(projectsW);
        editRect = row.removeFromRight(editW);
        separators.push_back(row.removeFromRight(sep).getCentreX());
        status = row;
    }

    void onVBlank() {
        const bool changed = model.onFrame();
        const bool held =
            model.exitProgress(Hold::edit) > 0.F || model.exitProgress(Hold::projects) > 0.F;
        if (model.tabs() != tabs || model.capsuleText() != statusText) {
            layout();
            owner.repaint();
        } else if (changed) {
            owner.repaint();
        } else if (held || wasHeld || model.showExitHint(Hold::edit) ||
                   model.showExitHint(Hold::projects)) {
            owner.repaint(capsule);
        }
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

    // The `lock` glyph: shackle arc over a rounded body.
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

    // The `library` glyph: a 2x2 grid of rounded squares.
    void libraryGlyph(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c) const {
        const float gap = deps.theme.number("space.half");
        const float cell = (r.getWidth() - gap) / 2;
        g.setColour(c);
        for (int i = 0; i < 4; ++i) {
            const juce::Rectangle<float> sq{r.getX() + (static_cast<float>(i % 2) * (cell + gap)),
                                            r.getY() + (static_cast<float>(i / 2) * (cell + gap)),
                                            cell, cell};
            g.drawRoundedRectangle(sq.reduced(deps.theme.number("stroke.regular") / 2),
                                   deps.theme.number("radius.sm") / 2,
                                   deps.theme.number("stroke.regular"));
        }
    }

    // A hold control: glyph, progress ring while held, label (warning after an early release,
    // UX-PERF-09).
    void paintHold(juce::Graphics& g, juce::Rectangle<int> rect, Hold target,
                   const char* label) const {
        const auto progress = model.exitProgress(target);
        if (progress > 0.F) {
            g.setColour(col("color.surface.pressed"));
            g.fillRoundedRectangle(rect.toFloat(), static_cast<float>(rect.getHeight()) / 2);
        }
        auto e = rect.reduced(px("space.3"), 0);
        const auto icon =
            e.removeFromLeft(px("space.4"))
                .toFloat()
                .withSizeKeepingCentre(deps.theme.number("space.4"), deps.theme.number("space.4"));
        const auto glyph = icon.reduced(deps.theme.number("space.half"));
        if (target == Hold::edit) {
            lockGlyph(g, glyph, col("color.text.primary"));
        } else {
            libraryGlyph(g, glyph, col("color.text.primary"));
        }
        if (progress > 0.F) {
            const auto ring = icon.expanded(deps.theme.number("space.1"));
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
        g.setColour(col(model.showExitHint(target) ? "color.state.warning" : "color.text.primary"));
        g.drawText(label, e, juce::Justification::centredLeft, true);
    }

    void paintCapsule(juce::Graphics& g) const {
        const auto r = capsule.toFloat().reduced(0.5F);
        g.setColour(col("color.surface.chrome"));
        g.fillRoundedRectangle(r, r.getHeight() / 2);
        g.setColour(col("color.border.default"));
        g.drawRoundedRectangle(r, r.getHeight() / 2, deps.theme.number("stroke.hairline"));

        g.setFont(font("type.size.sm"));
        for (std::size_t i = 0; i < tabRects.size() && i < tabs.size(); ++i) {
            const auto t = tabRects[i].toFloat();
            if (tabs[i].active) {
                g.setColour(col("color.accent.dim"));
                g.fillRoundedRectangle(t, t.getHeight() / 2);
            }
            g.setColour(col(tabs[i].active ? "color.text.primary" : "color.text.secondary"));
            g.drawText(text(tabs[i].name), tabRects[i], juce::Justification::centred, true);
        }
        g.setColour(col("color.border.default"));
        const int sepH = px("space.6");
        for (const int x : separators) {
            g.fillRect(x, capsule.getCentreY() - (sepH / 2), px("stroke.hairline"), sepH);
        }

        // Connection status: symbol and short port text (display-only, UX-PERF-17).
        auto s = status.reduced(px("space.2"), 0);
        const float d = deps.theme.number("component.chrome.statusDotDiameter");
        const auto state =
            presentation::linkState(deps.facade.inputStatus(), deps.facade.outputStatus());
        g.setColour(col(presentation::linkColourToken(state)));
        g.fillEllipse(static_cast<float>(s.getX()), static_cast<float>(s.getCentreY()) - (d / 2), d,
                      d);
        s.removeFromLeft(juce::roundToInt(d) + px("space.2"));
        g.setColour(
            col(model.connectionProblem() ? "color.state.warning" : "color.text.secondary"));
        g.drawText(text(statusText), s, juce::Justification::centredLeft, true);

        paintHold(g, editRect, Hold::edit, "Hold to edit");
        paintHold(g, projectsRect, Hold::projects, "Hold for projects");
    }
};

PerformanceView::PerformanceView(UiDeps deps) : impl_(std::make_unique<Impl>(*this, deps)) {
    setOpaque(true);
    setSize(800, 600);
}

PerformanceView::~PerformanceView() = default;

void PerformanceView::resized() {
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
        renderScene(g, impl_->model.scene());
    }
    impl_->paintCapsule(g);
}

void PerformanceView::mouseDown(const juce::MouseEvent& e) {
    const auto id = e.source.getIndex();
    const auto pos = e.getPosition();
    if (impl_->capsule.contains(pos)) {
        // The exit control's hit area is the capsule's full height (≥ 44 pt, UX-PERF-07).
        for (const auto target : {Impl::Hold::edit, Impl::Hold::projects}) {
            const auto& rect = target == Impl::Hold::edit ? impl_->editRect : impl_->projectsRect;
            if (rect.withY(impl_->capsule.getY())
                    .withHeight(impl_->capsule.getHeight())
                    .contains(pos)) {
                impl_->lockPointer = id;
                impl_->model.exitDown(target);
                return;
            }
        }
        for (std::size_t i = 0; i < impl_->tabRects.size(); ++i) {
            if (impl_->tabRects[i].contains(pos)) {
                impl_->model.selectTab(i);
                break;
            }
        }
        return;
    }
    impl_->surfacePointers.insert(id);
    impl_->model.pointer(impl_->input(e, control_engine::PointerPhase::down));
}

void PerformanceView::mouseDrag(const juce::MouseEvent& e) {
    if (impl_->surfacePointers.contains(e.source.getIndex())) {
        impl_->model.pointer(impl_->input(e, control_engine::PointerPhase::move));
    }
}

void PerformanceView::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
    if (impl_->capsule.contains(e.getPosition())) {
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
    if (impl_->surfacePointers.erase(id) > 0) {
        impl_->model.pointer(impl_->input(e, control_engine::PointerPhase::up));
    }
}

}  // namespace ms::ui_juce
