#include "ms/mapping/CompiledSurface.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace ms;
using namespace ms::mapping;
using Catch::Approx;

TEST_CASE("mapping: forward vectors VAL-01..06,13", "[unit][mapping]") {
    const RangeMapping full{0, 127};
    CHECK(full.toRaw(0) == 0);
    CHECK(full.toRaw(1) == 127);
    CHECK(full.toRaw(0.5) == 64);
    CHECK(full.toRaw(0.25) == 32);
    CHECK(full.toRaw(0.75) == 95);
    const RangeMapping rev{127, 0};
    CHECK(rev.toRaw(0) == 127);
    CHECK(rev.toRaw(0.5) == 64);
    CHECK(rev.toRaw(1) == 0);
    CHECK(RangeMapping{20, 100}.toRaw(0.5) == 60);
    const RangeMapping pb{0, 16383};
    CHECK(pb.toRaw(0.5) == 8192);
    CHECK(pb.toRaw(1) == 16383);
    CHECK(RangeMapping{0, 1}.toRaw(0.2) == 0);
    CHECK(RangeMapping{9, 9}.toRaw(0.7) == 9);
}

TEST_CASE("mapping: inverse vectors VAL-14..17,19", "[unit][mapping]") {
    CHECK(RangeMapping{0, 127}.toNormalised(64) == Approx(0.503937).margin(1e-6));
    CHECK(RangeMapping{127, 0}.toNormalised(64) == Approx(0.496063).margin(1e-6));
    CHECK(RangeMapping{20, 100}.toNormalised(10) == 0);
    CHECK(RangeMapping{0, 16383}.toNormalised(8192) == Approx(0.500031).margin(1e-6));
    CHECK(RangeMapping{0, 100}.toNormalised(127) == 1);
    CHECK(RangeMapping{0, 100}.toNormalised(50) == Approx(0.5));
    CHECK(RangeMapping{5, 5}.toNormalised(5) == 1);
    CHECK(RangeMapping{5, 5}.toNormalised(6) == 0);
}

TEST_CASE("mapping: note velocity", "[unit][mapping]") {
    CHECK(RangeMapping{0, 100}.noteVelocity(1) == 100);
    CHECK(RangeMapping{0, 127}.noteVelocity(0.001) == 1);  // never 0 for a note on
    CHECK(RangeMapping{127, 0}.noteVelocity(1) == 1);
}

TEST_CASE("mapping: round trip property", "[unit][mapping]") {
    const RangeMapping ranges[] = {{0, 127}, {127, 0}, {0, 16383}, {16383, 0}, {5, 9}};
    for (const auto& r : ranges) {
        const auto lo = std::min(r.min, r.max);
        const auto hi = std::max(r.min, r.max);
        for (std::uint32_t raw = lo; raw <= hi; ++raw) {
            const auto v = r.toNormalised(static_cast<std::uint16_t>(raw));
            REQUIRE(r.toRaw(v) == raw);
        }
    }
}

