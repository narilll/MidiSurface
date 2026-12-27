#include "ms/design/Theme.h"

#include <array>
#include <cstdint>
#include <string>
#include <utility>

namespace ms::design {

namespace {

constexpr Rgba hex(std::uint32_t rgb, std::uint8_t a = 255) {
    return Rgba{static_cast<std::uint8_t>(rgb >> 16), static_cast<std::uint8_t>(rgb >> 8),
                static_cast<std::uint8_t>(rgb), a};
}

constexpr std::uint32_t kRaised = 0x1C1C1A;   // color.surface.raised
constexpr std::uint32_t kOnColor = 0x121211;  // color.text.onColor

// DESIGN_SYSTEM.md §5.3: a·t + b·(1 − t) per 8-bit channel, rounded half away from zero.
constexpr std::uint32_t mix(std::uint32_t a, std::uint32_t b, int tPercent) {
    std::uint32_t out = 0;
    for (const int shift : {16, 8, 0}) {
        const int x = static_cast<int>((a >> shift) & 0xFFU);
        const int y = static_cast<int>((b >> shift) & 0xFFU);
        const int ch = ((x * tPercent) + (y * (100 - tPercent)) + 50) / 100;
        out |= static_cast<std::uint32_t>(ch) << shift;
    }
    return out;
}

struct Slot {
    const char* name;
    std::uint32_t base;
};

// DESIGN_SYSTEM.md §5.2 bases (Night Desk retuned red, yellow, blue, white); dim and bright are
// derived by §5.3, onColor is color.text.onColor.
constexpr std::array<Slot, 14> kSlots{{
    {"red", 0xF55555},
    {"orange", 0xFF8A3D},
    {"amber", 0xFFB224},
    {"yellow", 0xF2C230},
    {"lime", 0xA6E34A},
    {"green", 0x3DD68C},
    {"teal", 0x2BD3C0},
    {"cyan", 0x38C8F0},
    {"blue", 0x5AB4FF},
    {"indigo", 0x8B8CFF},
    {"violet", 0xB98CFF},
    {"magenta", 0xF06BD0},
    {"white", 0xE6E2D6},
    {"gray", 0x8A909B},
}};

}  // namespace

ResolvedTheme builtinDark() {
    std::map<std::string, Rgba, std::less<>> c{
        // §5.1 surfaces
        {"color.surface.sunken", hex(0x0A0A09)},
        {"color.surface.base", hex(0x121211)},
        {"color.surface.chrome", hex(0x161615)},
        {"color.surface.raised", hex(kRaised)},
        {"color.surface.overlay", hex(0x252522)},
        {"color.surface.pressed", hex(0x2E2D29)},
        {"color.surface.scrim", hex(0x000000, 0x8C)},
        // text
        {"color.text.primary", hex(0xECE8DC)},
        {"color.text.secondary", hex(0xABA699)},
        {"color.text.tertiary", hex(0x938E83)},
        {"color.text.disabled", hex(0x57544D)},
        {"color.text.onColor", hex(kOnColor)},
        {"color.text.onKey", hex(0x5A564D)},
        // borders and control parts
        {"color.border.subtle", hex(0x262624)},
        {"color.border.default", hex(0x36352F)},
        {"color.border.strong", hex(0x4A4842)},
        {"color.border.control", hex(0x6E6A61)},
        {"color.control.track", hex(0x2A2A27)},
        {"color.control.tick", hex(0x4A4842)},
        {"color.control.cap", hex(0x2E2D29)},
        {"color.control.keyWhite", hex(0xE6E2D6)},
        {"color.control.keyBlack", hex(0x161615)},
        {"color.control.disabledFill", hex(0x36352F)},
        // accent and states
        {"color.accent.default", hex(0xECE8DC)},
        {"color.accent.bright", hex(0xFFFFFF)},
        {"color.accent.dim", hex(0x2E2D29)},
        {"color.state.active", hex(0xECE8DC)},
        {"color.state.pressed", hex(0x2E2D29)},
        {"color.state.disabled", hex(0x57544D)},
        {"color.state.selected", hex(0xECE8DC)},
        {"color.state.learnArmed", hex(0xB98CFF)},
        {"color.state.learnCaptured", hex(0x3DD68C)},
        {"color.state.feedback", hex(0xECE8DC)},
        {"color.state.disconnected", hex(0x938E83)},
        {"color.state.error", hex(0xF55555)},
        {"color.state.warning", hex(0xFFB224)},
        {"color.state.success", hex(0x3DD68C)},
        // editor overlay
        {"color.editor.gridMinor", hex(0x1C1C1A)},
        {"color.editor.gridMajor", hex(0x252522)},
        {"color.editor.guide", hex(0xF06BD0)},
        {"color.editor.handleFill", hex(0xECE8DC)},
        {"color.editor.hover", hex(0x4A4842)},
        // §12.6 application chrome
        {"component.chrome.marqueeFill", hex(0xECE8DC, 0x1F)},
    };
    for (const auto& s : kSlots) {
        const std::string p = std::string{"palette."} + s.name;
        c[p + ".base"] = hex(s.base);
        c[p + ".dim"] = hex(mix(s.base, kRaised, 22));
        c[p + ".bright"] = hex(mix(s.base, 0xFFFFFF, 75));
        c[p + ".onColor"] = hex(kOnColor);
    }

    std::map<std::string, float, std::less<>> n{
        // §3.5 component tokens (MVP rows)
        {"component.control.labelRowHeight", 18.0F},
        {"component.control.labelRowHeightLarge", 20.0F},
        {"component.control.feedbackTickDiameter", 4.0F},
        {"component.control.feedbackTickInset", 4.0F},
        {"component.control.learnOutlineWidth", 2.0F},
        {"component.control.learnOutlineDash", 6.0F},
        {"component.control.learnOutlineGap", 4.0F},
        {"component.control.learnOutlineOffset", 3.0F},
        {"component.control.learnPulseMinAlpha", 0.4F},
        {"component.control.learnBadgeHeight", 18.0F},
        {"component.control.learnBadgePadding", 6.0F},
        {"component.control.selectionOutlineWidth", 2.0F},
        {"component.control.selectionOutlineOffset", 2.0F},
        {"component.control.handleSize", 8.0F},
        {"component.control.handleBorderWidth", 1.5F},
        {"component.control.handleRadius", 2.0F},
        {"component.control.selectionBoxWidth", 1.0F},
        {"component.control.hoverOutlineWidth", 1.0F},
        {"component.control.disconnectedBadgeDiameter", 16.0F},
        {"component.knob.sweepDegrees", 270.0F},
        {"component.knob.arcWidthRatio", 0.08F},
        {"component.knob.bodyGap", 4.0F},
        {"component.knob.pointerWidth", 3.0F},
        {"component.knob.pointerInnerRatio", 0.35F},
        {"component.knob.pointerOuterRatio", 0.9F},
        {"component.knob.detentWidth", 2.0F},
        {"component.knob.valueRowHeight", 16.0F},
        {"component.fader.valueRowHeight", 18.0F},
        {"component.fader.capTrackWidth", 8.0F},
        {"component.fader.capWidth", 40.0F},
        {"component.fader.capHeight", 20.0F},
        {"component.fader.capBorderWidth", 1.0F},
        {"component.fader.capLineThickness", 2.0F},
        {"component.fader.capLineInset", 4.0F},
        {"component.fader.capFillWidth", 8.0F},
        {"component.fader.tickCount", 5.0F},
        {"component.fader.tickLength", 6.0F},
        {"component.fader.tickGap", 8.0F},
        {"component.button.borderWidth", 1.0F},
        {"component.button.labelInset", 8.0F},
        {"component.button.labelInvertAt", 0.5F},
        {"component.button.lampHeight", 4.0F},
        {"component.button.lampInset", 6.0F},
        {"component.button.heldRingWidth", 2.0F},
        {"component.button.heldRingOffset", 2.0F},
        {"component.xyPad.borderWidth", 1.0F},
        {"component.xyPad.gridDivisions", 4.0F},
        {"component.xyPad.gridDot", 2.0F},
        {"component.xyPad.crosshairWidth", 1.0F},
        {"component.xyPad.crosshairAlpha", 0.6F},
        {"component.xyPad.puckDiameter", 28.0F},
        {"component.xyPad.puckRingWidth", 2.0F},
        {"component.xyPad.puckCoreDiameter", 10.0F},
        {"component.xyPad.readoutInset", 8.0F},
        {"component.drumPad.labelInset", 8.0F},
        {"component.drumPad.valueInset", 8.0F},
        {"component.drumPad.hitLevelMin", 0.4F},
        {"component.drumPad.labelInvertAt", 0.5F},
        {"component.keyboard.keyGap", 1.0F},
        {"component.keyboard.pressedBarHeight", 4.0F},
        {"component.keyboard.pressedBarInset", 4.0F},
        {"component.padGrid.gap", 4.0F},
        {"component.padGrid.labelInset", 6.0F},
        {"component.sceneMorph.trackHeight", 8.0F},
        {"component.sceneMorph.thumbWidth", 20.0F},
        {"component.sceneMorph.thumbHeight", 32.0F},
        {"component.sceneMorph.tagInset", 4.0F},
        {"component.group.borderWidth", 1.0F},
        {"component.group.titleInset", 12.0F},
        {"component.group.titleRowHeight", 24.0F},
        {"component.group.ruleWidth", 1.0F},
        {"component.group.ruleGap", 8.0F},
        // §12 application chrome (pt)
        {"component.chrome.toolbarHeight", 52.0F},
        {"component.chrome.paletteWidth", 212.0F},
        {"component.chrome.paletteTile", 64.0F},
        {"component.chrome.paletteIcon", 24.0F},
        {"component.chrome.inspectorWidth", 300.0F},
        {"component.chrome.sectionHeaderHeight", 32.0F},
        {"component.chrome.rowHeight", 44.0F},
        {"component.chrome.inputHeight", 36.0F},
        {"component.chrome.tabHeight", 44.0F},
        {"component.chrome.tabMinWidth", 88.0F},
        {"component.chrome.stripHeight", 56.0F},
        {"component.chrome.stripTabMinWidth", 100.0F},
        {"component.chrome.stripControlHeight", 40.0F},
        {"component.chrome.tabBarHeight", 3.0F},
        {"component.chrome.scribbleWidth", 220.0F},
        {"component.chrome.holdIcon", 18.0F},
        {"component.library.rowHeight", 164.0F},
        {"component.library.thumbWidth", 224.0F},
        {"component.library.thumbHeight", 132.0F},
        {"component.library.playWidth", 168.0F},
        {"component.library.buttonHeight", 64.0F},
        {"component.chrome.toastMinHeight", 44.0F},
        {"component.chrome.toastMaxWidth", 480.0F},
        {"component.chrome.dialogWidth", 480.0F},
        // §6 type
        {"type.size.2xs", 11.0F},
        {"type.size.xs", 12.0F},
        {"type.size.sm", 13.0F},
        {"type.size.md", 15.0F},
        {"type.size.lg", 17.0F},
        {"type.size.xl", 22.0F},
        {"type.size.2xl", 28.0F},
        {"type.size.3xl", 34.0F},
        {"type.weight.regular", 400.0F},
        {"type.weight.medium", 500.0F},
        {"type.weight.semibold", 600.0F},
        {"type.tracking.caps", 0.08F},
        {"type.tracking.default", 0.0F},
        // §7 space, shape (radius.full is half the short side: no number)
        {"space.0", 0.0F},
        {"space.half", 2.0F},
        {"space.1", 4.0F},
        {"space.2", 8.0F},
        {"space.3", 12.0F},
        {"space.4", 16.0F},
        {"space.6", 24.0F},
        {"space.8", 32.0F},
        {"space.12", 48.0F},
        {"radius.none", 0.0F},
        {"radius.sm", 2.0F},
        {"radius.md", 3.0F},
        {"radius.lg", 6.0F},
        {"stroke.hairline", 1.0F},
        {"stroke.regular", 1.5F},
        {"stroke.emphasis", 2.0F},
        {"stroke.arc.min", 3.0F},
        {"stroke.arc.max", 8.0F},
        // §9.1 motion (ms)
        {"motion.duration.instant", 0.0F},
        {"motion.duration.release", 120.0F},
        {"motion.duration.triggerMin", 120.0F},
        {"motion.duration.padDecay", 180.0F},
        {"motion.duration.feedbackHold", 200.0F},
        {"motion.duration.activity", 100.0F},
        {"motion.duration.chrome", 160.0F},
        {"motion.duration.chromeExit", 120.0F},
        {"motion.duration.learnPulse", 1000.0F},
        {"motion.duration.learnCaptured", 600.0F},
        {"motion.duration.holdConfirm", 1000.0F},
        {"motion.duration.toastInfo", 3000.0F},
        {"motion.duration.toastWarning", 5000.0F},
        {"motion.duration.scribbleHold", 1500.0F},
        // review debt 13: view sizes and alphas that had no token
        {"motion.duration.longPress", 500.0F},
        {"component.chrome.endpointLabelWidth", 72.0F},
        {"component.chrome.emptyStateWidth", 400.0F},
        {"component.chrome.toolbarButtonMinWidth", 40.0F},
        {"component.chrome.toolbarButtonMaxWidth", 92.0F},
        {"component.chrome.addButtonWidth", 120.0F},
        {"component.chrome.tabWheelScale", 200.0F},
        {"component.chrome.fieldOutlineAlpha", 0.4F},
        {"component.chrome.dragPreviewAlpha", 0.85F},
        {"component.editor.gridDotAlpha", 0.35F},
        // §12.0 screen layout: safe zones, floating panels, capsules, library cards (pt)
        {"component.chrome.safeTopMin", 24.0F},
        {"component.chrome.safeBottomMin", 24.0F},
        {"component.chrome.barLeading", 96.0F},
        {"component.chrome.barTrailing", 32.0F},
        {"component.chrome.cornerZone", 72.0F},
        {"component.chrome.panelInset", 16.0F},
        {"component.chrome.panelRadius", 6.0F},
        {"component.chrome.capsuleHeight", 48.0F},
        {"component.chrome.statusDotDiameter", 10.0F},
        {"component.chrome.playIconRadius", 1.5F},
        {"component.chrome.cardMinWidth", 240.0F},
        {"component.chrome.cardThumbHeight", 140.0F},
        {"component.chrome.sheetWidth", 640.0F},
    };
    return ResolvedTheme{std::move(c), std::move(n)};
}

}  // namespace ms::design
