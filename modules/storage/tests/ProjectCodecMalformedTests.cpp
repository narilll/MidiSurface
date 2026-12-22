// Stage 0 and 1 of the codec: malformed documents and the optional parts of a valid one, all
// through the public API (DATA_MODEL.md §11.1).
#include "ms/storage/CodecStages.h"
#include "ms/storage/ProjectCodec.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace ms;
using namespace ms::storage;
namespace fs = std::filesystem;

namespace {

std::string example(const char* name) {
    const fs::path p = fs::path(__FILE__).parent_path().parent_path().parent_path().parent_path() /
                       "docs" / "examples" / name;
    std::ifstream const in(p, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

std::string replaced(std::string text, const std::string& from, const std::string& to) {
    const auto pos = text.find(from);
    REQUIRE(pos != std::string::npos);
    text.replace(pos, from.size(), to);
    return text;
}

registry::ControlTypeRegistry types() {
    registry::ControlTypeRegistry r;
    registry::ControlTypeDefinition d;
    d.id = "knob";
    d.channels = {{"value", registry::ChannelKind::continuous}};
    d.touch = true;
    REQUIRE(r.add(std::move(d)).ok());
    return r;
}

std::vector<std::string> codes(const std::string& json) {
    auto r = decodeStructural(json);
    std::vector<std::string> out;
    if (!r.ok()) {
        for (const auto& i : r.error().issues) {
            out.push_back(i.code);
        }
    }
    return out;
}

bool has(const std::string& json, const std::string& code) {
    const auto c = codes(json);
    return std::find(c.begin(), c.end(), code) != c.end();
}

const std::string kMinimal = example("minimal.midisurface");

}  // namespace

TEST_CASE("storage: a value of the wrong JSON type names that type", "[unit][storage]") {
    for (const char* wrong : {"{}", "[]", "true", "null", "5", "5.5"}) {
        CHECK(has(replaced(kMinimal, "\"name\": \"Minimal\"", std::string("\"name\": ") + wrong),
                  "E_TYPE"));
    }
    CHECK(has(replaced(kMinimal, "\"snap\": true", "\"snap\": \"yes\""), "E_TYPE"));
    CHECK(has(replaced(kMinimal, "\"meta\": {", "\"meta\": [], \"x\": {"), "E_TYPE"));
    CHECK(has(replaced(kMinimal, "\"ports\": [", "\"ports\": {}, \"x\": ["), "E_TYPE"));
}

TEST_CASE("storage: lengths and ranges", "[unit][storage]") {
    CHECK(has(replaced(kMinimal, "\"name\": \"Minimal\"", "\"name\": \"\""), "E_LENGTH"));
    CHECK(has(replaced(kMinimal, "\"ports\": [", "\"ports\": [],\"x\": ["), "E_LENGTH"));
    CHECK(has(replaced(kMinimal, "\"width\": 1024", "\"width\": -5"), "E_RANGE"));
    CHECK(has(replaced(kMinimal, "\"width\": 1024", "\"width\": 1e30"), "E_TYPE"));
    CHECK(codes(replaced(kMinimal, "\"width\": 1024", "\"width\": 1024.0")).empty());
}

TEST_CASE("storage: array members must be objects", "[unit][storage]") {
    for (const char* key :
         {"ports", "layoutVariants", "pages", "bindings", "layouts", "placements"}) {
        const std::string from =
            std::string("\"") + key + "\": " +
            (std::string(key) == "layouts" || std::string(key) == "placements" ? "{" : "[");
        const std::string to = from + (from.back() == '{' ? "\"x\": 5," : "5,");
        CAPTURE(key);
        CHECK(has(replaced(kMinimal, from, to), "E_TYPE"));
    }
    CHECK(has(replaced(kMinimal, "\"props\": {},", "\"props\": {}, \"children\": [5],"), "E_TYPE"));
    CHECK(has(replaced(kMinimal, "\"presets\": []", "\"presets\": [5]"), "E_TYPE"));
}

TEST_CASE("storage: groups nest at most eight levels", "[unit][storage]") {
    std::string nested = "[]";
    for (int i = 0; i < 10; ++i) {
        nested = R"([{"id":"g)" + std::to_string(i) + R"(","type":"group","name":"G","children":)" +
                 nested + "}]";
    }
    CHECK(has(replaced(kMinimal, "\"props\": {},", "\"props\": {}, \"children\": " + nested + ","),
              "E_NESTING_TOO_DEEP"));
}

TEST_CASE("storage: a page layout needs its placements", "[unit][storage]") {
    CHECK(has(replaced(kMinimal, "\"placements\": {", "\"plc\": {"), "E_REQUIRED"));
}

TEST_CASE("storage: layout variant fields", "[unit][storage]") {
    CHECK(has(replaced(kMinimal, "\"fit\": \"contain\",", "\"fit\": \"contain\", \"match\": {},"),
              "E_FEATURE_NOT_SUPPORTED"));
    CHECK(codes(replaced(kMinimal, "\"contain\"", "\"stretch\"")).empty());
    CHECK(has(replaced(kMinimal, "\"size\": 8,", ""), "E_REQUIRED"));
    CHECK(has(replaced(kMinimal, "\"size\": 8", "\"size\": \"8\""), "E_TYPE"));
}

TEST_CASE("storage: unsupported theme keys and a missing base theme", "[unit][storage]") {
    CHECK(has(replaced(kMinimal, "\"baseTheme\": \"builtin.dark\"",
                       "\"baseTheme\": \"builtin.dark\", \"colors\": {}"),
              "E_FEATURE_NOT_SUPPORTED"));
    CHECK(has(replaced(kMinimal, "\"baseTheme\": \"builtin.dark\"", "\"baseTheme\": \"light\""),
              "E_ENUM"));
}

TEST_CASE("storage: binding range", "[unit][storage]") {
    const auto with = [](const char* range) {
        return replaced(kMinimal, R"("direction": "out",)",
                        std::string(R"("direction": "out", "range": )") + range + ",");
    };
    CHECK(has(with("{\"min\": 0}"), "E_REQUIRED"));
    CHECK(has(with("{\"min\": 0, \"max\": 20000}"), "E_RANGE"));
    CHECK(codes(with("{\"min\": 10, \"max\": 100}")).empty());
}

TEST_CASE("storage: props of an unsupported type", "[unit][storage]") {
    CHECK(has(replaced(kMinimal, "\"props\": {}", "\"props\": {\"a\": [1]}"), "E_TYPE"));
    CHECK(has(replaced(kMinimal, "\"props\": {}", "\"props\": {\"a\": null}"), "E_TYPE"));
}

TEST_CASE("storage: preset values", "[unit][storage]") {
    const auto mixer = example("mixer.midisurface");
    CHECK(has(replaced(mixer, "\"value\": 0.5\n", "\"value\": \"x\"\n"), "E_TYPE"));
    CHECK(has(replaced(mixer, "\"value\": 0.5\n", "\"value\": 1.5\n"), "E_RANGE"));
    CHECK(has(replaced(mixer, "\"pan-1\": {\n          \"value\": 0.5\n        }", "\"pan-1\": {}"),
              "E_TYPE"));
}

TEST_CASE("storage: file size limit, BOM and the issue cap", "[unit][storage]") {
    CHECK(codes(std::string(16U * 1024U * 1024U + 1U, ' ')) ==
          std::vector<std::string>{"E_FILE_TOO_LARGE"});
    CHECK(codes("\xEF\xBB\xBF" + kMinimal).empty());
    CHECK(codes("{\"a\":1,\"a\":2}") == std::vector<std::string>{"E_DUPLICATE_KEY"});

    std::string many = "5";
    for (int i = 0; i < 150; ++i) {
        many += ",5";
    }
    auto r = ProjectCodec::decode(replaced(kMinimal, "\"ports\": [", "\"ports\": [" + many + ","),
                                  types());
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().issues.size() == 100);
}

TEST_CASE("storage: optional message kinds, directions, styles and fits survive a round trip",
          "[unit][storage]") {
    const auto message = [](const char* body) {
        return replaced(kMinimal, "\"type\": \"cc\",\n                \"controller\": 74", body);
    };
    for (const char* body : {R"("type": "programChange", "channel": 3, "program": 5)",
                             R"("type": "programChange")", R"("type": "pitchBend", "channel": 2)",
                             R"("type": "channelPressure")", R"("type": "note", "note": 60)"}) {
        CAPTURE(body);
        auto p = decodeStructural(message(body));
        REQUIRE(p.ok());
        const auto text = ProjectCodec::encode(p.value(), types());
        auto again = decodeStructural(text);
        REQUIRE(again.ok());
        CHECK(ProjectCodec::encode(again.value(), types()) == text);
    }
    CHECK(has(message("\"type\": \"pitchBend\", \"program\": 1"), "E_UNKNOWN_KEY"));

    for (const char* direction : {"in", "inout"}) {
        auto p = decodeStructural(replaced(kMinimal, R"("direction": "out")",
                                           std::string(R"("direction": ")") + direction + "\""));
        REQUIRE(p.ok());
        CHECK(ProjectCodec::encode(p.value(), types())
                  .find(std::string("\"direction\": \"") + direction + "\"") != std::string::npos);
    }

    auto stretch = decodeStructural(replaced(kMinimal, "\"contain\"", "\"stretch\""));
    REQUIRE(stretch.ok());
    CHECK(ProjectCodec::encode(stretch.value(), types()).find("\"stretch\"") != std::string::npos);

    const auto styled = replaced(
        kMinimal, "\"style\": {}",
        "\"style\": {\"color\": \"palette.a\", \"showValue\": true, \"font\": {\"size\": \"m\", "
        "\"weight\": \"bold\", \"family\": \"serif\"}, \"icon\": \"i\", \"variant\": \"v\", "
        "\"fillOrigin\": \"centre\", \"align\": \"left\", \"colorMode\": \"c\", \"dimmable\": "
        "true}");
    auto p = decodeStructural(styled);
    REQUIRE(p.ok());
    const auto text = ProjectCodec::encode(p.value(), types());
    for (const char* key : {"showValue", "family", "icon", "variant", "fillOrigin", "align",
                            "colorMode", "dimmable"}) {
        CHECK(text.find(key) != std::string::npos);
    }
    auto again = decodeStructural(text);
    REQUIRE(again.ok());
    CHECK(ProjectCodec::encode(again.value(), types()) == text);
}

TEST_CASE("storage: page background validation", "[unit][storage]") {
    const auto with = [](const std::string& body) {
        return replaced(kMinimal, "      \"name\": \"Page 1\",\n",
                        "      \"name\": \"Page 1\",\n      \"background\": {" + body + "},\n");
    };
    CHECK(codes(with("\"color\": \"#102030\", \"image\": \"AAECAw==\", \"fit\": \"stretch\", "
                     "\"dim\": 1"))
              .empty());
    CHECK(has(with("\"color\": \"red\""), "E_LENGTH"));
    CHECK(has(with("\"color\": \"#12345G\""), "E_PATTERN"));
    CHECK(has(with("\"image\": \"not base64!\""), "E_PATTERN"));
    CHECK(has(with("\"image\": \"AAE\""), "E_PATTERN"));
    CHECK(has(with("\"fit\": \"tile\""), "E_ENUM"));
    CHECK(has(with("\"dim\": 1.5"), "E_RANGE"));
    CHECK(has(with("\"dim\": \"x\""), "E_TYPE"));
    CHECK(has(with("\"blur\": 3"), "E_UNKNOWN_KEY"));
}
