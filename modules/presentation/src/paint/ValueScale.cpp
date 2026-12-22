#include "ms/presentation/paint/ValueScale.h"

#include "ms/controls/NoteGeometry.h"
#include "ms/controls/StepLabels.h"
#include "ms/presentation/paint/LiveVolumeCurve.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <variant>

namespace ms::presentation {

namespace {

constexpr int kMaxCc = 127;
constexpr double kSendTop = 0.85;  // a send's top end is the volume curve's 0 dB point

std::string fixed(double value, int decimals) {
    std::array<char, 32> buf{};
    // NOLINTNEXTLINE(cert-err33-c,cppcoreguidelines-pro-type-vararg): as formatValue
    std::snprintf(buf.data(), buf.size(), "%.*f", decimals, value);
    return buf.data();
}

std::string dbText(double db) {
    if (std::isinf(db)) {
        return "-inf dB";
    }
    const double rounded = std::round(db * 10.0) / 10.0;
    return (rounded > 0 ? "+" : "") + fixed(rounded == 0.0 ? 0.0 : rounded, 1) + " dB";
}

double sendDb(int v) {
    const double x = static_cast<double>(v) / kMaxCc * kSendTop;
    if (v == 0) {
        return -std::numeric_limits<double>::infinity();
    }
    if (x >= 0.4) {
        return (x - kSendTop) * 40.0;
    }
    // ponytail: the send curve is assumed to be the volume curve at x = v/127 * 0.85, unverified;
    // the owner checks CC 127 and CC 64 on a Live send (FAST_TRACK.md debts).
    const double at = x * kMaxCc;
    const auto i = static_cast<std::size_t>(std::max(1.0, std::floor(at)));
    const double t = std::clamp(at - static_cast<double>(i), 0.0, 1.0);
    const auto lo = static_cast<double>(kLiveVolumeDb[i]);
    return lo + (t * (static_cast<double>(kLiveVolumeDb[i + 1]) - lo));
}

std::string panText(int v) {
    // ponytail: p = 2v/127 - 1 and "C" for 63 and 64 are inferred; the owner checks CC 63/64/0/127
    // on a Live pan (FAST_TRACK.md debts).
    const double p = (2.0 * v / kMaxCc) - 1.0;
    const long n = std::lround(std::abs(p) * 50.0);
    return n == 0 ? "C" : std::to_string(n) + (p < 0 ? "L" : "R");
}

// 440 Hz, 2.5 kHz, 2 kHz: `big` from 1000 units, one decimal with a trailing ".0" dropped.
std::string scaled1000(double value, std::string_view small, std::string_view big) {
    if (std::round(value) < 1000) {
        return fixed(std::round(value), 0) + " " + std::string{small};
    }
    auto k = fixed(std::round(value / 100.0) / 10.0, 1);
    if (k.ends_with(".0")) {
        k.resize(k.size() - 2);
    }
    return k + " " + std::string{big};
}

std::string logText(double position, double lo, double hi, std::string_view small,
                    std::string_view big) {
    const double f = lo * std::pow(hi / lo, std::clamp(position, 0.0, 1.0));
    return scaled1000(f, small, big);
}

}  // namespace

int sentValue(const model::Control& control, double position) {
    double p = std::clamp(position, 0.0, 1.0);
    if (const auto* inv = control.props.find("invert"); inv != nullptr) {
        if (const auto* on = std::get_if<bool>(inv); on != nullptr && *on) {
            p = 1.0 - p;  // the engine sends toRaw(1 - p) for an inverted control
        }
    }
    for (const auto& b : control.bindings) {
        if (b.source != "value" || b.direction == model::Direction::in) {
            continue;  // an in-only binding sends nothing
        }
        const bool sevenBit = std::holds_alternative<model::CcSpec>(b.message) ||
                              std::holds_alternative<model::ChannelPressureSpec>(b.message) ||
                              std::holds_alternative<model::NoteSpec>(b.message) ||
                              std::holds_alternative<model::ProgramChangeSpec>(b.message);
        if (sevenBit && b.range) {
            const double lo = b.range->min;
            const double hi = b.range->max;
            return static_cast<int>(std::lround(lo + (p * (hi - lo))));
        }
        break;
    }
    return static_cast<int>(std::lround(p * kMaxCc));
}

std::string scaledText(std::string_view scale, const model::Control& control, double position,
                       double displayMin, double displayMax, std::string_view stepLabels) {
    const double p = std::clamp(position, 0.0, 1.0);
    const int v = std::clamp(sentValue(control, p), 0, kMaxCc);
    if (scale == "percent") {
        return fixed(std::round(p * 100.0), 0) + " %";
    }
    if (scale == "liveVolume") {
        return dbText(static_cast<double>(kLiveVolumeDb[static_cast<std::size_t>(v)]));
    }
    if (scale == "liveSend") {
        return dbText(sendDb(v));
    }
    if (scale == "pan") {
        return panText(v);
    }
    if (scale == "hz") {
        const bool ok = displayMin > 0 && displayMax > 0;
        return logText(p, ok ? displayMin : 20.0, ok ? displayMax : 20000.0, "Hz", "kHz");
    }
    if (scale == "ms") {
        const bool ok = displayMin > 0 && displayMax > 0;
        return logText(p, ok ? displayMin : 1.0, ok ? displayMax : 10000.0, "ms", "s");
    }
    if (scale == "semitones") {
        const long st = std::lround(displayMin + (p * (displayMax - displayMin)));
        return (st > 0 ? "+" : "") + std::to_string(st) + " st";
    }
    if (scale == "note") {
        return controls::noteName(v);
    }
    if (scale == "steps") {
        const auto labels = controls::parseStepLabels(stepLabels);
        if (labels.size() >= 2) {
            const auto i = std::lround(p * static_cast<double>(labels.size() - 1));
            return labels[static_cast<std::size_t>(i)];
        }
    }
    return {};
}

}  // namespace ms::presentation
