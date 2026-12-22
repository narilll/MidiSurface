#include "ms/storage/CodecStages.h"
#include "ms/storage/FileProjectRepository.h"
#include "ms/storage/ProjectCodec.h"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>
#include <string>

using namespace ms;
using namespace ms::storage;
namespace fs = std::filesystem;

namespace {

std::string readAll(const fs::path& p) {
    std::ifstream const in(p, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

std::string example(const char* name) {
    const fs::path docs =
        fs::path(__FILE__).parent_path().parent_path().parent_path().parent_path() / "docs" /
        "examples" / name;
    return readAll(docs);
}

// Hand-written definitions until the real registry (WP-05) is merged.
registry::ControlTypeRegistry testRegistry() {
    registry::ControlTypeRegistry r;
    const auto add = [&](const char* id, std::vector<registry::ValueChannelDecl> ch,
                         bool container) {
        registry::ControlTypeDefinition d;
        d.id = id;
        d.channels = std::move(ch);
        d.container = container;
        d.touch = !d.channels.empty();
        REQUIRE(r.add(std::move(d)).ok());
    };
    add("knob", {{"value", registry::ChannelKind::continuous}}, false);
    add("fader", {{"value", registry::ChannelKind::continuous}}, false);
    add("button", {{"value", registry::ChannelKind::binary}}, false);
    add("xyPad",
        {{"x", registry::ChannelKind::continuous}, {"y", registry::ChannelKind::continuous}},
        false);
    add("drumPad", {{"value", registry::ChannelKind::gate}}, false);
    add("label", {}, false);
    add("group", {}, true);
    add("keyboard", {{"notes", registry::ChannelKind::noteEvents}}, false);
    return r;
}

std::string replaced(std::string text, const std::string& from, const std::string& to) {
    const auto pos = text.find(from);
    REQUIRE(pos != std::string::npos);
    text.replace(pos, from.size(), to);
    return text;
}

// The first issue of a failed structural decode.
foundation::ValidationIssue firstIssue(const std::string& json) {
    auto r = decodeStructural(json);
    REQUIRE_FALSE(r.ok());
    REQUIRE_FALSE(r.error().issues.empty());
    return r.error().issues.front();
}

struct TempDir {
    fs::path path =
        fs::temp_directory_path() / ("ms-storage-test-" + std::to_string(std::random_device{}()));
    TempDir() { fs::create_directories(path); }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

}  // namespace

TEST_CASE("storage: decode structural reads both examples", "[unit][storage]") {
    auto minimal = decodeStructural(example("minimal.midisurface"));
    REQUIRE(minimal.ok());
    CHECK(minimal.value().id.value() == "minimal");
    CHECK(minimal.value().pages.at(0).controls.at(0).bindings.at(0).id.value() == "cc74");

    auto mixer = decodeStructural(example("mixer.midisurface"));
    REQUIRE(mixer.ok());
    CHECK(mixer.value().meta.name == "Mixer");
    CHECK_FALSE(mixer.value().pages.at(0).controls.empty());
    CHECK(mixer.value().presets.size() == 1);
}

TEST_CASE("storage: encode round trip is byte for byte", "[unit][storage]") {
    const auto types = testRegistry();
    for (const char* name : {"minimal.midisurface", "mixer.midisurface"}) {
        const auto text = example(name);
        auto p = decodeStructural(text);
        REQUIRE(p.ok());
        CHECK(ProjectCodec::encode(p.value(), types) == text);
    }
}

TEST_CASE("storage: props keep integers and doubles apart", "[unit][storage]") {
    const auto types = testRegistry();
    auto text = replaced(
        example("minimal.midisurface"), "\"props\": {}",
        "\"props\": {\n            \"steps\": 5,\n            \"ratio\": 1.0,\n            "
        "\"small\": 0.5,\n            \"on\": true,\n            \"label\": \"Cut\"\n          }");
    auto p = decodeStructural(text);
    REQUIRE(p.ok());
    const auto& props = p.value().pages.at(0).controls.at(0).props;
    CHECK(std::holds_alternative<std::int64_t>(*props.find("steps")));
    CHECK(std::holds_alternative<double>(*props.find("ratio")));
    CHECK(ProjectCodec::encode(p.value(), types) == text);
}

TEST_CASE("storage: scale and stepLabels props round trip", "[unit][storage]") {
    const auto types = testRegistry();
    const auto text = replaced(example("minimal.midisurface"), "\"props\": {}",
                               "\"props\": {\n            \"scale\": \"steps\",\n            "
                               "\"stepLabels\": \"Off, Low Pass, High\"\n          }");
    auto p = decodeStructural(text);
    REQUIRE(p.ok());
    const auto& props = p.value().pages.at(0).controls.at(0).props;
    CHECK(std::get<std::string>(*props.find("scale")) == "steps");
    CHECK(std::get<std::string>(*props.find("stepLabels")) == "Off, Low Pass, High");
    CHECK(ProjectCodec::encode(p.value(), types) == text);
}

TEST_CASE("storage: stage 0 codes", "[unit][storage]") {
    CHECK(firstIssue("{ not json").code == "E_JSON_SYNTAX");
    CHECK(firstIssue("[]").code == "E_NOT_A_PROJECT");
    CHECK(firstIssue("{\"format\":\"other\",\"schemaVersion\":1}").code == "E_NOT_A_PROJECT");
    CHECK(firstIssue("{\"format\":\"midisurface.project\"}").code == "E_VERSION_INVALID");
    CHECK(firstIssue("{\"format\":\"midisurface.project\",\"schemaVersion\":0}").code ==
          "E_VERSION_INVALID");
    CHECK(firstIssue("{\"format\":\"midisurface.project\",\"schemaVersion\":2}").code ==
          "E_VERSION_NEWER");

    auto r = ProjectCodec::decode("{ nope", testRegistry());
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().category == foundation::ErrorCategory::validation);
    CHECK(r.error().code == "E_JSON_SYNTAX");
}

TEST_CASE("storage: stage 1 codes carry JSON pointers", "[unit][storage]") {
    const auto base = example("minimal.midisurface");

    auto i = firstIssue(replaced(base, R"("name": "Minimal")", R"("nom": "Minimal")"));
    CHECK((i.code == "E_UNKNOWN_KEY" || i.code == "E_REQUIRED"));
    {
        auto r = decodeStructural(replaced(base, R"("name": "Minimal")", R"("nom": "Minimal")"));
        REQUIRE_FALSE(r.ok());
        bool unknown = false;
        bool required = false;
        for (const auto& is : r.error().issues) {
            unknown |= is.code == "E_UNKNOWN_KEY" && is.path == "/meta/nom";
            required |= is.code == "E_REQUIRED" && is.path == "/meta/name";
        }
        CHECK(unknown);
        CHECK(required);
    }

    i = firstIssue(replaced(base, "\"channel\": 1", R"("channel": "1")"));
    CHECK(i.code == "E_TYPE");
    CHECK(i.path == "/defaults/channel");

    i = firstIssue(replaced(base, "\"channel\": 1", "\"channel\": 17"));
    CHECK(i.code == "E_RANGE");
    CHECK(i.path == "/defaults/channel");

    i = firstIssue(replaced(base, "\"channel\": 1", "\"channel\": 1.5"));
    CHECK(i.code == "E_TYPE");

    i = firstIssue(replaced(base, "\"controller\": 74", "\"controller\": 128"));
    CHECK(i.code == "E_RANGE");
    CHECK(i.path == "/pages/0/controls/0/bindings/0/message/controller");

    i = firstIssue(replaced(base, "\"style\": {}", R"("style": { "glow": true })"));
    CHECK(i.code == "E_UNKNOWN_KEY");
    CHECK(i.path == "/pages/0/controls/0/style/glow");

    i = firstIssue(replaced(base, R"("direction": "out")", R"("direction": "up")"));
    CHECK(i.code == "E_ENUM");

    i = firstIssue(replaced(base, R"("id": "minimal")", R"("id": "has space")"));
    CHECK(i.code == "E_PATTERN");

    i = firstIssue(replaced(base, R"("type": "knob")", R"("type": "Knob")"));
    CHECK(i.code == "E_PATTERN");

    i = firstIssue(replaced(base, "\"size\": 8", "\"size\": 7"));
    CHECK(i.code == "E_ENUM");
}

TEST_CASE("storage: V1 messages and fields are refused", "[unit][storage]") {
    const auto base = example("minimal.midisurface");
    auto i = firstIssue(replaced(base, R"("type": "cc",)", R"("type": "cc14",)"));
    CHECK(i.code == "E_MESSAGE_NOT_SUPPORTED");
    CHECK(i.path == "/pages/0/controls/0/bindings/0/message/type");

    i = firstIssue(replaced(base, R"("type": "cc",)", R"("type": "wobble",)"));
    CHECK(i.code == "E_UNKNOWN_MESSAGE_TYPE");

    i = firstIssue(replaced(base, R"("direction": "out",)",
                            "\"direction\": \"out\",\n              \"maxRate\": 50,"));
    CHECK(i.code == "E_FEATURE_NOT_SUPPORTED");
    CHECK(i.path == "/pages/0/controls/0/bindings/0/maxRate");
}

TEST_CASE("storage: issues are capped at 100", "[unit][storage]") {
    std::string controls;
    for (int n = 0; n < 150; ++n) {
        controls += std::string(n == 0 ? "" : ",") + R"({"type":"knob","name":"k"})";  // id missing
    }
    const std::string json = replaced(example("minimal.midisurface"), "\"controls\": [",
                                      "\"controls\": [" + controls + ",");
    auto r = decodeStructural(json);
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().issues.size() == 100);
}

TEST_CASE("storage: group nesting beyond 8 is refused without recursing forever",
          "[unit][storage]") {
    std::string nested = R"({"id":"g","type":"group","name":"g","children":[)";
    std::string tail;
    for (int d = 0; d < 20; ++d) {
        nested += R"({"id":"g)" + std::to_string(d) + R"(","type":"group","name":"g","children":[)";
        tail += "]}";
    }
    nested += tail + "]}";
    auto r = decodeStructural(replaced(example("minimal.midisurface"), "\"controls\": [",
                                       "\"controls\": [" + nested + ","));
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().issues.front().code == "E_NESTING_TOO_DEEP");
}

