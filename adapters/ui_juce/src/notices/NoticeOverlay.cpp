#include "ms/ui_juce/notices/NoticeOverlay.h"

#include "ms/presentation/notices/NoticeModel.h"
#include "ms/ui_juce/chrome/Chrome.h"
#include "ms/ui_juce/render/Render.h"

#include <algorithm>

namespace ms::ui_juce {

namespace {
constexpr float kIconDiameter = 18.F;  // ponytail: token missing, DESIGN_SYSTEM §12.8 icon size
}

struct NoticeOverlay::Impl {
    Impl(NoticeOverlay& o, UiDeps d)
        : owner(o), deps(d), model(d.facade, d.theme, d.clock), vblank(&o, [this] { onVBlank(); }) {
    }

    struct Placed {
        juce::Rectangle<int> bounds;
        std::size_t index = 0;
        bool banner = false;
    };

    int pad() const { return static_cast<int>(deps.theme.number("space.3")); }

    // Banners centred under the top bar, toasts above the bottom capsule row (UX-RESP-16), both at
    // most toastMaxWidth wide so they stay between the floating panels.
    std::vector<Placed> layout() const {
        std::vector<Placed> out;
        const auto frame = screenFrameOf(owner, deps.theme, deps.hosted);
        const auto bar = toJuce(frame.topBar);
        const auto h = static_cast<int>(deps.theme.number("component.chrome.toastMinHeight"));
        const auto maxW = static_cast<int>(deps.theme.number("component.chrome.toastMaxWidth"));
        const auto gap = static_cast<int>(deps.theme.number("space.2"));
        const auto body = toJuce(frame.body);
        const auto w = std::min(maxW, body.getWidth());
        int y = bar.getBottom() + gap;
        for (std::size_t i = 0; i < model.banners().size(); ++i) {
            out.push_back({{body.getCentreX() - (w / 2), y, w, h}, i, true});
            y += h + gap;
        }
        int bottom = toJuce(frame.bottomBar).getY() - gap;
        for (std::size_t i = model.toasts().size(); i-- > 0;) {
            out.push_back({{body.getCentreX() - (w / 2), bottom - h, w, h}, i, false});
            bottom -= h + gap;
        }
        return out;
    }

    juce::Rectangle<int> dismissRect(juce::Rectangle<int> r) const {
        return r.removeFromRight(static_cast<int>(deps.theme.number("component.chrome.rowHeight")));
    }

    void onVBlank() {
        if (model.onFrame()) {
            owner.repaint();
        }
    }

    juce::Colour severityColour(application::Notice::Severity s) const {
        switch (s) {
        case application::Notice::Severity::warning:
            return toColour(deps.theme.colour("color.state.warning"));
        case application::Notice::Severity::error:
            return toColour(deps.theme.colour("color.state.error"));
        case application::Notice::Severity::info:
            break;
        }
        return toColour(deps.theme.colour("color.text.secondary"));
    }

    NoticeOverlay& owner;
    UiDeps deps;
    presentation::NoticeModel model;
    juce::VBlankAttachment vblank;
};

NoticeOverlay::NoticeOverlay(UiDeps deps) : impl_(std::make_unique<Impl>(*this, deps)) {}

NoticeOverlay::~NoticeOverlay() = default;

void NoticeOverlay::paint(juce::Graphics& g) {
    const auto& theme = impl_->deps.theme;
    const auto radius = theme.number("radius.md");
    const auto pad = impl_->pad();
    for (const auto& p : impl_->layout()) {
        const auto r = p.bounds.toFloat();
        g.setColour(toColour(theme.colour("color.surface.overlay")));
        g.fillRoundedRectangle(r, radius);
        g.setColour(toColour(theme.colour("color.border.default")));
        g.drawRoundedRectangle(r.reduced(0.5F), radius, theme.number("stroke.hairline"));

        juce::String text;
        juce::Colour colour;
        if (p.banner) {
            text = juce::String::fromUTF8(impl_->model.banners()[p.index].text.c_str());
            colour = toColour(theme.colour("color.state.warning"));
        } else {
            const auto& t = impl_->model.toasts()[p.index];
            text = juce::String::fromUTF8(t.text.c_str());
            colour = impl_->severityColour(t.severity);
        }
        auto inner = p.bounds.reduced(pad, 0);
        const auto icon = inner.removeFromLeft(static_cast<int>(kIconDiameter)).toFloat();
        g.setColour(colour);
        g.fillEllipse(icon.withSizeKeepingCentre(kIconDiameter, kIconDiameter));
        inner.removeFromLeft(pad);
        if (p.banner) {
            const auto x = impl_->dismissRect(p.bounds);
            inner.setRight(x.getX());
            g.setColour(toColour(theme.colour("color.text.secondary")));
            g.setFont(juce::FontOptions(theme.number("type.size.lg")));
            g.drawText(juce::String::charToString(0x00D7), x, juce::Justification::centred);
        }
        g.setColour(toColour(theme.colour("color.text.primary")));
        g.setFont(juce::FontOptions(theme.number("type.size.md")));
        g.drawText(text, inner, juce::Justification::centredLeft, true);
    }
}

void NoticeOverlay::resized() {}

bool NoticeOverlay::hitTest(int x, int y) {
    const juce::Point<int> pt{x, y};
    for (const auto& p : impl_->layout()) {
        if (p.bounds.contains(pt)) {
            return true;
        }
    }
    return false;
}

void NoticeOverlay::mouseDown(const juce::MouseEvent& e) {
    const auto pt = e.getPosition();
    for (const auto& p : impl_->layout()) {
        if (!p.bounds.contains(pt)) {
            continue;
        }
        if (p.banner) {
            if (impl_->dismissRect(p.bounds).contains(pt)) {
                impl_->model.dismissBanner(impl_->model.banners()[p.index].code);
            }
        } else {
            impl_->model.dismissToast(impl_->model.toasts()[p.index].id);
        }
        repaint();
        return;
    }
}

}  // namespace ms::ui_juce
