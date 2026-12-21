#include "Learn.h"

#include <algorithm>
#include <variant>

namespace ms::application {

std::optional<LearnCandidate> qualifyLearn(const midi::MidiEvent& e) {
    using midi::MessageKind;
    const auto channel = e.channel.number;
    const auto number = static_cast<std::uint8_t>(e.index);
    switch (e.kind) {
    case MessageKind::noteOn:
        return LearnCandidate{LearnKind::note, channel, number};
    case MessageKind::controlChange:
        return LearnCandidate{LearnKind::cc, channel, number};
    case MessageKind::programChange:
        return LearnCandidate{LearnKind::programChange, channel, number};
    case MessageKind::pitchBend:
        return LearnCandidate{LearnKind::pitchBend, channel, 0};
    case MessageKind::channelPressure:
        return LearnCandidate{LearnKind::channelPressure, channel, 0};
    case MessageKind::noteOff:
    case MessageKind::polyPressure:
    case MessageKind::controlChange14:
    case MessageKind::nrpn:
    case MessageKind::rpn:
    case MessageKind::sysEx:
    case MessageKind::realtime:
        return std::nullopt;
    }
    return std::nullopt;
}

model::Binding applyLearn(model::Binding b, const LearnCandidate& c, registry::ChannelKind source) {
    std::uint16_t resolutionMax = 127;
    bool event = false;
    switch (c.kind) {
    case LearnKind::note:
        // A keyboard source learns the channel only (DATA_MODEL.md §5.2).
        b.message = model::NoteSpec{c.channel, source == registry::ChannelKind::noteEvents
                                                   ? std::nullopt
                                                   : std::optional<std::uint8_t>{c.number}};
        break;
    case LearnKind::cc:
        b.message = model::CcSpec{c.channel, c.number};
        break;
    case LearnKind::programChange:
        if (source == registry::ChannelKind::continuous) {
            b.message = model::ProgramChangeSpec{c.channel, std::nullopt};
        } else {
            b.message = model::ProgramChangeSpec{c.channel, c.number};
            b.direction = model::Direction::out;
            event = true;
        }
        break;
    case LearnKind::pitchBend:
        b.message = model::PitchBendSpec{c.channel};
        resolutionMax = 16383;
        break;
    case LearnKind::channelPressure:
        b.message = model::ChannelPressureSpec{c.channel};
        break;
    }
    if (b.range && (event || std::max(b.range->min, b.range->max) > resolutionMax)) {
        b.range.reset();
    }
    return b;
}

std::string learnSummary(const LearnCandidate& c) {
    const auto ch = " ch " + std::to_string(c.channel);
    switch (c.kind) {
    case LearnKind::note:
        return "Note " + std::to_string(c.number) + ch;
    case LearnKind::cc:
        return "CC " + std::to_string(c.number) + ch;
    case LearnKind::programChange:
        return "Program Change " + std::to_string(c.number) + ch;
    case LearnKind::pitchBend:
        return "Pitch Bend" + ch;
    case LearnKind::channelPressure:
        return "Channel Pressure" + ch;
    }
    return {};
}

}  // namespace ms::application
