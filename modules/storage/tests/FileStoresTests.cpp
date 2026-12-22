#include "ms/storage/RuntimeStateStore.h"
#include "ms/storage/SettingsStore.h"

#include <catch2/catch_test_macros.hpp>

#include <ctime>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <vector>

using namespace ms;
using namespace ms::storage;
namespace fs = std::filesystem;

namespace {

struct TempDir {
    fs::path path;
    TempDir() {
        static int n = 0;
        path = fs::temp_directory_path() /
               ("ms_stores_" + std::to_string(std::random_device{}()) + "_" + std::to_string(n++));
        fs::remove_all(path);
        fs::create_directories(path);
    }
    ~TempDir() {
        std::error_code ignore;
        fs::remove_all(path, ignore);
    }
};

void writeText(const fs::path& p, const std::string& text) {
    std::ofstream(p, std::ios::binary) << text;
}

std::size_t countInvalid(const fs::path& dir) {
    std::size_t n = 0;
    for (const auto& e : fs::directory_iterator(dir)) {
        n +=
            static_cast<std::size_t>(e.path().filename().string().starts_with("settings.invalid-"));
    }
    return n;
}

DeviceSettings sample() {
    DeviceSettings s;
    s.defaultInput = EndpointRef{"1", "IAC Driver Bus 1"};
    s.projects["p1"]["main"].input = EndpointRef{"-9", "USB"};
    s.projects["p1"]["aux"].output = EndpointRef{"7", "Synth"};
    s.networkSessionEnabled = true;
    s.haptics = false;
    s.repeatTempo = 96;
    return s;
}

}  // namespace

TEST_CASE("storage: settings round trip", "[unit][storage]") {
    TempDir const d;
    FileSettingsStore store(d.path / "settings.json");
    CHECK(store.load().settings == DeviceSettings{});  // missing file: defaults
    CHECK_FALSE(store.load().reset);
    REQUIRE(store.save(sample()).ok());
    const auto loaded = FileSettingsStore(d.path / "settings.json").load();
    CHECK(loaded.settings == sample());
    CHECK_FALSE(loaded.reset);
    CHECK_FALSE(fs::exists(d.path / "settings.json.tmp"));
}

TEST_CASE("storage: haptics and repeatTempo are optional and read back", "[unit][storage]") {
    TempDir const d;
    writeText(d.path / "settings.json", R"({"format":"midisurface.settings","schemaVersion":1,)"
                                        R"("preferences":{"haptics":true,"repeatTempo":140}})");
    const auto l = FileSettingsStore(d.path / "settings.json").load();
    CHECK_FALSE(l.reset);
    CHECK(l.settings.haptics == true);
    CHECK(l.settings.repeatTempo == 140);
    writeText(d.path / "settings.json",
              R"({"format":"midisurface.settings","schemaVersion":1,"preferences":{}})");
    const auto absent = FileSettingsStore(d.path / "settings.json").load();
    CHECK_FALSE(absent.settings.haptics.has_value());
    CHECK_FALSE(absent.settings.repeatTempo.has_value());
}

TEST_CASE("storage: settings accept a BOM and absent optional keys", "[unit][storage]") {
    TempDir const d;
    writeText(d.path / "settings.json",
              "\xEF\xBB\xBF{\"format\":\"midisurface.settings\",\"schemaVersion\":1}");
    const auto l = FileSettingsStore(d.path / "settings.json").load();
    CHECK_FALSE(l.reset);
    CHECK(l.settings == DeviceSettings{});
}

TEST_CASE("storage: invalid settings are renamed aside and defaults returned", "[unit][storage]") {
    const std::string head = R"({"format":"midisurface.settings","schemaVersion":1,)";
    for (const std::string& text : std::vector<std::string>{
             "{ not json",
             R"({"format":"other","schemaVersion":1})",
             R"({"format":"midisurface.settings","schemaVersion":2})",
             head + "\"extra\":1}",
             head + R"("preferences":{"networkSessionEnabled":"yes"}})",
             head + R"("preferences":{"other":true}})",
             head + R"("preferences":{"haptics":"on"}})",
             head + R"("preferences":{"repeatTempo":1.5}})",
             head + R"("preferences":{"repeatTempo":"120"}})",
             head + R"("defaultEndpoints":{"input":{"identifier":"1"}}})",
             head + R"("projects":{"a":{"ports":{}},"a":{"ports":{}}}})",
             "[]",
             head + R"("defaultEndpoints":{"extra":1}})",
             head + R"("defaultEndpoints":{"input":5}})",
             head + R"("defaultEndpoints":{"output":{"identifier":1,"name":"n"}}})",
             head + "\"projects\":5}",
             head + R"("projects":{"a":{"other":{}}}})",
             head + R"("projects":{"a":{"ports":{"main":{"extra":1}}}}})",
             head + R"("projects":{"a":{"ports":{"main":{"input":{"name":"n"}}}}}})",
             head + R"("projects":{"a":{"ports":{"main":{"output":{"name":"n"}}}}}})",
         }) {
        TempDir const d;
        writeText(d.path / "settings.json", text);
        const auto l = FileSettingsStore(d.path / "settings.json").load();
        CHECK(l.reset);
        CHECK(l.settings == DeviceSettings{});
        CHECK_FALSE(fs::exists(d.path / "settings.json"));
        CHECK(countInvalid(d.path) == 1);
        CHECK_FALSE(FileSettingsStore(d.path / "settings.json").load().reset);  // once only
    }
}

