#include "monitor/Panel.h"

#include "ms/ui_juce/render/Render.h"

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

#if JUCE_IOS
class PanelOverlay final : public juce::Component {
public:
    PanelOverlay(juce::Component& owner, const juce::String& title,
                 std::unique_ptr<juce::Component> content, const design::ResolvedTheme& theme)
        : theme_(theme), content_(std::move(content)), watch_(owner, *this) {
        setName(title);
        title_.setText(title, juce::dontSendNotification);
        title_.setColour(juce::Label::textColourId, toColour(theme_.colour("color.text.primary")));
        close_.onClick = [this] { watch_.closeLater(); };
        addAndMakeVisible(title_);
        addAndMakeVisible(close_);
        addAndMakeVisible(*content_);
        owner.addAndMakeVisible(this);
        setBounds(owner.getLocalBounds());
        toFront(true);
    }

    void paint(juce::Graphics& g) override {
        g.fillAll(toColour(theme_.colour("color.surface.chrome")));
    }
    void resized() override {
        auto r = getLocalBounds();
        auto header =
            r.removeFromTop(juce::roundToInt(theme_.number("component.chrome.toolbarHeight")))
                .reduced(juce::roundToInt(theme_.number("space.2")), 0);
        close_.setBounds(header.removeFromRight(header.getHeight() * 2));
        title_.setBounds(header);
        content_->setBounds(r);
    }

private:
    const design::ResolvedTheme& theme_;
    juce::Label title_;
    juce::TextButton close_{"Close"};
    std::unique_ptr<juce::Component> content_;
    OwnerWatch watch_;
};
#else
class PanelWindow final : public juce::DocumentWindow {
public:
    PanelWindow(juce::Component& owner, const juce::String& title,
                std::unique_ptr<juce::Component> content, juce::Rectangle<int> size,
                const design::ResolvedTheme& theme)
        : juce::DocumentWindow(title, toColour(theme.colour("color.surface.chrome")),
                               juce::DocumentWindow::closeButton),
          watch_(owner, *this) {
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

void showPanel(juce::Component& anchor, const juce::String& title,
               std::unique_ptr<juce::Component> content, juce::Rectangle<int> size,
               const design::ResolvedTheme& theme) {
    auto* owner = anchor.getTopLevelComponent();
    if (auto* open = findPanel(*owner, title)) {
        open->toFront(true);
        return;
    }
#if JUCE_IOS
    juce::ignoreUnused(size);
    new PanelOverlay(*owner, title, std::move(content), theme);  // deletes itself
#else
    new PanelWindow(*owner, title, std::move(content), size, theme);  // deletes itself
#endif
}

}  // namespace ms::ui_juce
