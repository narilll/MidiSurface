#include "ms/controls/BuiltinControls.h"
#include "ms/controls/NoteGeometry.h"
#include "ms/presentation/paint/Painters.h"
#include "ms/presentation/paint/Scene.h"
#include "ms/presentation/paint/ValueScale.h"

#include <catch2/catch_test_macros.hpp>

using namespace ms;
using namespace ms::presentation;

namespace {

struct Types {
    registry::ControlTypeRegistry types;
    control_engine::BehaviorRegistry behaviors;
    Types() { controls::registerBuiltinControls(types, behaviors); }
};

// The text of a knob (or fader) of `props` at `position`, with an optional CC binding range.
std::string text(std::vector<std::pair<std::string, model::PropertyValue>> props, double position,
                 std::optional<model::RawRange> range = std::nullopt, const char* type = "knob") {
    static const Types t;
    model::Control c;
    c.type = type;
    c.props.entries = std::move(props);
    c.bindings.push_back(
        {model::BindingId{"b"}, "value", model::Direction::out, model::CcSpec{{}, 7}, range});
    const auto p = static_cast<float>(position);
    return valueText(*t.types.find(type), c, {p, 0});
}

std::string textB(std::vector<std::pair<std::string, model::PropertyValue>> props, double position,
                  model::Direction dir, std::optional<model::RawRange> range,
                  model::BindingTarget msg = model::CcSpec{{}, 7}) {
    static const Types t;
    model::Control c;
    c.type = "fader";
    c.props.entries = std::move(props);
    c.bindings.push_back({model::BindingId{"b"}, "value", dir, msg, range});
    const auto p = static_cast<float>(position);
    return valueText(*t.types.find("fader"), c, {p, 0});
}

model::PropertyValue s(const char* v) { return std::string{v}; }

// The position that sends CC `v` over 0-127.
double at(int v) { return v / 127.0; }

}  // namespace

TEST_CASE("scale: Live volume reads the table by the sent value", "[unit][presentation]") {
    const auto vol = [](int v) { return text({{"scale", s("liveVolume")}}, at(v)); };
    CHECK(vol(0) == "-inf dB");
    CHECK(vol(64) == "-13.8 dB");
    CHECK(vol(107) == "-0.3 dB");
    CHECK(vol(108) == "0.0 dB");  // +0.02 rounds to zero without a sign
    CHECK(vol(127) == "+6.0 dB");
    // a narrowed binding range: position 1 sends 108
    CHECK(text({{"scale", s("liveVolume")}}, 1.0, model::RawRange{0, 108}, "fader") == "0.0 dB");
}

TEST_CASE("scale: Live send is the volume curve at 0.85 of the way", "[unit][presentation]") {
    const auto send = [](int v) { return text({{"scale", s("liveSend")}}, at(v)); };
    CHECK(send(127) == "0.0 dB");
    CHECK(send(0) == "-inf dB");
    CHECK(send(64) == "-16.9 dB");  // x = 0.428 >= 0.4: (0.428 - 0.85) * 40
}

TEST_CASE("scale: pan, percent, semitones and note", "[unit][presentation]") {
    const auto pan = [](int v) { return text({{"scale", s("pan")}}, at(v)); };
    CHECK(pan(0) == "50L");
    CHECK(pan(63) == "C");
    CHECK(pan(64) == "C");
    CHECK(pan(127) == "50R");
    CHECK(text({{"scale", s("percent")}}, 0.5) == "50 %");
    CHECK(text({{"scale", s("semitones")}, {"displayMin", -24.0}, {"displayMax", 24.0}}, 0.75) ==
          "+12 st");
    CHECK(text({{"scale", s("semitones")}, {"displayMin", -24.0}, {"displayMax", 24.0}}, 0.5) ==
          "0 st");
    CHECK(text({{"scale", s("note")}}, at(60)) == controls::noteName(60));
}

TEST_CASE("scale: logarithmic Hz and time", "[unit][presentation]") {
    const std::vector<std::pair<std::string, model::PropertyValue>> hz{
        {"scale", s("hz")}, {"displayMin", 20.0}, {"displayMax", 20000.0}};
    CHECK(text(hz, 0.5) == "632 Hz");
    CHECK(text(hz, 1.0) == "20 kHz");
    CHECK(text({{"scale", s("hz")}, {"displayMin", 20.0}, {"displayMax", 3000.0}}, 1.0) == "3 kHz");
    CHECK(text({{"scale", s("hz")}, {"displayMin", 100.0}, {"displayMax", 2600.0}}, 1.0) ==
          "2.6 kHz");
    CHECK(text({{"scale", s("ms")}, {"displayMin", 1.0}, {"displayMax", 10000.0}}, 1.0) == "10 s");
    CHECK(text({{"scale", s("ms")}, {"displayMin", 1.0}, {"displayMax", 10000.0}}, 0.5) ==
          "100 ms");
    // a bound that is not positive falls back to 20 Hz .. 20 kHz
    CHECK(text({{"scale", s("hz")}}, 1.0) == "20 kHz");
}

TEST_CASE("scale: steps show the label of the nearest step", "[unit][presentation]") {
    const std::vector<std::pair<std::string, model::PropertyValue>> steps{
        {"scale", s("steps")}, {"stepLabels", s(" Off, Low ,,Mid, High ")}};
    CHECK(text(steps, 0.0) == "Off");
    CHECK(text(steps, 0.3) == "Low");
    CHECK(text(steps, 0.7) == "Mid");
    CHECK(text(steps, 1.0) == "High");
    // fewer than two labels: behaves as custom
    CHECK(text({{"scale", s("steps")}, {"stepLabels", s("Only")}, {"unit", s("x")}}, 1.0) ==
          "127 x");
}

TEST_CASE("scale: custom and an absent key keep the display range", "[unit][presentation]") {
    CHECK(text({{"scale", s("custom")}, {"unit", s("dB")}}, 1.0) == "127 dB");
    CHECK(text({}, 1.0) == "127");
}

TEST_CASE("scale: a narrow control drops the unit instead of an ellipsis", "[unit][presentation]") {
    CHECK(fitValue("-inf dB", 50, 14) == "-inf");
    CHECK(fitValue("-13.8 dB", 50, 14) == "-13.8");
    CHECK(fitValue("2.5 kHz", 30, 14) == "2.5k");
    CHECK(fitValue("-inf dB", 200, 14) == "-inf dB");  // fits: unchanged
}

TEST_CASE("scale: the readout follows what is sent: invert, in-only bindings, program change",
          "[unit][presentation]") {
    CHECK(textB({{"scale", s("liveVolume")}, {"invert", true}}, 1.0, model::Direction::out,
                std::nullopt) == "-inf dB");  // the top of an inverted fader sends CC 0
    CHECK(textB({{"scale", s("liveVolume")}, {"invert", true}}, 0.0, model::Direction::out,
                std::nullopt) == "+6.0 dB");
    // an in-only binding sends nothing: its range is ignored
    CHECK(textB({{"scale", s("liveVolume")}}, 1.0, model::Direction::in, model::RawRange{0, 108}) ==
          "+6.0 dB");
    CHECK(textB({{"scale", s("liveVolume")}}, 1.0, model::Direction::out, model::RawRange{0, 108},
                model::ProgramChangeSpec{}) == "0.0 dB");
}