namespace {

registry::PropertyDescriptor prop(const char* key, registry::PropertyType t,
                                  model::PropertyValue def) {
    registry::PropertyDescriptor d;
    d.key = key;
    d.type = t;
    d.defaultValue = std::move(def);
    return d;
}

registry::ControlTypeRegistry makeTypes() {
    registry::ControlTypeRegistry t;
    registry::ControlTypeDefinition knob;
    knob.id = "knob";
    knob.channels = {{"value", registry::ChannelKind::continuous}};
    knob.properties = {prop("invert", registry::PropertyType::boolean, false),
                       prop("defaultValue", registry::PropertyType::number, 0.0)};
    REQUIRE(t.add(knob).ok());
    registry::ControlTypeDefinition xy;
    xy.id = "xyPad";
    xy.channels = {{"x", registry::ChannelKind::continuous},
                   {"y", registry::ChannelKind::continuous}};
    xy.properties = {prop("invertX", registry::PropertyType::boolean, false),
                     prop("defaultX", registry::PropertyType::number, 0.5),
                     prop("defaultY", registry::PropertyType::number, 0.0)};
    REQUIRE(t.add(xy).ok());
    registry::ControlTypeDefinition group;
    group.id = "group";
    group.container = true;
    REQUIRE(t.add(group).ok());
    return t;
}

model::Binding cc(const char* id, const char* source, std::uint8_t number,
                  model::Direction d = model::Direction::out,
                  std::optional<std::uint8_t> channel = std::nullopt) {
    model::Binding b;
    b.id = model::BindingId{id};
    b.source = source;
    b.direction = d;
    b.message = model::CcSpec{channel, number};
    return b;
}

model::Project minimal() {
    model::Project p;
    p.id = model::ProjectId{"minimal"};
    p.ports = {{model::LogicalPortId{"main"}, "Main"}};
    p.defaults = {model::LogicalPortId{"main"}, 1};
    model::Page page;
    model::Control knob;
    knob.id = model::ControlId{"cutoff"};
    knob.type = "knob";
    knob.bindings = {cc("cc74", "value", 74)};
    page.controls = {knob};
    p.pages = {page};
    return p;
}

}  // namespace

TEST_CASE("mapping: compile of minimal.midisurface", "[unit][mapping]") {
    const auto types = makeTypes();
    const auto r = compile(minimal(), types, 7);
    REQUIRE(r.ok());
    const auto& s = r.value();
    CHECK(s.generation == 7);
    REQUIRE(s.channels.size() == 1);
    CHECK(s.channels[0].channel == "value");
    CHECK_FALSE(s.channels[0].invert);
    CHECK(s.channels[0].defaultValue == 0);
    REQUIRE(s.outgoing.size() == 1);
    const auto& o = s.outgoing[0];
    CHECK(o.kind == TargetKind::cc);
    CHECK(o.midiChannel == 1);
    CHECK(o.number == 74);
    CHECK(o.port == model::LogicalPortId{"main"});
    CHECK(o.range == RangeMapping{0, 127});
    CHECK(s.incoming.empty());
    CHECK(s.bindings.at(0).id == model::BindingId{"cc74"});
}

TEST_CASE("mapping: compile orders, channels, ranges and directions", "[unit][mapping]") {
    const auto types = makeTypes();
    auto p = minimal();
    p.defaults.channel = 3;
    model::Control xy;
    xy.id = model::ControlId{"xy"};
    xy.type = "xyPad";
    xy.props = xy.props.with("invertX", true);
    xy.bindings = {cc("by", "y", 2, model::Direction::inout, std::uint8_t{9}), cc("bx2", "x", 11),
                   cc("bx", "x", 1, model::Direction::in)};
    model::Binding pb;
    pb.id = model::BindingId{"pb"};
    pb.source = "x";
    pb.message = model::PitchBendSpec{};
    xy.bindings.push_back(pb);
    model::Binding pc;
    pc.id = model::BindingId{"pc"};
    pc.source = "x";
    pc.message = model::ProgramChangeSpec{std::nullopt, std::uint8_t{1}};
    pc.range = model::RawRange{4, 5};
    xy.bindings.push_back(pc);
    model::Control group;
    group.id = model::ControlId{"g"};
    group.type = "group";
    group.children = {xy};
    p.pages[0].controls.push_back(group);
    p.pages.push_back(p.pages[0]);  // second page: ids repeat, order only matters

    const auto r = compile(p, types, 1);
    REQUIRE(r.ok());
    const auto& s = r.value();
    // cutoff.value, xy.x, xy.y, then page 2 again
    REQUIRE(s.channels.size() == 6);
    CHECK(s.channels[1].control == model::ControlId{"xy"});
    CHECK(s.channels[1].invert);
    CHECK(s.channels[1].defaultValue == 0.5);
    CHECK(s.channels[2].defaultValue == 0);
    CHECK(s.channelOf(model::ControlId{"xy"}, "y") == ChannelIndex{2});

    // outgoing: channel then binding order; "bx" is in-only and excluded
    std::vector<std::string> ids;
    ids.reserve(s.outgoing.size());
    for (const auto& o : s.outgoing) {
        ids.push_back(s.bindings[o.binding].id.value());
    }
    const std::vector<std::string> expected{"cc74", "bx2", "pb", "pc", "by",
                                            "cc74", "bx2", "pb", "pc", "by"};
    CHECK(ids == expected);
    const auto& by = s.outgoing[4];
    CHECK(by.midiChannel == 9);
    CHECK(by.number == 2);
    CHECK(s.outgoing[1].midiChannel == 3);
    CHECK(s.outgoing[2].range == RangeMapping{0, 16383});
    CHECK(s.outgoing[3].kind == TargetKind::programEvent);
    CHECK(s.outgoing[3].number == 1);
    CHECK(s.outgoing[3].range == RangeMapping{4, 5});

    // incoming: bx (in) and by (inout) per page, sorted by (kind, channel, number)
    REQUIRE(s.incoming.size() == 4);
    CHECK(s.incoming[0].midiChannel == 3);
    CHECK(s.incoming[0].number == 1);
    CHECK(s.incoming[2].midiChannel == 9);
    CHECK(s.incoming[2].number == 2);
}

