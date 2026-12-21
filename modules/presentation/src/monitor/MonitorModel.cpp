#include "ms/presentation/monitor/MonitorModel.h"

#include "ms/midi/MidiEncoder.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <iterator>
#include <span>
#include <string_view>
#include <vector>

namespace ms::presentation {

namespace {

// ponytail: the model keeps this many rows; the facade's own history is the real limit.
constexpr std::size_t kMaxRows = 2000;

std::string noteName(int note) {
    static constexpr std::array<const char*, 12> kNames{"C",  "C#", "D",  "D#", "E",  "F",
                                                        "F#", "G",  "G#", "A",  "A#", "B"};
    const auto n = std::clamp(note, 0, 127);
    return std::string{kNames.at(static_cast<std::size_t>(n % 12))} + std::to_string((n / 12) - 2) +
           " (" + std::to_string(n) + ")";
}

void appendHexByte(std::string& out, std::uint8_t b) {
    constexpr std::string_view kDigits = "0123456789ABCDEF";
    out += kDigits.at(b >> 4U);
    out += kDigits.at(b & 15U);
}

std::string hex(std::span<const std::uint8_t> bytes) {
    std::string out;
    for (const auto b : bytes) {
        if (!out.empty()) {
            out += ' ';
        }
        appendHexByte(out, b);
    }
    return out;
}

// The wire bytes of the kinds the shared encoder does not do yet (V1 kinds, MIDI_SPEC §5, §6).
// ponytail: delete when MidiEncoder handles them (E-31).
std::vector<std::uint8_t> wireBytes(const midi::MidiEvent& e) {
    using midi::MessageKind;
    const auto status = [&](unsigned base) {
        return static_cast<std::uint8_t>(base | ((e.channel.number - 1U) & 0x0FU));
    };
    const auto b = [](unsigned v) { return static_cast<std::uint8_t>(v & 0x7FU); };
    const auto cc = [&](unsigned ctrl, unsigned v) {
        return std::array<std::uint8_t, 3>{status(0xB0), b(ctrl), b(v)};
    };
    std::vector<std::uint8_t> out;
    const auto add = [&](std::array<std::uint8_t, 3> m) {
        out.insert(out.end(), m.begin(), m.end());
    };
    const unsigned v = e.value;
    const unsigned i = e.index;
    switch (e.kind) {
    case MessageKind::polyPressure:
        add({status(0xA0), b(i), b(v)});
        break;
    case MessageKind::controlChange14:
        add(cc(i, v >> 7));
        add(cc(i + 32, v));
        break;
    case MessageKind::nrpn:
    case MessageKind::rpn: {
        const bool n = e.kind == MessageKind::nrpn;
        add(cc(n ? 99 : 101, i >> 7));
        add(cc(n ? 98 : 100, i));
        if ((e.flags & static_cast<std::uint8_t>(midi::EventFlag::dataIncrement)) != 0) {
            add(cc(96, 0));
        } else if ((e.flags & static_cast<std::uint8_t>(midi::EventFlag::dataDecrement)) != 0) {
            add(cc(97, 0));
        } else if (e.bits == 14) {
            add(cc(6, v >> 7));
            add(cc(38, v));
        } else {
            add(cc(6, v));
        }
        break;
    }
    case MessageKind::noteOn:
    case MessageKind::noteOff:
    case MessageKind::controlChange:
    case MessageKind::programChange:
    case MessageKind::channelPressure:
    case MessageKind::pitchBend:
    case MessageKind::realtime:
        out.push_back(static_cast<std::uint8_t>(i));
        break;
    case MessageKind::sysEx:
        break;  // the shared encoder does these
    }
    return out;
}

constexpr const char* kEmDash = "\xE2\x80\x94";
constexpr const char* kEnDash = "\xE2\x80\x93";

}  // namespace

MonitorModel::Row formatMonitorEntry(const application::MonitorEntry& entry,
                                     foundation::TimePoint origin) {
    using midi::MessageKind;
    const auto& e = entry.event;
    MonitorModel::Row row;
    std::array<char, 32> time{};
    const auto seconds = std::chrono::duration<double>(entry.time - origin).count();
    // Floating-point std::to_chars is unavailable at the macOS 12 / iOS 16 deployment target;
    // snprintf into a bounded buffer is used.
    // NOLINTNEXTLINE(cert-err33-c,cppcoreguidelines-pro-type-vararg): reason above
    std::snprintf(time.data(), time.size(), "%.3f", seconds);
    row.time = time.data();
    row.direction = entry.outgoing ? "OUT" : "IN";
    row.endpoint = entry.endpoint;
    row.control = entry.control;
    row.channel = e.channel.number == 0 ? kEnDash : std::to_string(e.channel.number);
    const auto value = static_cast<int>(e.value);
    const auto index = static_cast<int>(e.index);
    switch (e.kind) {
    case MessageKind::noteOn:
        row.type = "Note On";
        row.data = noteName(index) + " vel " + std::to_string(value);
        break;
    case MessageKind::noteOff:
        row.type = "Note Off";
        row.data = noteName(index) + " vel " + std::to_string(value);
        break;
    case MessageKind::polyPressure:
        row.type = "Poly Pressure";
        row.data = noteName(index) + " " + std::to_string(value);
        break;
    case MessageKind::controlChange:
        row.type = "CC";
        row.data = std::to_string(index) + " = " + std::to_string(value);
        break;
    case MessageKind::controlChange14:
        row.type = "CC14";
        row.data = std::to_string(index) + "/" + std::to_string(index + 32) + " = " +
                   std::to_string(value);
        break;
    case MessageKind::programChange:
        row.type = "Program";
        row.data = std::to_string(index);
        break;
    case MessageKind::channelPressure:
        row.type = "Channel Pressure";
        row.data = std::to_string(value);
        break;
    case MessageKind::pitchBend: {
        row.type = "Pitch Bend";
        const auto offset = value - 8192;
        row.data =
            std::to_string(value) + " (" + (offset >= 0 ? "+" : "") + std::to_string(offset) + ")";
        break;
    }
    case MessageKind::nrpn:
    case MessageKind::rpn:
        row.type = e.kind == MessageKind::nrpn ? "NRPN" : "RPN";
        if ((e.flags & static_cast<std::uint8_t>(midi::EventFlag::dataIncrement)) != 0) {
            row.data = std::to_string(index) + " +1";
        } else if ((e.flags & static_cast<std::uint8_t>(midi::EventFlag::dataDecrement)) != 0) {
            row.data = std::to_string(index) + " -1";
        } else {
            row.data = std::to_string(index) + " = " + std::to_string(value);
        }
        break;
    case MessageKind::sysEx: {
        row.type = "SysEx";
        // The monitor entry carries no payload view (MIDI_SPEC §14.1): only a size is known.
        if (e.sysex.data != nullptr) {
            std::string bytes = "F0";
            for (const auto b : std::span{e.sysex.data, e.sysex.size}) {
                bytes += ' ';
                appendHexByte(bytes, b);
            }
            if (e.sysex.totalSize > e.sysex.size) {
                bytes += " \xE2\x80\xA6";
            } else {
                bytes += " F7";
            }
            row.data = std::to_string(e.sysex.totalSize + 2) + " bytes " + bytes;
            row.hex = bytes;
        } else if (e.sysex.totalSize > 0) {
            row.data = std::to_string(e.sysex.totalSize + 2) + " bytes";
        }
        return row;
    }
    case MessageKind::realtime:
        switch (index) {
        case 0xF8:
            row.type = "Clock";
            break;
        case 0xFA:
            row.type = "Start";
            break;
        case 0xFB:
            row.type = "Continue";
            break;
        case 0xFC:
            row.type = "Stop";
            break;
        case 0xFE:
            row.type = "Active Sensing";
            break;
        default:
            row.type = "Reset";
            break;
        }
        row.data = kEmDash;
        break;
    }
    if (const auto bytes = midi::MidiEncoder{}.encode(e); bytes.ok()) {
        row.hex = hex(bytes.value().bytes());
    } else {
        row.hex = hex(wireBytes(e));
    }
    return row;
}

struct MonitorModel::Impl {
    Impl(application::AppFacade& f, const foundation::Clock& c)
        : facade(f), clock(c), origin(c.now()) {}