TEST_CASE("storage: repository saves atomically and lists", "[unit][storage]") {
    TempDir const dir;
    const auto types = testRegistry();
    FileProjectRepository repo(dir.path, types);
    auto p = decodeStructural(example("minimal.midisurface"));
    REQUIRE(p.ok());

    REQUIRE(repo.save(p.value()).ok());
    CHECK(fs::exists(dir.path / "minimal.midisurface"));
    CHECK_FALSE(fs::exists(dir.path / "minimal.midisurface.tmp"));

    // unreadable and foreign files are skipped
    std::ofstream(dir.path / "broken.midisurface") << "{ nope";
    std::ofstream(dir.path / "notes.txt") << "hello";

    auto list = repo.list();
    REQUIRE(list.ok());
    REQUIRE(list.value().size() == 1);
    CHECK(list.value()[0].id.value() == "minimal");
    CHECK(list.value()[0].name == "Minimal");
    REQUIRE(list.value()[0].modifiedAt.has_value());  // stamped by save
    CHECK(list.value()[0].modifiedAt->back() == 'Z');

    REQUIRE(repo.remove(p.value().id).ok());
    CHECK_FALSE(fs::exists(dir.path / "minimal.midisurface"));
    CHECK_FALSE(repo.remove(p.value().id).ok());
}