TEST_CASE("storage: runtime state round trip, remove, and isolation per project",
          "[unit][storage]") {
    TempDir const d;
    FileRuntimeStateStore store(d.path);
    const model::ProjectId id("proj-1");
    CHECK(store.load(id) == RuntimeState{});
    RuntimeState s;
    s.currentPage = "page-2";
    s.values["vol-1"]["value"] = 0.787;
    s.values["xy"]["x"] = 0.25;
    s.values["xy"]["y"] = 0.9;
    s.octaves["kb"] = -2;
    REQUIRE(store.save(id, s).ok());
    CHECK(fs::exists(d.path / "proj-1.state.json"));
    CHECK(store.load(id) == s);
    CHECK(store.load(model::ProjectId("other")) == RuntimeState{});
    store.remove(id);
    CHECK_FALSE(fs::exists(d.path / "proj-1.state.json"));
    store.remove(id);  // missing: nothing happens
}

TEST_CASE("storage: runtime state with any problem is ignored", "[unit][storage]") {
    const std::string ok = "\"format\":\"midisurface.state\",\"schemaVersion\":1,"
                           "\"savedAt\":\"2026-12-21T10:00:00Z\",\"values\":{}";
    TempDir const d;
    FileRuntimeStateStore store(d.path);
    const model::ProjectId id("p");
    RuntimeState want;
    want.currentPage = "x";
    for (const std::string& text : std::vector<std::string>{
             "garbage",
             "{" + ok + R"(,"projectId":"other","currentPage":"x"})",  // wrong project
             "{\"format\":\"nope\",\"schemaVersion\":1,\"projectId\":\"p\",\"savedAt\":\"t\","
             "\"values\":{},\"currentPage\":\"x\"}",
             "{" + ok + R"(,"projectId":"p","currentPage":"x","extra":1})",
             "{" + ok + R"(,"projectId":"p","currentPage":5})",
             "{\"format\":\"midisurface.state\",\"schemaVersion\":1,\"projectId\":\"p\","
             "\"savedAt\":\"t\",\"values\":{\"c\":5}}",
             "{\"format\":\"midisurface.state\",\"schemaVersion\":1,\"projectId\":\"p\","
             "\"savedAt\":\"t\",\"values\":{\"c\":{\"value\":\"high\"}}}",
             "{\"format\":\"midisurface.state\",\"schemaVersion\":2,\"projectId\":\"p\","
             "\"savedAt\":\"t\",\"values\":{},\"currentPage\":\"x\"}",
         }) {
        writeText(d.path / "p.state.json", text);
        CHECK(store.load(id) == RuntimeState{});
    }
    writeText(d.path / "p.state.json", "{" + ok + R"(,"projectId":"p","currentPage":"x"})");
    CHECK(store.load(id) == want);  // the fixture itself is valid
}

TEST_CASE("storage: runtime state clamps values to 0..1", "[unit][storage]") {
    TempDir const d;
    writeText(d.path / "p.state.json",
              "{\"format\":\"midisurface.state\",\"schemaVersion\":1,\"projectId\":\"p\","
              "\"savedAt\":\"t\",\"values\":{\"a\":{\"value\":1.5},\"b\":{\"value\":-2}}}");
    const auto s = FileRuntimeStateStore(d.path).load(model::ProjectId("p"));
    CHECK(s.values.at("a").at("value") == 1.0);
    CHECK(s.values.at("b").at("value") == 0.0);
}

TEST_CASE("storage: runtime state refuses an id that is not a file name", "[unit][storage]") {
    TempDir const d;
    FileRuntimeStateStore store(d.path);
    CHECK_FALSE(store.save(model::ProjectId("../evil"), {}).ok());
    CHECK(store.load(model::ProjectId("../evil")) == RuntimeState{});
}

TEST_CASE("storage: runtime octave shifts are integers, clamped to +-10", "[unit][storage]") {
    TempDir const d;
    const std::string head = "{\"format\":\"midisurface.state\",\"schemaVersion\":1,"
                             "\"projectId\":\"p\",\"savedAt\":\"t\",\"values\":{},";
    writeText(d.path / "p.state.json", head + "\"octaves\":{\"a\":3,\"b\":-40}}");
    const auto s = FileRuntimeStateStore(d.path).load(model::ProjectId("p"));
    CHECK(s.octaves == std::map<std::string, int>{{"a", 3}, {"b", -10}});
    writeText(d.path / "p.state.json", head + "\"octaves\":{\"a\":1.5}}");
    CHECK(FileRuntimeStateStore(d.path).load(model::ProjectId("p")) == RuntimeState{});
}
