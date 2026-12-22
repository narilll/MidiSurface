#include "ms/ui_juce/connections/Connections.h"

#include "monitor/Panel.h"

#include "ms/presentation/chrome/Chrome.h"
#include "ms/ui_juce/chrome/Chrome.h"
#include "ms/ui_juce/render/Render.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace ms::ui_juce {
namespace {

juce::String text(const std::string& s) { return juce::String::fromUTF8(s.c_str()); }

// One row of a grouped list: label column, main text, trailing status text with a symbol, and a
// chevron when it opens something. A tap runs `onTap` (when set).
class Row final : public juce::Component {
public:
    struct Content {
        juce::String label;  // fixed-width first column; "" for none
        juce::String main;
        const char* mainColour = "color.text.primary";
        juce::String status;
        const char* statusColour = "color.text.tertiary";
        const char* dot = nullptr;  // colour token of a leading status dot
        bool hollowDot = false;
        bool chevron = false;
        bool activity = false;  // an activity dot before the status (UX-CONN-03)
    };
    Row(const design::ResolvedTheme& theme, Content c, std::function<void(Row&)> onTap)
        : theme_(theme), c_(std::move(c)), onTap_(std::move(onTap)) {}

    void paint(juce::Graphics& g) override {
        const auto col = [this](const char* t) { return toColour(theme_.colour(t)); };
        auto r = getLocalBounds().reduced(px("space.4"), 0);
        if (c_.chevron) {
            g.setColour(col("color.text.tertiary"));
            g.setFont(juce::FontOptions(theme_.number("type.size.lg")));
            g.drawText(juce::String::fromUTF8("\xE2\x80\xBA"), r.removeFromRight(px("space.4")),
                       juce::Justification::centredRight);
            r.removeFromRight(px("space.2"));
        }
        if (c_.dot != nullptr) {
            const float d = theme_.number("component.chrome.statusDotDiameter");
            const auto dot =
                r.removeFromLeft(juce::roundToInt(d)).toFloat().withSizeKeepingCentre(d, d);
            g.setColour(col(c_.dot));
            if (c_.hollowDot) {
                g.drawEllipse(dot.reduced(1.F), theme_.number("stroke.emphasis"));
            } else {
                g.fillEllipse(dot);
            }
            r.removeFromLeft(px("space.3"));
        }
        if (c_.label.isNotEmpty()) {
            g.setColour(col("color.text.secondary"));
            g.setFont(juce::FontOptions(theme_.number("type.size.md")));
            g.drawText(c_.label, r.removeFromLeft(px("component.chrome.endpointLabelWidth")),
                       juce::Justification::centredLeft, true);
        }
        if (c_.activity) {
            const float d = theme_.number("component.chrome.statusDotDiameter");
            const auto dot =
                r.removeFromRight(juce::roundToInt(d)).toFloat().withSizeKeepingCentre(d, d);
            g.setColour(col(lit_ ? "color.state.success" : "color.text.tertiary"));
            g.fillEllipse(dot);
            r.removeFromRight(px("space.2"));
        }
        if (c_.status.isNotEmpty()) {
            g.setColour(col(c_.statusColour));
            g.setFont(juce::FontOptions(theme_.number("type.size.sm")));
            const auto w =
                juce::GlyphArrangement::getStringWidthInt(g.getCurrentFont(), c_.status) + 1;
            g.drawText(c_.status, r.removeFromRight(w), juce::Justification::centredRight, false);
            r.removeFromRight(px("space.3"));
        }
        g.setColour(col(c_.mainColour));
        g.setFont(juce::FontOptions(theme_.number("type.size.md")));
        g.drawText(c_.main, r, juce::Justification::centredLeft, true);
    }
    void mouseUp(const juce::MouseEvent& e) override {
        if (onTap_ && getLocalBounds().contains(e.getPosition())) {
            onTap_(*this);
        }
    }
    void setLit(bool lit) {
        if (lit != lit_) {
            lit_ = lit;
            repaint();
        }
    }

private:
    int px(const char* token) const { return juce::roundToInt(theme_.number(token)); }

