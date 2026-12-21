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
        {"component.control.labelRowHeight", 18},
        {"component.control.labelRowHeightLarge", 20},
        {"component.control.feedbackTickDiameter", 4},
        {"component.control.feedbackTickInset", 4},
        {"component.control.learnOutlineWidth", 2},
        {"component.control.learnOutlineDash", 6},
        {"component.control.learnOutlineGap", 4},
        {"component.control.learnOutlineOffset", 3},
        {"component.control.learnPulseMinAlpha", 0.4F},
        {"component.control.learnBadgeHeight", 18},
        {"component.control.learnBadgePadding", 6},
        {"component.control.selectionOutlineWidth", 2},
        {"component.control.selectionOutlineOffset", 2},
        {"component.control.handleSize", 8},
        {"component.control.handleBorderWidth", 1.5F},
        {"component.control.handleRadius", 2},
        {"component.control.selectionBoxWidth", 1},
        {"component.control.hoverOutlineWidth", 1},
        {"component.control.disconnectedBadgeDiameter", 16},
        {"component.knob.sweepDegrees", 270},
        {"component.knob.arcWidthRatio", 0.08F},
        {"component.knob.bodyGap", 4},
        {"component.knob.capDotExtra", 4},
        {"component.knob.capDotTouchedScale", 1.5F},
        {"component.fader.barMaxWidth", 40},
        {"component.fader.barMarginVertical", 16},
        {"component.fader.barMarginHorizontal", 26},
        {"component.fader.valueRowHeight", 18},
        {"component.fader.valueLineThickness", 4},
        {"component.fader.valueLineThicknessTouched", 6},
        {"component.fader.valueLineOverhang", 4},
        {"component.button.borderWidth", 1},
        {"component.button.labelInset", 8},
        {"component.button.labelInvertAt", 0.5F},
        {"component.xyPad.borderWidth", 1},
        {"component.xyPad.gridDivisions", 4},
        {"component.xyPad.gridLineWidth", 1},
        {"component.xyPad.crosshairWidth", 1},
        {"component.xyPad.crosshairAlpha", 0.6F},
        {"component.xyPad.puckDiameter", 28},
        {"component.xyPad.puckRingWidthTouched", 2},
        {"component.xyPad.readoutInset", 8},
        {"component.drumPad.labelInset", 8},
        {"component.drumPad.valueInset", 8},
        {"component.drumPad.hitLevelMin", 0.4F},
        {"component.drumPad.labelInvertAt", 0.5F},
        {"component.group.borderWidth", 1},
        {"component.group.titleInset", 12},
        {"component.group.titleRowHeight", 24},
        // §12 application chrome (pt)
        {"component.chrome.toolbarHeight", 52},
        {"component.chrome.paletteWidth", 280},
        {"component.chrome.paletteTile", 76},
        {"component.chrome.inspectorWidth", 320},
        {"component.chrome.sectionHeaderHeight", 32},
        {"component.chrome.rowHeight", 44},
        {"component.chrome.inputHeight", 36},
        {"component.chrome.tabHeight", 44},
        {"component.chrome.tabMinWidth", 88},
        {"component.chrome.stripHeight", 44},
        {"component.chrome.toastMinHeight", 44},
        {"component.chrome.toastMaxWidth", 480},
        {"component.chrome.dialogWidth", 480},
        // §6 type
        {"type.size.2xs", 11},
        {"type.size.xs", 12},
        {"type.size.sm", 13},
        {"type.size.md", 15},
        {"type.size.lg", 17},
        {"type.size.xl", 22},
        {"type.size.2xl", 28},
        {"type.size.3xl", 34},
        {"type.weight.regular", 400},
        {"type.weight.medium", 500},
        {"type.weight.semibold", 600},
        {"type.tracking.caps", 0.06F},
        {"type.tracking.default", 0},
        // §7 space, shape (radius.full is half the short side: no number)
        {"space.0", 0},
        {"space.half", 2},
        {"space.1", 4},
        {"space.2", 8},
        {"space.3", 12},
        {"space.4", 16},
        {"space.6", 24},
        {"space.8", 32},
        {"space.12", 48},
        {"radius.none", 0},
        {"radius.sm", 4},
        {"radius.md", 8},
        {"radius.lg", 12},
        {"stroke.hairline", 1},
        {"stroke.regular", 1.5F},
        {"stroke.emphasis", 2},
        {"stroke.arc.min", 3},
        {"stroke.arc.max", 8},
        // §9.1 motion (ms)
        {"motion.duration.instant", 0},
        {"motion.duration.release", 120},
        {"motion.duration.triggerMin", 120},
        {"motion.duration.padDecay", 180},
        {"motion.duration.feedbackHold", 200},
        {"motion.duration.activity", 100},
        {"motion.duration.chrome", 160},
        {"motion.duration.chromeExit", 120},
        {"motion.duration.learnPulse", 1000},
        {"motion.duration.learnCaptured", 600},
        {"motion.duration.holdConfirm", 1000},
        {"motion.duration.toastInfo", 3000},
        {"motion.duration.toastWarning", 5000},
        // review debt 13: view sizes and alphas that had no token
        {"motion.duration.longPress", 500},
        {"component.chrome.endpointLabelWidth", 72},
        {"component.chrome.emptyStateWidth", 400},
        {"component.chrome.toolbarButtonMinWidth", 40},
        {"component.chrome.toolbarButtonMaxWidth", 92},
        {"component.chrome.addButtonWidth", 120},
        {"component.chrome.tabWheelScale", 200},
        {"component.chrome.fieldOutlineAlpha", 0.4F},
        {"component.chrome.dragPreviewAlpha", 0.85F},
        {"component.editor.gridDotAlpha", 0.35F},
    };
    return ResolvedTheme{std::move(c), std::move(n)};
}

}  // namespace ms::design
