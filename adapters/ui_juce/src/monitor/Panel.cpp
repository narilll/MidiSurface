#include "monitor/Panel.h"

#include "ms/ui_juce/chrome/Chrome.h"
#include "ms/ui_juce/render/Render.h"

#include <algorithm>

namespace ms::ui_juce {
namespace {

// Deletes the panel when the component it belongs to is deleted, or later on request.
class OwnerWatch final : private juce::ComponentListener {
public:
    OwnerWatch(juce::Component& owner, juce::Component& panel) : owner_(&owner), panel_(panel) {
        owner_->addComponentListener(this);
    }
    ~OwnerWatch() override {
        if (owner_ != nullptr) {
            owner_->removeComponentListener(this);
        }
    }
    OwnerWatch(const OwnerWatch&) = delete;
    OwnerWatch& operator=(const OwnerWatch&) = delete;
    OwnerWatch(OwnerWatch&&) = delete;
    OwnerWatch& operator=(OwnerWatch&&) = delete;

    // Deferred, so the panel is never deleted inside its own callback.
    void closeLater() {
        juce::MessageManager::callAsync(
            [safe = juce::Component::SafePointer(&panel_)] { delete safe.getComponent(); });
    }
    juce::Component* owner() const { return owner_; }

private:
    void componentBeingDeleted(juce::Component& c) override {
        c.removeComponentListener(this);
        owner_ = nullptr;
        delete &panel_;  // the owner's views and the deps behind them are still alive here
    }
    void componentMovedOrResized(juce::Component& c, bool /*wasMoved*/,
                                 bool /*wasResized*/) override {
        if (panel_.getParentComponent() == &c) {
            panel_.setBounds(c.getLocalBounds());
        }
    }

    juce::Component* owner_;
    juce::Component& panel_;
};

// A sheet over the window: a scrim, then a flat panel with the title and a Done button, kept
// inside the safe frame (UX-RESP-16). Tapping the scrim closes it as well.
class PanelOverlay final : public juce::Component {
public:
    PanelOverlay(juce::Component& owner, const juce::String& title,
                 std::unique_ptr<juce::Component> content, juce::Rectangle<int> size,
                 const design::ResolvedTheme& theme, bool hosted)
        : theme_(theme), hosted_(hosted), size_(size), content_(std::move(content)),
          watch_(owner, *this) {
        setName(title);
        title_.setText(title, juce::dontSendNotification);
        title_.setFont(toFont({theme_.number("type.size.xl"), presentation::FontWeight::semibold}));
        title_.setBorderSize({});
        title_.setColour(juce::Label::textColourId, toColour(theme_.colour("color.text.primary")));
        setLook(done_, "primary");
        done_.onClick = [this] { watch_.closeLater(); };
        addAndMakeVisible(title_);
        addAndMakeVisible(done_);
        addAndMakeVisible(*content_);
        owner.addAndMakeVisible(this);
        setBounds(owner.getLocalBounds());
        toFront(true);
    }

    void paint(juce::Graphics& g) override {
        g.fillAll(toColour(theme_.colour("color.surface.scrim")));
        const auto r = sheet().toFloat();
        // Night Desk (§12.4): a flat chrome sheet, printed outline, a rule under the header.
        const auto radius = theme_.number("radius.sm");
        g.setColour(toColour(theme_.colour("color.surface.chrome")));
        g.fillRoundedRectangle(r, radius);
        g.setColour(toColour(theme_.colour("color.border.strong")));
        g.drawRoundedRectangle(r.reduced(0.5F), radius, theme_.number("stroke.hairline"));
        g.setColour(toColour(theme_.colour("color.border.default")));
        g.fillRect(juce::Rectangle<float>{
            r.getX(), static_cast<float>(content_->getY()) - theme_.number("space.2"), r.getWidth(),
            theme_.number("stroke.hairline")});
    }
    void resized() override {
        const auto pad = juce::roundToInt(theme_.number("space.6"));
        auto r = sheet().reduced(pad, juce::roundToInt(theme_.number("space.4")));
        auto header =
            r.removeFromTop(juce::roundToInt(theme_.number("component.chrome.rowHeight")));
        done_.setBounds(header.removeFromRight(
            juce::roundToInt(theme_.number("component.chrome.toolbarButtonMaxWidth"))));
        title_.setBounds(header);
        r.removeFromTop(juce::roundToInt(theme_.number("space.4")));
        content_->setBounds(r);
    }
    void mouseDown(const juce::MouseEvent& e) override {
        if (!sheet().contains(e.getPosition())) {
            watch_.closeLater();
        }
    }
    bool keyPressed(const juce::KeyPress& k) override {
        if (k == juce::KeyPress::escapeKey) {
            watch_.closeLater();
            return true;
        }
        return false;
    }

private:
    // The preferred size (content plus header), at most the safe area between the top bar row
    // and the bottom capsule row, centred in it.
    juce::Rectangle<int> sheet() const {
        const auto f = screenFrameOf(*this, theme_, hosted_);
        const auto area = toJuce(f.body)
                              .withTop(juce::roundToInt(f.topBar.y))
                              .withBottom(juce::roundToInt(f.body.bottom()));
        const auto header =
            juce::roundToInt(theme_.number("component.chrome.rowHeight") +
                             theme_.number("space.2") + (2 * theme_.number("space.4")));
        const auto w = std::min(area.getWidth(),
                                size_.getWidth() + juce::roundToInt(2 * theme_.number("space.6")));
        const auto h = std::min(area.getHeight(), size_.getHeight() + header);
        return area.withSizeKeepingCentre(w, h);
    }

