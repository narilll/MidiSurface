#include "ms/ui_juce/performance/PerformanceView.h"

#include "ms/presentation/performance/PerformanceSurfaceModel.h"
#include "ms/ui_juce/render/Render.h"

#include <algorithm>
#include <set>

namespace ms::ui_juce {

namespace {

// UI_UX_SPEC §6.2: the strip is 44 pt high; the lock control is a square at its right end.
constexpr int kStripHeight = 44;
constexpr int kTabWidth = 96;
constexpr int kMargin = 8;

}  // namespace

struct PerformanceView::Impl {
    Impl(PerformanceView& o, UiDeps d)
        : owner(o), deps(d),
          model(presentation::ModelDeps{d.facade, d.types, d.theme, d.painters, d.clock}),
          vblank(&o, [this] { onVBlank(); }) {}

    PerformanceView& owner;
    UiDeps deps;
    presentation::PerformanceSurfaceModel model;
    juce::VBlankAttachment vblank;
    std::set<int> surfacePointers;
    int lockPointer = -1;
    bool wasHeld = false;

    juce::Rectangle<int> strip() const {
        return owner.getLocalBounds().removeFromBottom(kStripHeight);
    }
    juce::Rectangle<int> lockRect() const {
        return strip().removeFromRight(kStripHeight).reduced(kMargin / 2);
    }
    juce::Rectangle<int> tabRect(std::size_t i) const {
        return strip()
            .withTrimmedLeft(kMargin + static_cast<int>(i) * kTabWidth)
            .withWidth(kTabWidth);
    }

    void onVBlank() {
        const bool changed = model.onFrame();
        const bool held = model.exitProgress() > 0.F;
        if (changed) {
            owner.repaint();
        } else if (held || wasHeld || model.showExitHint()) {
            owner.repaint(strip());
        }
        wasHeld = held;
    }

    presentation::PointerInput input(const juce::MouseEvent& e,
                                     control_engine::PointerPhase phase) const {
        const auto pos = e.getEventRelativeTo(&owner).position;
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
};

PerformanceView::PerformanceView(UiDeps deps) : impl_(std::make_unique<Impl>(*this, deps)) {
    setOpaque(true);
    setSize(800, 600);
}

PerformanceView::~PerformanceView() = default;

void PerformanceView::resized() {
    const auto area = getLocalBounds().withTrimmedBottom(kStripHeight);
    impl_->model.setViewport(
        {static_cast<float>(area.getWidth()), static_cast<float>(area.getHeight())});
}

void PerformanceView::paint(juce::Graphics& g) {
    const auto& theme = impl_->deps.theme;
    {
        const juce::Graphics::ScopedSaveState state(g);
        g.reduceClipRegion(getLocalBounds().withTrimmedBottom(kStripHeight));
        renderScene(g, impl_->model.scene());
    }

    const auto strip = impl_->strip();
    g.setColour(toColour(theme.colour("color.surface.chrome")));
    g.fillRect(strip);

    const auto tabs = impl_->model.tabs();
    g.setFont(juce::FontOptions(14.F));
    for (std::size_t i = 0; i < tabs.size(); ++i) {
        const auto r = impl_->tabRect(i).reduced(2);
        if (tabs[i].active) {
            g.setColour(toColour(theme.colour("color.surface.raised")));
            g.fillRoundedRectangle(r.toFloat(), 6.F);
        }
        g.setColour(
            toColour(theme.colour(tabs[i].active ? "color.text.primary" : "color.text.secondary")));
        g.drawText(juce::String::fromUTF8(tabs[i].name.c_str()), r, juce::Justification::centred,
                   true);
    }

    // Connection summary between the tabs and the lock control.
    const int tabsEnd = kMargin + static_cast<int>(tabs.size()) * kTabWidth;
    auto textArea = strip.withTrimmedLeft(tabsEnd).withTrimmedRight(kStripHeight + kMargin);
    const auto problem = impl_->model.connectionProblem();
    g.setColour(toColour(theme.slot("amber").base));
    if (!problem) {
        g.setColour(toColour(theme.colour("color.text.secondary")));
    }
    auto text = impl_->model.connectionSummary();
    if (impl_->model.showExitHint()) {
        text = "Hold to exit";
    }
    g.drawText(juce::String::fromUTF8(text.c_str()), textArea, juce::Justification::centredRight,
               true);

    // Lock control with progress ring.
    const auto lock = impl_->lockRect().toFloat().reduced(4.F);
    g.setColour(toColour(theme.colour("color.text.secondary")));
    g.drawEllipse(lock, 2.F);
    const auto progress = impl_->model.exitProgress();
    if (progress > 0.F) {
        juce::Path ring;
        ring.addCentredArc(lock.getCentreX(), lock.getCentreY(), lock.getWidth() / 2,
                           lock.getHeight() / 2, 0.F, 0.F,
                           juce::MathConstants<float>::twoPi * progress, true);
        g.setColour(toColour(theme.slot("amber").base));
        g.strokePath(ring, juce::PathStrokeType(3.F));
    }
    g.setColour(toColour(theme.colour("color.text.primary")));
    g.fillRoundedRectangle(lock.reduced(lock.getWidth() * 0.32F), 2.F);
}

void PerformanceView::mouseDown(const juce::MouseEvent& e) {
    const auto id = e.source.getIndex();
    const auto pos = e.getPosition();
    if (impl_->strip().contains(pos)) {
        if (impl_->lockRect().contains(pos)) {
            impl_->lockPointer = id;
            impl_->model.exitDown();
            return;
        }
        const auto count = impl_->model.tabs().size();
        for (std::size_t i = 0; i < count; ++i) {
            if (impl_->tabRect(i).contains(pos)) {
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
