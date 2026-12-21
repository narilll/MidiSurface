#include "PresentationFixture.h"

#include "ms/presentation/monitor/MonitorModel.h"

#include <catch2/catch_test_macros.hpp>

using namespace ms;
using namespace ms::presentation;

namespace {

application::MonitorEntry entry(midi::MidiEvent::Made made, bool out = true) {
    REQUIRE(made.ok());
    application::MonitorEntry e;
    e.time = foundation::TimePoint{12'345'000'000};
    e.outgoing = out;
    e.event = made.value();
    e.endpoint = "IAC Driver Bus 1";
    e.control = "Cutoff";
    return e;
}

MonitorModel::Row row(midi::MidiEvent::Made made, bool out = true) {
    return formatMonitorEntry(entry(std::move(made), out), foundation::TimePoint{});
}

}  // namespace

TEST_CASE("monitor: the example row of MIDI_SPEC 14.3", "[unit][presentation]") {
    const auto r = row(midi::MidiEvent::controlChange({1}, 7, 100));
    CHECK(r.time == "12.345");
    CHECK(r.direction == "OUT");
    CHECK(r.endpoint == "IAC Driver Bus 1");
    CHECK(r.control == "Cutoff");
    CHECK(r.channel == "1");
    CHECK(r.type == "CC");
    CHECK(r.data == "7 = 100");
    CHECK(r.hex == "B0 07 64");
    CHECK(formatMonitorEntry(entry(midi::MidiEvent::controlChange({1}, 7, 1), false),
                             foundation::TimePoint{2'000'000'000})
              .time == "10.345");
    CHECK(row(midi::MidiEvent::controlChange({1}, 7, 1), false).direction == "IN");
}

TEST_CASE("monitor: type and data text of every MVP kind", "[unit][presentation]") {
    struct Case {
        midi::MidiEvent::Made made;
        const char* type;
        const char* data;
        const char* hex;
    };
    const std::vector<Case> cases{
        {midi::MidiEvent::noteOn({1}, 60, 100), "Note On", "C3 (60) vel 100", "90 3C 64"},
        {midi::MidiEvent::noteOff({1}, 60, 0), "Note Off", "C3 (60) vel 0", "80 3C 00"},
        {midi::MidiEvent::polyPressure({2}, 61, 50), "Poly Pressure", "C#3 (61) 50", "A1 3D 32"},
        {midi::MidiEvent::controlChange14({1}, 1, 8197), "CC14", "1/33 = 8197",
         "B0 01 40 B0 21 05"},
        {midi::MidiEvent::programChange({1}, 5), "Program", "5", "C0 05"},
        {midi::MidiEvent::channelPressure({1}, 64), "Channel Pressure", "64", "D0 40"},
        {midi::MidiEvent::pitchBend({1}, 8192), "Pitch Bend", "8192 (+0)", "E0 00 40"},
        {midi::MidiEvent::pitchBend({1}, 8000), "Pitch Bend", "8000 (-192)", "E0 40 3E"},
        {midi::MidiEvent::nrpn({1}, 1029, 9000, 14), "NRPN", "1029 = 9000",
         "B0 63 08 B0 62 05 B0 06 46 B0 26 28"},
        {midi::MidiEvent::rpn({1}, 2, 0, 14, midi::EventFlag::dataIncrement), "RPN", "2 +1",
         "B0 65 00 B0 64 02 B0 60 00"},
        {midi::MidiEvent::realtime(0xF8), "Clock", "\xE2\x80\x94", "F8"},
        {midi::MidiEvent::realtime(0xFA), "Start", "\xE2\x80\x94", "FA"},
        {midi::MidiEvent::realtime(0xFB), "Continue", "\xE2\x80\x94", "FB"},
        {midi::MidiEvent::realtime(0xFC), "Stop", "\xE2\x80\x94", "FC"},
        {midi::MidiEvent::realtime(0xFE), "Active Sensing", "\xE2\x80\x94", "FE"},
        {midi::MidiEvent::realtime(0xFF), "Reset", "\xE2\x80\x94", "FF"},
    };
    for (const auto& c : cases) {
        const auto r = row(c.made);
        INFO(c.type << " " << c.data);
        CHECK(r.type == c.type);
        CHECK(r.data == c.data);
        if (*c.hex != '\0') {
            CHECK(r.hex == c.hex);
        } else {
            CHECK_FALSE(r.hex.empty());
        }
    }
    CHECK(row(midi::MidiEvent::realtime(0xF8)).channel == "\xE2\x80\x93");
}

TEST_CASE("monitor: sysEx row shows the byte count and the first bytes", "[unit][presentation]") {
    const std::uint8_t data[] = {0x43, 0x10, 0x4C, 0x02, 0x01, 0x00, 0x64};
    const auto r = row(midi::MidiEvent::sysEx(data, 7, 7));
    CHECK(r.type == "SysEx");
    CHECK(r.data == "9 bytes F0 43 10 4C 02 01 00 64 F7");
    const auto cut = row(midi::MidiEvent::sysEx(data, 7, 20));
    CHECK(cut.data == "22 bytes F0 43 10 4C 02 01 00 64 \xE2\x80\xA6");
}

TEST_CASE("monitor: an idle facade gives no rows and pause is a flag", "[unit][presentation]") {
    testing::Fixture f;
    MonitorModel model{f.facade, f.clock};
    CHECK_FALSE(model.onFrame());
    CHECK(model.rows().empty());
    CHECK_FALSE(model.paused());
    model.setPaused(true);
    CHECK(model.paused());
    model.setFilter(MonitorModel::Filter::in);
    model.clear();
    CHECK(model.rows().empty());
}

TEST_CASE("monitor: filter, pause and clear over the facade history", "[unit][presentation]") {
    testing::Fixture f;
    auto project = testing::makeProject("demo", "Demo");
    project.pages[0].controls[0].bindings.push_back(model::Binding{
        model::BindingId{"b1"}, "value", model::Direction::inout, model::CcSpec{{}, 74}, {}});
    f.repository.projects["demo"] = project;
    REQUIRE(f.router.openVirtualPorts("MidiSurface").ok());
    REQUIRE(f.facade.openProject(model::ProjectId{"demo"}, application::Mode::performance).ok());
    MonitorModel model{f.facade, f.clock};
    // A pointer drag on the knob records OUT entries once R2-05 lands.
    control_engine::PointerEvent down;
    down.controlSize = {100, 100};
    down.position = {50, 50};
    f.facade.pointer(model::ControlId{"k0"}, down);
    down.phase = control_engine::PointerPhase::move;
    down.position = {50, 20};
    f.facade.pointer(model::ControlId{"k0"}, down);
    f.facade.frame();
    CHECK(model.onFrame());
    REQUIRE_FALSE(model.rows().empty());
    CHECK(model.rows()[0].direction == "OUT");
    const auto shown = model.rows().size();
    model.setFilter(MonitorModel::Filter::in);
    CHECK(model.rows().empty());
    model.setFilter(MonitorModel::Filter::both);
    CHECK(model.rows().size() == shown);
    model.setPaused(true);
    down.position = {50, 10};
    f.facade.pointer(model::ControlId{"k0"}, down);
    f.facade.frame();
    CHECK_FALSE(model.onFrame());
    CHECK(model.rows().size() == shown);
    model.setPaused(false);
    CHECK(model.onFrame());
    CHECK(model.rows().size() > shown);
    model.clear();
    CHECK(model.rows().empty());
    CHECK(f.facade.monitor().empty());
}

TEST_CASE("monitor: data increment and decrement rows, and a sysEx without its bytes",
          "[unit][presentation]") {
    using midi::EventFlag;
    const auto inc = row(midi::MidiEvent::nrpn({1}, 5, 0, 14, EventFlag::dataIncrement));
    CHECK(inc.type == "NRPN");
    CHECK(inc.data == "5 +1");
    const auto dec = row(midi::MidiEvent::rpn({1}, 5, 0, 14, EventFlag::dataDecrement));
    CHECK(dec.type == "RPN");
    CHECK(dec.data == "5 -1");

    const std::uint8_t data[] = {0x01};
    auto bare = midi::MidiEvent::sysEx(data, 1, 5).value();
    bare.sysex.data = nullptr;
    application::MonitorEntry e;
    e.event = bare;
    CHECK(formatMonitorEntry(e, foundation::TimePoint{}).data == "7 bytes");
}