    const design::ResolvedTheme& theme_;
    bool hosted_;
    juce::Rectangle<int> size_;
    juce::Label title_;
    juce::TextButton done_{"DONE"};
    std::unique_ptr<juce::Component> content_;
    OwnerWatch watch_;
};

#if !JUCE_IOS
class PanelWindow final : public juce::DocumentWindow {
public:
    PanelWindow(juce::Component& owner, const juce::String& title,
                std::unique_ptr<juce::Component> content, juce::Rectangle<int> size,
                const design::ResolvedTheme& theme)
        : juce::DocumentWindow(title, toColour(theme.colour("color.surface.chrome")),
                               juce::DocumentWindow::closeButton),
          watch_(owner, *this) {
        // The owner's look, unless it is the process default: the owner's own look dies before
        // this window is deleted (OwnerWatch), which JUCE asserts on in debug.
        if (&owner.getLookAndFeel() != &juce::LookAndFeel::getDefaultLookAndFeel()) {
            setLookAndFeel(&owner.getLookAndFeel());
        }
        setUsingNativeTitleBar(true);
        content->setSize(size.getWidth(), size.getHeight());
        setContentOwned(content.release(), true);
        setResizable(true, false);
        centreAroundComponent(&owner, getWidth(), getHeight());
        setVisible(true);
    }

    void closeButtonPressed() override { watch_.closeLater(); }

private:
    OwnerWatch watch_;
};
#endif

juce::Component* findPanel(juce::Component& owner, const juce::String& title) {
    for (auto* child : owner.getChildren()) {
        if (child->getName() == title) {
            return child;
        }
    }
    for (int i = 0; i < juce::TopLevelWindow::getNumTopLevelWindows(); ++i) {
        auto* w = juce::TopLevelWindow::getTopLevelWindow(i);
        if (w != &owner && w->getName() == title) {
            return w;
        }
    }
    return nullptr;
}

}  // namespace

void showSheet(juce::Component& anchor, const juce::String& title,
               std::unique_ptr<juce::Component> content, juce::Rectangle<int> size,
               const design::ResolvedTheme& theme, bool hosted) {
    auto* owner = anchor.getTopLevelComponent();
    if (auto* open = findPanel(*owner, title)) {
        open->toFront(true);
        return;
    }
    new PanelOverlay(*owner, title, std::move(content), size, theme, hosted);  // deletes itself
}

void showPanel(juce::Component& anchor, const juce::String& title,
               std::unique_ptr<juce::Component> content, juce::Rectangle<int> size,
               const design::ResolvedTheme& theme, bool hosted) {
    auto* owner = anchor.getTopLevelComponent();
    if (auto* open = findPanel(*owner, title)) {
        open->toFront(true);
        return;
    }
#if JUCE_IOS
    new PanelOverlay(*owner, title, std::move(content), size, theme, hosted);  // deletes itself
#else
    static_cast<void>(hosted);  // a window of its own: the insets are the screen's
    new PanelWindow(*owner, title, std::move(content), size, theme);  // deletes itself
#endif
}

}  // namespace ms::ui_juce
