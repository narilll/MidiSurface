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

struct Slot {
    const char* name;
    std::uint32_t base;
    std::uint32_t dim;
    std::uint32_t bright;
};

// DESIGN_SYSTEM.md §5.2 (the output of §5.3, written out); onColor is color.text.onColor.
constexpr std::array<Slot, 14> kSlots{{
    {"red", 0xFF5A5F, 0x4C2A2F, 0xFF8387},
    {"orange", 0xFF8A3D, 0x4C3427, 0xFFA76E},
    {"amber", 0xFFB224, 0x4C3D22, 0xFFC55B},
    {"yellow", 0xF2DA3A, 0x4A4627, 0xF5E36B},
    {"lime", 0xA6E34A, 0x39482A, 0xBCEA77},
    {"green", 0x3DD68C, 0x224539, 0x6EE0A9},
    {"teal", 0x2BD3C0, 0x1E4444, 0x60DED0},
    {"cyan", 0x38C8F0, 0x21424F, 0x6AD6F4},
    {"blue", 0x5B9BFF, 0x283852, 0x84B4FF},
    {"indigo", 0x8B8CFF, 0x333552, 0xA8A9FF},
    {"violet", 0xB98CFF, 0x3D3552, 0xCBA9FF},
    {"magenta", 0xF06BD0, 0x492D48, 0xF490DC},
    {"white", 0xE6E8EC, 0x47494E, 0xECEEF1},
    {"gray", 0x8A909B, 0x33363C, 0xA7ACB4},
}};

}  // namespace

ResolvedTheme builtinDark() {
    std::map<std::string, Rgba, std::less<>> c{
        // §5.1 surfaces
        {"color.surface.sunken", hex(0x0A0B0D)},
        {"color.surface.base", hex(0x0E0F12)},
        {"color.surface.chrome", hex(0x14161A)},
        {"color.surface.raised", hex(0x1A1C21)},
        {"color.surface.overlay", hex(0x24272E)},
        {"color.surface.pressed", hex(0x2C3038)},
        {"color.surface.scrim", hex(0x000000, 0x8C)},
        // text
        {"color.text.primary", hex(0xECEEF2)},
        {"color.text.secondary", hex(0xA9AEB8)},
        {"color.text.tertiary", hex(0x8A909B)},
        {"color.text.disabled", hex(0x545964)},
        {"color.text.onColor", hex(0x0E0F12)},
        {"color.text.onKey", hex(0x4C515D)},
        // borders and control parts
        {"color.border.subtle", hex(0x24272E)},
        {"color.border.default", hex(0x353943)},
        {"color.border.strong", hex(0x4C515D)},
        {"color.border.control", hex(0x626875)},
        {"color.control.track", hex(0x2C3038)},
        {"color.control.tick", hex(0x353943)},
        {"color.control.keyWhite", hex(0xE6E8EC)},
        {"color.control.keyBlack", hex(0x14161A)},
        {"color.control.disabledFill", hex(0x353943)},
        // accent and states
        {"color.accent.default", hex(0x38C8F0)},
        {"color.accent.bright", hex(0x6AD6F4)},
        {"color.accent.dim", hex(0x1C3D49)},
        {"color.state.active", hex(0x38C8F0)},
        {"color.state.pressed", hex(0x2C3038)},
        {"color.state.disabled", hex(0x545964)},
        {"color.state.selected", hex(0x38C8F0)},
        {"color.state.learnArmed", hex(0xB98CFF)},
        {"color.state.learnCaptured", hex(0x3DD68C)},
        {"color.state.feedback", hex(0xECEEF2)},
        {"color.state.disconnected", hex(0x8A909B)},
        {"color.state.error", hex(0xFF5A5F)},
        {"color.state.warning", hex(0xFFB224)},
        {"color.state.success", hex(0x3DD68C)},
        // editor overlay
        {"color.editor.gridMinor", hex(0x1A1C21)},
        {"color.editor.gridMajor", hex(0x24272E)},
        {"color.editor.guide", hex(0xF06BD0)},
        {"color.editor.handleFill", hex(0xECEEF2)},
        {"color.editor.hover", hex(0x4C515D)},
        // §12.6 application chrome
        {"component.chrome.marqueeFill", hex(0x38C8F0, 0x1F)},
    };
    for (const auto& s : kSlots) {
        const std::string p = std::string{"palette."} + s.name;
        c[p + ".base"] = hex(s.base);
        c[p + ".dim"] = hex(s.dim);
        c[p + ".bright"] = hex(s.bright);
        c[p + ".onColor"] = hex(0x0E0F12);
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
        {"component.knob.capDotExtra", 4.0F},
        {"component.knob.capDotTouchedScale", 1.5F},
        {"component.fader.barMaxWidth", 40.0F},
        {"component.fader.barMarginVertical", 16.0F},
        {"component.fader.barMarginHorizontal", 26.0F},
        {"component.fader.valueRowHeight", 18.0F},
        {"component.fader.valueLineThickness", 4.0F},
        {"component.fader.valueLineThicknessTouched", 6.0F},
        {"component.fader.valueLineOverhang", 4.0F},
        {"component.button.borderWidth", 1.0F},
        {"component.button.labelInset", 8.0F},
        {"component.button.labelInvertAt", 0.5F},
        {"component.xyPad.borderWidth", 1.0F},
        {"component.xyPad.gridDivisions", 4.0F},
        {"component.xyPad.gridLineWidth", 1.0F},
        {"component.xyPad.crosshairWidth", 1.0F},
        {"component.xyPad.crosshairAlpha", 0.6F},
        {"component.xyPad.puckDiameter", 28.0F},
        {"component.xyPad.puckRingWidthTouched", 2.0F},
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
        {"component.group.borderWidth", 1.0F},
        {"component.group.titleInset", 12.0F},
        {"component.group.titleRowHeight", 24.0F},
        // §12 application chrome (pt)
        {"component.chrome.toolbarHeight", 52.0F},
        {"component.chrome.paletteWidth", 196.0F},
        {"component.chrome.paletteTile", 76.0F},
        {"component.chrome.paletteIcon", 28.0F},
        {"component.chrome.inspectorWidth", 320.0F},
        {"component.chrome.sectionHeaderHeight", 32.0F},
        {"component.chrome.rowHeight", 44.0F},
        {"component.chrome.inputHeight", 36.0F},
        {"component.chrome.tabHeight", 44.0F},
        {"component.chrome.tabMinWidth", 88.0F},
        {"component.chrome.stripHeight", 44.0F},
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
        {"type.tracking.caps", 0.06F},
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
        {"radius.sm", 4.0F},
        {"radius.md", 8.0F},
        {"radius.lg", 12.0F},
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
        {"component.chrome.panelRadius", 16.0F},
        {"component.chrome.capsuleHeight", 48.0F},
        {"component.chrome.statusDotDiameter", 10.0F},
        {"component.chrome.cardMinWidth", 240.0F},
        {"component.chrome.cardThumbHeight", 140.0F},
        {"component.chrome.sheetWidth", 640.0F},
    };
    return ResolvedTheme{std::move(c), std::move(n)};
}

}  // namespace ms::design
