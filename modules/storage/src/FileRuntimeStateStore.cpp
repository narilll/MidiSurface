#include "JsonIo.h"

#include "ms/storage/ProjectCodec.h"
#include "ms/storage/RuntimeStateStore.h"

#include <algorithm>
#include <utility>

namespace ms::storage {

namespace {

using J = nlohmann::ordered_json;
namespace fs = std::filesystem;

constexpr const char* kFormat = "midisurface.state";
constexpr int kMaxOctave = 10;  // ten octaves span every note; the engine clamps further

// Same character set as the project file names (DATA_MODEL.md §1); anything else is "no file".
bool safeId(const std::string& id) {
    return !id.empty() && id.size() <= 64 && std::all_of(id.begin(), id.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
               c == '_' || c == '-';
    });
}

std::optional<RuntimeState> parse(std::string_view text, const std::string& projectId) {
    text = io::stripBom(text);
    const J doc = J::parse(text.begin(), text.end(), nullptr, false);
    if (doc.is_discarded() || !doc.is_object() || io::findDuplicateKey(text)) {
        return std::nullopt;
    }
    for (const auto& [k, v] : doc.items()) {
        if (k != "format" && k != "schemaVersion" && k != "projectId" && k != "savedAt" &&
            k != "currentPage" && k != "values" && k != "octaves") {
            return std::nullopt;
        }
    }
    if (!doc.contains("format") || doc["format"] != kFormat || !doc.contains("schemaVersion") ||
        !doc["schemaVersion"].is_number_integer() || doc["schemaVersion"].get<int>() != 1 ||
        !doc.contains("projectId") || doc["projectId"] != projectId || !doc.contains("savedAt") ||
        !doc["savedAt"].is_string() || !doc.contains("values") || !doc["values"].is_object()) {
        return std::nullopt;
    }
    RuntimeState s;
    if (const auto cp = doc.find("currentPage"); cp != doc.end()) {
        if (!cp->is_string()) {
            return std::nullopt;
        }
        s.currentPage = cp->get<std::string>();
    }
    for (const auto& [control, channels] : doc["values"].items()) {
        if (!channels.is_object()) {
            return std::nullopt;
        }
        auto& out = s.values[control];
        for (const auto& [channel, v] : channels.items()) {
            if (!v.is_number()) {
                return std::nullopt;
            }
            out[channel] = std::clamp(v.get<double>(), 0.0, 1.0);
        }
    }
    if (const auto oct = doc.find("octaves"); oct != doc.end()) {
        if (!oct->is_object()) {
            return std::nullopt;
        }
        for (const auto& [control, v] : oct->items()) {
            if (!v.is_number_integer()) {
                return std::nullopt;
            }
            s.octaves[control] = std::clamp(v.get<int>(), -kMaxOctave, kMaxOctave);
        }
    }
    return s;
}

}  // namespace

FileRuntimeStateStore::FileRuntimeStateStore(std::filesystem::path directory)
    : directory_(std::move(directory)) {}

RuntimeState FileRuntimeStateStore::load(const model::ProjectId& id) {
    if (!safeId(id.value())) {
        return {};
    }
    const auto text = io::readFile(directory_ / (id.value() + ".state.json"));
    if (!text) {
        return {};
    }
    return parse(*text, id.value()).value_or(RuntimeState{});
}

foundation::Result<void> FileRuntimeStateStore::save(const model::ProjectId& id,
                                                     const RuntimeState& state) {
    if (!safeId(id.value())) {
        return foundation::Error{foundation::ErrorCategory::validation,
                                 "storage.invalid_id",
                                 "project id '" + id.value() + "' cannot be a file name",
                                 "/id",
                                 {}};
    }
    J doc = J::object();
    doc["format"] = kFormat;
    doc["schemaVersion"] = 1;
    doc["projectId"] = id.value();
    doc["savedAt"] = io::utcNow("%Y-%m-%dT%H:%M:%SZ");
    if (state.currentPage) {
        doc["currentPage"] = *state.currentPage;
    }
    J values = J::object();
    for (const auto& [control, channels] : state.values) {
        J c = J::object();
        for (const auto& [channel, v] : channels) {
            c[channel] = v;
        }
        values[control] = std::move(c);
    }
    doc["values"] = std::move(values);
    if (!state.octaves.empty()) {
        J octaves = J::object();
        for (const auto& [control, shift] : state.octaves) {
            octaves[control] = shift;
        }
        doc["octaves"] = std::move(octaves);
    }
    return io::writeAtomic(directory_ / (id.value() + ".state.json"), doc.dump(2) + "\n");
}

void FileRuntimeStateStore::remove(const model::ProjectId& id) {
    if (!safeId(id.value())) {
        return;
    }
    std::error_code ignore;
    fs::remove(directory_ / (id.value() + ".state.json"), ignore);
}

}  // namespace ms::storage