TEST_CASE("storage: a file copied in under another name is listed, opened and adopted",
          "[unit][storage]") {
    TempDir const dir;
    const auto types = testRegistry();
    FileProjectRepository repo(dir.path, types);
    std::ofstream(dir.path / "copied.midisurface") << example("minimal.midisurface");

    auto list = repo.list();
    REQUIRE(list.ok());
    REQUIRE(list.value().size() == 1);
    CHECK(list.value()[0].id.value() == "minimal");
    CHECK(fs::exists(dir.path / "minimal.midisurface"));
    CHECK_FALSE(fs::exists(dir.path / "copied.midisurface"));
    CHECK(repo.load(list.value()[0].id).ok());

    // a second copy of an id already in the library is not listed twice
    std::ofstream(dir.path / "again.midisurface") << example("minimal.midisurface");
    auto again = repo.list();
    REQUIRE(again.ok());
    CHECK(again.value().size() == 1);
}

TEST_CASE("storage: two stray copies of one id: the first is adopted, the second is kept",
          "[unit][storage]") {
    TempDir const dir;
    const auto types = testRegistry();
    FileProjectRepository repo(dir.path, types);
    std::ofstream(dir.path / "a.midisurface") << example("minimal.midisurface");
    std::ofstream(dir.path / "b.midisurface") << example("minimal.midisurface");

    auto list = repo.list();
    REQUIRE(list.ok());
    CHECK(list.value().size() == 1);
    CHECK(fs::exists(dir.path / "minimal.midisurface"));
    // exactly one stray was moved; the other still exists, nothing was renamed over
    CHECK(fs::exists(dir.path / "a.midisurface") != fs::exists(dir.path / "b.midisurface"));
}