    const design::ResolvedTheme& theme_;
    Content c_;
    bool lit_ = false;
    std::function<void(Row&)> onTap_;
};

// The on/off switch of the network session row.
class Switch final : public juce::Component {
public:
    Switch(const design::ResolvedTheme& theme, bool on, std::function<void(bool)> changed)
        : theme_(theme), on_(on), changed_(std::move(changed)) {}
    void paint(juce::Graphics& g) override {
        const auto r = getLocalBounds().toFloat();
        g.setColour(toColour(theme_.colour(on_ ? "color.state.success" : "color.surface.pressed")));
        g.fillRoundedRectangle(r, r.getHeight() / 2);
        const float inset = theme_.number("space.half");
        const float d = r.getHeight() - (2 * inset);
        g.setColour(toColour(theme_.colour("color.text.primary")));
        g.fillEllipse(on_ ? r.getRight() - inset - d : r.getX() + inset, r.getY() + inset, d, d);
    }
    void mouseUp(const juce::MouseEvent& e) override {
        if (getLocalBounds().contains(e.getPosition())) {
            on_ = !on_;
            repaint();
            changed_(on_);
        }
    }

private:
    const design::ResolvedTheme& theme_;
    bool on_;
    std::function<void(bool)> changed_;
};

// The Connections sheet (UX-CONN-01..-08): THIS PROJECT (Output, Input rows opening a picker),
// NETWORK (session switch, peers with Connect / Disconnect), OTHER (Bluetooth MIDI devices, ports
// for other apps). From the Library only the device sections and the note of UX-CONN-08. Rebuilt
// asynchronously on every change, never while a picker is open.
class ConnectionsView final : public juce::Component,
                              private juce::AsyncUpdater,
                              private juce::Timer {
public:
    ConnectionsView(application::AppFacade& facade, const design::ResolvedTheme& theme)
        : facade_(facade), theme_(theme) {
        viewport_.setViewedComponent(&content_, false);
        viewport_.setScrollBarsShown(true, false);
        viewport_.setScrollBarThickness(px("space.1"));
        addAndMakeVisible(viewport_);
        width_ = px("component.chrome.sheetWidth") - (2 * px("space.6"));
        rebuild();
        setSize(width_, content_.getHeight());
        conn_ = facade_.changed.connect([this] { triggerAsyncUpdate(); });
        netConn_ = facade_.networkSession().changed.connect([this] { triggerAsyncUpdate(); });
        startTimerHz(60);  // activity dots: lit for motion.duration.activity, at least a frame
    }

    ~ConnectionsView() override {
        stopTimer();
        cancelPendingUpdate();
    }

    void resized() override {
        viewport_.setBounds(getLocalBounds());
        if (content_.getWidth() != getWidth()) {
            width_ = getWidth();
            rebuild();
        }
    }

private:
    // Paints the section titles, the grouped backgrounds and the separators of `content_`.
    class Content final : public juce::Component {
    public:
        explicit Content(const design::ResolvedTheme& theme) : theme_(theme) {}
        struct Title {
            juce::Rectangle<int> r;
            juce::String text;
        };
        // NOLINTBEGIN(cppcoreguidelines-non-private-member-variables-in-classes,misc-non-private-member-variables-in-classes)
        std::vector<Title> titles;
        std::vector<juce::Rectangle<int>> groups;
        std::vector<juce::Rectangle<int>> separators;
        std::vector<Title> notes;
        // NOLINTEND(cppcoreguidelines-non-private-member-variables-in-classes,misc-non-private-member-variables-in-classes)

        void paint(juce::Graphics& g) override {
            const auto col = [this](const char* t) { return toColour(theme_.colour(t)); };
            // Night Desk (§12.4): caps legends with a rule, groups as sunken wells with a printed
            // outline.
            const auto legend = legendFont(theme_, "type.size.2xs");
            g.setFont(legend);
            for (const auto& t : titles) {
                const int tw = std::min(t.r.getWidth(), textWidth(legend, t.text));
                g.setColour(col("color.text.secondary"));
                g.drawText(t.text, t.r.withWidth(tw), juce::Justification::centredLeft, true);
                const int gap = juce::roundToInt(theme_.number("space.3"));
                g.setColour(col("color.border.default"));
                g.fillRect(t.r.getX() + tw + gap, t.r.getCentreY(),
                           std::max(0, t.r.getWidth() - tw - gap),
                           juce::roundToInt(theme_.number("stroke.hairline")));
            }
            for (const auto& r : groups) {
                g.setColour(col("color.surface.sunken"));
                g.fillRect(r);
                g.setColour(col("color.border.default"));
                g.drawRect(r, juce::roundToInt(theme_.number("stroke.hairline")));
            }
            g.setColour(col("color.border.default"));
            for (const auto& r : separators) {
                g.fillRect(r);
            }
            g.setFont(juce::FontOptions(theme_.number("type.size.sm")));
            g.setColour(col("color.text.tertiary"));
            for (const auto& t : notes) {
                g.drawFittedText(t.text, t.r, juce::Justification::centredLeft, 2);
            }
        }

    private:
        const design::ResolvedTheme& theme_;
    };

    // UX-CONN-03: a dot lights while the row's port carried a message in the last
    // motion.duration.activity.
    struct Activity {
        Row* row = nullptr;
        std::uint64_t seen = 0;
        juce::uint32 until = 0;
    };
    void timerCallback() override {
        const auto now = juce::Time::getMillisecondCounter();
        const auto hold = static_cast<juce::uint32>(theme_.number("motion.duration.activity"));
        const auto tick = [&](Activity& a, std::uint64_t count) {
            if (count != a.seen) {
                a.seen = count;
                a.until = now + hold;
            }
            if (a.row != nullptr) {
                a.row->setLit(now < a.until);
            }
        };
        tick(outActivity_, facade_.outputActivity());
        tick(inActivity_, facade_.inputActivity());
    }

    void handleAsyncUpdate() override {
        if (juce::ModalComponentManager::getInstance()->getNumModalComponents() > 0) {
            triggerAsyncUpdate();  // after the picker (a modal menu) closes
            return;
        }
        rebuild();
    }

    int px(const char* token) const { return juce::roundToInt(theme_.number(token)); }

    // A section: caps title, then a rounded group whose rows `fill` adds through addRow.
    void section(int& y, const juce::String& title, const std::function<void()>& fill) {
        content_.titles.push_back({{0, y, width_, px("space.6")}, title.toUpperCase()});
        y += px("space.6") + px("space.2");
        groupTop_ = y;
        y_ = &y;
        fill();
        content_.groups.emplace_back(0, groupTop_, width_, y - groupTop_);
        y += px("space.6");
    }

    template <typename T>
    T& addRow(std::unique_ptr<T> c, int height) {
        auto& y = *y_;
        if (y != groupTop_) {
            content_.separators.emplace_back(px("space.4"), y, width_ - px("space.4"),
                                             px("stroke.hairline"));
        }
        c->setBounds(0, y, width_, height);
        y += height;
        auto& ref = *c;
        content_.addAndMakeVisible(ref);
        rows_.push_back(std::move(c));
        return ref;
    }

    Row& row(Row::Content c, std::function<void(Row&)> onTap = {}) {
        return addRow(std::make_unique<Row>(theme_, std::move(c), std::move(onTap)),
                      px("component.chrome.rowHeight") + px("space.3"));
    }

    // UX-CONN-11 (macOS): "Allowed", or an Allow button that opens the Mac's session to anyone.
    void allowRow(bool allowed) {
        Row::Content c;
        c.main = "Let iPad connect to this Mac";
        if (allowed) {
            c.status = "Allowed";
            c.statusColour = "color.state.success";
        }
        auto& r = row(std::move(c));
        if (allowed) {
            return;
        }
        auto b = std::make_unique<juce::TextButton>("Allow");
        setLook(*b, "tinted");
        const int bh = px("component.chrome.inputHeight");
        const int bw = b->getBestWidthForHeight(bh) + px("space.2");
        b->setBounds(r.getRight() - px("space.4") - bw, r.getY() + ((r.getHeight() - bh) / 2), bw,
                     bh);
        b->onClick = [this] {
            const auto res = facade_.networkSession().acceptEveryone();
            message_ = res.ok() ? juce::String() : text(res.error().message);
            triggerAsyncUpdate();
        };
        content_.addAndMakeVisible(*b);
        rows_.push_back(std::move(b));
    }

    void endpointRow(bool input) {
        const auto selected = input ? facade_.selectedInput() : facade_.selectedOutput();
        const auto status = input ? facade_.inputStatus() : facade_.outputStatus();
        const auto choices = presentation::portChoices(
            facade_.endpoints(), input ? routing::Direction::input : routing::Direction::output,
            selected);
        Row::Content c;
        c.label = input ? "Input" : "Output";
        c.main = "Not set";
        c.mainColour = "color.text.tertiary";
        for (const auto& ch : choices) {
            if (ch.selected && ch.ref) {
                c.main = text(ch.label);
                c.mainColour = "color.text.primary";
            }
        }
        if (selected) {  // an unset row says "Not set" once, in the main column
            c.status =
                juce::String::fromUTF8(status == routing::PortStatus::connected ? "\xE2\x97\x8F "
                                                                                : "\xE2\x97\x8B ") +
                presentation::portStatusText(status);
            c.statusColour = status == routing::PortStatus::connected ? "color.state.success"
                             : status == routing::PortStatus::missing ? "color.state.warning"
                                                                      : "color.text.tertiary";
        }
        c.chevron = true;
        c.activity = selected.has_value();
        auto& r = row(std::move(c),
                      [this, input, choices](Row& anchor) { pick(anchor, input, choices); });
        (input ? inActivity_ : outActivity_).row = &r;
    }

    // UX-CONN-02: the picker of one direction; choosing writes the device settings at once.
    void pick(Row& anchor, bool input, const std::vector<presentation::PortChoice>& choices) {
        juce::PopupMenu m;
        m.addSectionHeader(input ? "RECEIVE FROM" : "SEND TO");
        for (const auto& ch : choices) {
            juce::PopupMenu::Item item(text(ch.label));
            item.setTicked(ch.selected);
            item.setAction([this, input, ref = ch.ref] {
                const auto r = input ? facade_.selectInput(ref) : facade_.selectOutput(ref);
                message_ = r.ok() ? juce::String() : text(r.error().message);
                triggerAsyncUpdate();
            });
            m.addItem(std::move(item));
        }
        m.setLookAndFeel(&anchor.getLookAndFeel());
        m.showMenuAsync(juce::PopupMenu::Options{}.withTargetComponent(&anchor));
    }

    void rebuild() {
        outActivity_.row = nullptr;
        inActivity_.row = nullptr;
        rows_.clear();
        content_.titles.clear();
        content_.groups.clear();
        content_.separators.clear();
        content_.notes.clear();
        int y = 0;
        const auto note = [&](const juce::String& s) {
            content_.notes.push_back({{0, y, width_, px("component.chrome.rowHeight")}, s});
            y += px("component.chrome.rowHeight") + px("space.2");
        };

        if (facade_.mode() == application::Mode::library) {
            note("Open a project to assign its ports.");  // UX-CONN-08
        } else {
            section(y,
                    juce::String::fromUTF8("This project \xC2\xB7 ") +
                        text(facade_.project().meta.name),
                    [this] {
                        endpointRow(false);
                        endpointRow(true);
                    });
        }

        auto& net = facade_.networkSession();
        if (const auto allowed = net.acceptsEveryone(); allowed && !net.available()) {
            section(y, "Network (Wi-Fi or cable)", [&] { allowRow(*allowed); });
        }
        if (net.available()) {  // UX-CONN-05
            const auto state = net.state();
            section(y, "Network (Wi-Fi or cable)", [&] {
                Row::Content session;
                session.main = "Network session";
                if (!state.sessionName.empty()) {
                    session.main << juce::String::fromUTF8(" \xE2\x80\x9C")
                                 << text(state.sessionName)
                                 << juce::String::fromUTF8("\xE2\x80\x9D");
                }
                auto& r = row(std::move(session));
                if (const auto allowed = net.acceptsEveryone()) {
                    allowRow(*allowed);
                }
                auto sw = std::make_unique<Switch>(theme_, state.enabled, [this](bool on) {
                    facade_.setNetworkSessionEnabled(on);  // saved (T-087)
                });
                const int sh = px("space.8") - px("space.half");
                sw->setBounds(r.getRight() - px("space.4") - (sh * 5 / 3),
                              r.getY() + ((r.getHeight() - sh) / 2), sh * 5 / 3, sh);
                content_.addAndMakeVisible(*sw);
                rows_.push_back(std::move(sw));
                if (!state.enabled) {
                    return;
                }
                for (const auto& peer : state.peers) {
                    Row::Content c;
                    c.main = text(peer.name);
                    c.mainColour = peer.connected ? "color.text.primary" : "color.text.secondary";
                    c.dot = peer.connected ? "color.state.success" : "color.text.tertiary";
                    c.hollowDot = !peer.connected;
                    auto& pr = row(std::move(c));
                    auto b = std::make_unique<juce::TextButton>(peer.connected ? "Disconnect"
                                                                               : "Connect");
                    setLook(*b, peer.connected ? "secondary" : "tinted");
                    const int bh = px("component.chrome.inputHeight");
                    const int bw = b->getBestWidthForHeight(bh) + px("space.2");
                    b->setBounds(pr.getRight() - px("space.4") - bw,
                                 pr.getY() + ((pr.getHeight() - bh) / 2), bw, bh);
                    b->onClick = [this, name = peer.name, connected = peer.connected] {
                        auto& session = facade_.networkSession();
                        const auto res =
                            connected ? session.disconnect(name) : session.connect(name);
                        message_ = res.ok() ? juce::String() : text(res.error().message);
                        triggerAsyncUpdate();
                    };
                    content_.addAndMakeVisible(*b);
                    rows_.push_back(std::move(b));
                }
            });
        }

        section(y, "Other", [&] {
            if (juce::BluetoothMidiDevicePairingDialogue::isAvailable()) {  // UX-CONN-04
                Row::Content c;
                c.main = "Bluetooth MIDI devices";
                c.chevron = true;
                row(std::move(c), [](Row&) { juce::BluetoothMidiDevicePairingDialogue::open(); });
            }
            Row::Content c;  // UX-CONN-06
            c.main = "Ports for other apps";
            const bool open = facade_.virtualPortsOpen();
            c.status = open ? "Available" : "Unavailable";
            c.statusColour = open ? "color.state.success" : "color.state.warning";
            row(std::move(c));
        });
        note("USB devices appear in Output and Input as soon as they are plugged in.");
        if (message_.isNotEmpty()) {
            content_.notes.push_back({{0, y, width_, px("component.chrome.rowHeight")}, message_});
            y += px("component.chrome.rowHeight");
        }
        content_.setSize(width_, y);
        content_.repaint();
    }

    application::AppFacade& facade_;
    const design::ResolvedTheme& theme_;
    Content content_{theme_};
    juce::Viewport viewport_;
    std::vector<std::unique_ptr<juce::Component>> rows_;
    juce::String message_;
    Activity outActivity_, inActivity_;
    int width_ = 0;
    int groupTop_ = 0;
    int* y_ = nullptr;
    foundation::Connection conn_, netConn_;
};

}  // namespace

void showConnections(application::AppFacade& facade, const design::ResolvedTheme& theme,
                     juce::Component& anchor) {
    auto view = std::make_unique<ConnectionsView>(facade, theme);
    const auto size = view->getBounds();
    showSheet(anchor, "Connections", std::move(view), size, theme);
}

}  // namespace ms::ui_juce