TEST_CASE("mapping: compile errors", "[unit][mapping]") {
    const auto types = makeTypes();
    auto p = minimal();
    p.pages[0].controls[0].type = "nope";
    const auto r = compile(p, types, 1);
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().code == "E_TYPE_NOT_SUPPORTED");
    p = minimal();
    p.pages[0].controls[0].bindings[0].source = "z";
    const auto r2 = compile(p, types, 1);
    REQUIRE_FALSE(r2.ok());
    CHECK(r2.error().code == "E_SOURCE_UNKNOWN");
}

TEST_CASE("mapping: an inverted channel's default value is stored as its position",
          "[unit][mapping]") {
    const auto types = makeTypes();
    auto p = minimal();
    auto& props = p.pages[0].controls[0].props;
    props = props.with("invert", true);  // defaultValue 0 (type default)
    auto r = compile(p, types, 1);
    REQUIRE(r.ok());
    // Value 0 under invert is position 1: a fresh inverted knob starts full and sends 0.
    CHECK(r.value().channels[0].defaultValue == 1.0);
    CHECK(forward(r.value().channels[0], r.value().channels[0].defaultValue) == 0.0);

    props = props.with("defaultValue", 0.25);
    r = compile(p, types, 1);
    REQUIRE(r.ok());
    CHECK(r.value().channels[0].defaultValue == 0.75);
}

TEST_CASE("mapping: the keyboard form compiles to noteStream with its velocity range",
          "[unit][mapping]") {
    auto types = makeTypes();
    registry::ControlTypeDefinition kb;
    kb.id = "keyboard";
    kb.channels = {{"notes", registry::ChannelKind::noteEvents}};
    REQUIRE(types.add(kb).ok());
    auto p = minimal();
    model::Control c;
    c.id = model::ControlId{"kb"};
    c.type = "keyboard";
    model::Binding b;
    b.id = model::BindingId{"b1"};
    b.source = "notes";
    b.direction = model::Direction::inout;
    b.message = model::NoteSpec{std::uint8_t{3}, std::nullopt};
    b.range = model::RawRange{0, 100};
    c.bindings = {b};
    p.pages[0].controls.push_back(c);
    CHECK(model::valueKind(b) == model::BindingValueKind::noteStream);
    const auto r = compile(p, types, 1);
    REQUIRE(r.ok());
    const auto& s = r.value();
    REQUIRE(s.outgoing.size() == 2);
    CHECK(s.outgoing[1].kind == TargetKind::noteStream);
    CHECK(s.outgoing[1].midiChannel == 3);
    CHECK(s.outgoing[1].range.noteVelocity(1) == 100);
    REQUIRE(s.incoming.size() == 1);
    CHECK(s.incoming[0].kind == TargetKind::noteStream);
    CHECK(s.channels[1].kind == registry::ChannelKind::noteEvents);
}