TEST_CASE("storage: a file named in another case than its id is listed and opens",
          "[unit][storage]") {
    TempDir const dir;
    const auto types = testRegistry();
    FileProjectRepository repo(dir.path, types);
    std::ofstream(dir.path / "MINIMAL.midisurface") << example("minimal.midisurface");

    auto list = repo.list();
    REQUIRE(list.ok());
    REQUIRE(list.value().size() == 1);
    CHECK(repo.load(list.value()[0].id).ok());
}

TEST_CASE("storage: repository refuses ids that are not file names", "[unit][storage]") {
    TempDir const dir;
    const auto types = testRegistry();
    FileProjectRepository repo(dir.path, types);
    auto p = decodeStructural(example("minimal.midisurface"));
    REQUIRE(p.ok());
    auto bad = p.value();
    bad.id = model::ProjectId("../evil");
    auto r = repo.save(bad);
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().code == "storage.invalid_id");
    CHECK_FALSE(repo.load(bad.id).ok());
    CHECK_FALSE(repo.remove(bad.id).ok());
}

TEST_CASE("storage: load reports a missing file", "[unit][storage]") {
    TempDir const dir;
    const auto types = testRegistry();
    FileProjectRepository repo(dir.path, types);
    auto r = repo.load(model::ProjectId("nope"));
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().category == foundation::ErrorCategory::io);
}

// ---- the full pipeline. The hand-written registry declares no properties, so these use
// minimal.midisurface; mixer.midisurface runs against the real registry in
// tests/integration/FastPathTest.cpp.

TEST_CASE("storage: decode runs the full pipeline on the minimal example", "[unit][storage]") {
    const auto types = testRegistry();
    auto r = ProjectCodec::decode(example("minimal.midisurface"), types);
    REQUIRE(r.ok());
    CHECK(r.value().project.pages.size() >= 1);
}

TEST_CASE("storage: decode returns cross-reference issues from the model", "[unit][storage]") {
    const auto types = testRegistry();
    auto r = ProjectCodec::decode(
        replaced(example("minimal.midisurface"), R"("port": "main")", R"("port": "gone")"), types);
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().issues.front().code == "E_REF_PORT");
    CHECK(r.error().issues.front().path == "/defaults/port");
}

TEST_CASE("storage: decode rejects a control type that is not registered", "[unit][storage]") {
    registry::ControlTypeRegistry const empty;
    auto r = ProjectCodec::decode(example("minimal.midisurface"), empty);
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().issues.front().code == "E_TYPE_NOT_SUPPORTED");
}