    application::AppFacade& facade;
    const foundation::Clock& clock;
    foundation::TimePoint origin;
    Filter filter = Filter::both;
    bool paused = false;
    std::uint64_t seen = 0;  // facade.monitorCount() taken so far
    std::vector<Row> all;
    std::vector<Row> shown;

    [[nodiscard]] bool passes(const Row& row) const {
        return filter == Filter::both || row.direction == (filter == Filter::in ? "IN" : "OUT");
    }
    void rebuild() {
        shown.clear();
        std::copy_if(all.begin(), all.end(), std::back_inserter(shown),
                     [&](const Row& r) { return passes(r); });
    }
};

MonitorModel::MonitorModel(application::AppFacade& facade, const foundation::Clock& clock)
    : impl_(std::make_unique<Impl>(facade, clock)) {}

MonitorModel::~MonitorModel() = default;

void MonitorModel::setFilter(Filter filter) {
    impl_->filter = filter;
    impl_->rebuild();
}

void MonitorModel::setPaused(bool on) { impl_->paused = on; }

bool MonitorModel::paused() const { return impl_->paused; }

void MonitorModel::clear() {
    auto& s = *impl_;
    s.facade.clearMonitor();
    s.all.clear();
    s.shown.clear();
    s.seen = s.facade.monitorCount();
}

bool MonitorModel::onFrame() {
    auto& s = *impl_;
    if (s.paused) {
        return false;  // recording goes on in the facade; the rows are taken on resume
    }
    const auto count = s.facade.monitorCount();
    if (count < s.seen) {
        s.seen = 0;  // the facade's counter was reset
    }
    const auto& history = s.facade.monitor();
    const auto fresh = std::min<std::uint64_t>(count - s.seen, history.size());
    s.seen = count;
    if (fresh == 0) {
        return false;
    }
    for (auto it = history.end() - static_cast<std::ptrdiff_t>(fresh); it != history.end(); ++it) {
        s.all.push_back(formatMonitorEntry(*it, s.origin));
    }
    if (s.all.size() > kMaxRows) {
        s.all.erase(s.all.begin(), s.all.end() - static_cast<std::ptrdiff_t>(kMaxRows));
    }
    s.rebuild();
    return true;
}

const std::vector<MonitorModel::Row>& MonitorModel::rows() const { return impl_->shown; }

}  // namespace ms::presentation