TEST_CASE("storage: repository save then load round trips", "[unit][storage]") {
    TempDir const dir;
    const auto types = testRegistry();
    FileProjectRepository repo(dir.path, types);
    auto p = decodeStructural(example("minimal.midisurface"));
    REQUIRE(p.ok());
    REQUIRE(repo.save(p.value()).ok());
    auto loaded = repo.load(p.value().id);
    REQUIRE(loaded.ok());
    CHECK(loaded.value().project.pages.size() == p.value().pages.size());
}

TEST_CASE("storage: duplicate keys are E_DUPLICATE_KEY with a pointer", "[unit][storage]") {
    const std::string head = R"({"format":"midisurface.project","schemaVersion":1,)";
    auto a = firstIssue(head + R"("id":"a","id":"b"})");
    CHECK(a.code == "E_DUPLICATE_KEY");
    CHECK(a.path == "/id");
    auto b = firstIssue(head + R"("pages":[{"x":1},{"y":{"k":1,"k":2}}]})");
    CHECK(b.code == "E_DUPLICATE_KEY");
    CHECK(b.path == "/pages/1/y/k");
}

TEST_CASE("storage: a leading BOM is accepted on read", "[unit][storage]") {
    const auto text = std::string("\xEF\xBB\xBF") + example("minimal.midisurface");
    CHECK(ProjectCodec::decode(text, testRegistry()).ok());
}

TEST_CASE("storage: a note without `note` is the keyboard form and round trips",
          "[unit][storage]") {
    const auto types = testRegistry();
    auto text =
        replaced(example("minimal.midisurface"), "\"type\": \"knob\"", "\"type\": \"keyboard\"");
    text = replaced(text, "\"source\": \"value\"", "\"source\": \"notes\"");
    text = replaced(text, "\"type\": \"cc\",\n                \"controller\": 74",
                    "\"type\": \"note\",\n                \"channel\": 2");
    auto p = decodeStructural(text);
    REQUIRE(p.ok());
    const auto& b = p.value().pages.at(0).controls.at(0).bindings.at(0);
    CHECK(b.message == model::BindingTarget{model::NoteSpec{std::uint8_t{2}, std::nullopt}});
    CHECK(model::valueKind(b) == model::BindingValueKind::noteStream);
    CHECK(ProjectCodec::encode(p.value(), types) == text);
    CHECK(ProjectCodec::decode(text, types).ok());
}

TEST_CASE("storage: a page background round-trips and is omitted when empty", "[unit][storage]") {
    const auto types = testRegistry();
    auto text = example("minimal.midisurface");
    const std::string anchor = "      \"name\": \"Page 1\",\n";
    const auto at = text.find(anchor);
    REQUIRE(at != std::string::npos);
    auto p = decodeStructural(text);
    REQUIRE(p.ok());
    CHECK(ProjectCodec::encode(p.value(), types).find("background") == std::string::npos);

    auto bg = p.value();
    bg.pages[0].background.color = "#112233";
    bg.pages[0].background.image = std::make_shared<const std::string>("AAECAw==");
    bg.pages[0].background.fit = model::BackgroundFit::contain;
    bg.pages[0].background.dim = 0.75;
    const auto encoded = ProjectCodec::encode(bg, types);
    CHECK(encoded.find("\"background\": {") != std::string::npos);
    const auto back = decodeStructural(encoded);
    REQUIRE(back.ok());
    CHECK(back.value() == bg);
    CHECK(ProjectCodec::encode(back.value(), types) == encoded);  // canonical

    // defaults are not written; a lower-case colour is written in upper case
    bg.pages[0].background.image = nullptr;
    bg.pages[0].background.fit = model::BackgroundFit::cover;
    bg.pages[0].background.dim = 0.4;
    bg.pages[0].background.color = "#abcdef";
    const auto small = ProjectCodec::encode(bg, types);
    CHECK(small.find("#ABCDEF") != std::string::npos);
    const auto block = small.substr(small.find("\"background\""), 60);
    CHECK(block.find("\"fit\"") == std::string::npos);
    CHECK(block.find("\"dim\"") == std::string::npos);
}
