#include "JsonIo.h"

#include "ms/storage/ProjectCodec.h"
#include "ms/storage/SettingsStore.h"

#include <algorithm>
#include <initializer_list>
#include <utility>

namespace ms::storage {

namespace {

using J = nlohmann::ordered_json;
namespace fs = std::filesystem;

constexpr const char* kFormat = "midisurface.settings";

bool onlyKeys(const J& o, std::initializer_list<const char*> keys) {
    if (!o.is_object()) {
        return false;
    }
    for (const auto& [k, v] : o.items()) {
        bool known = false;
        for (const char* allowed : keys) {
            known = known || k == allowed;
        }
        if (!known) {
            return false;
        }
    }
    return true;
}

// null or {identifier, name}; nullopt = invalid.
std::optional<std::optional<EndpointRef>> readRef(const J& v) {
    if (v.is_null()) {
        return std::optional<EndpointRef>{};
    }
    if (!onlyKeys(v, {"identifier", "name"}) || !v.contains("identifier") || !v.contains("name") ||
        !v["identifier"].is_string() || !v["name"].is_string()) {
        return std::nullopt;
    }
    return std::optional<EndpointRef>{
        EndpointRef{v["identifier"].get<std::string>(), v["name"].get<std::string>()}};
}

J writeRef(const std::optional<EndpointRef>& r) {
    if (!r) {
        return nullptr;
    }
    return J{{"identifier", r->identifier}, {"name", r->name}};
}

// Silenced: field-by-field tolerant read of the settings document
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
std::optional<DeviceSettings> parse(std::string_view text) {
    text = io::stripBom(text);
    const J doc = J::parse(text.begin(), text.end(), nullptr, false);
    if (doc.is_discarded() || io::findDuplicateKey(text)) {
        return std::nullopt;
    }
    if (!onlyKeys(doc,
                  {"format", "schemaVersion", "defaultEndpoints", "projects", "preferences"})) {
        return std::nullopt;
    }
    if (!doc.contains("format") || doc["format"] != kFormat || !doc.contains("schemaVersion") ||
        !doc["schemaVersion"].is_number_integer() ||
        doc["schemaVersion"].get<std::int64_t>() != kCurrentSchemaVersion) {  // older: none exist
        return std::nullopt;
    }

    DeviceSettings s;
    if (const auto d = doc.find("defaultEndpoints"); d != doc.end()) {
        if (!onlyKeys(*d, {"input", "output"})) {
            return std::nullopt;
        }
        if (d->contains("input")) {
            const auto r = readRef((*d)["input"]);
            if (!r) {
                return std::nullopt;
            }
            s.defaultInput = *r;
        }
        if (d->contains("output")) {
            const auto r = readRef((*d)["output"]);
            if (!r) {
                return std::nullopt;
            }
            s.defaultOutput = *r;
        }
    }
    if (const auto pr = doc.find("projects"); pr != doc.end()) {
        if (!pr->is_object()) {
            return std::nullopt;
        }
        for (const auto& [id, proj] : pr->items()) {
            if (!onlyKeys(proj, {"ports"}) || !proj.contains("ports") ||
                !proj["ports"].is_object()) {
                return std::nullopt;
            }
            auto& ports = s.projects[id];
            for (const auto& [portId, ep] : proj["ports"].items()) {
                if (!onlyKeys(ep, {"input", "output"})) {
                    return std::nullopt;
                }
                PortEndpoints pe;
                if (ep.contains("input")) {
                    const auto r = readRef(ep["input"]);
                    if (!r) {
                        return std::nullopt;
                    }
                    pe.input = *r;
                }
                if (ep.contains("output")) {
                    const auto r = readRef(ep["output"]);
                    if (!r) {
                        return std::nullopt;
                    }
                    pe.output = *r;
                }
                ports[portId] = std::move(pe);
            }
        }
    }
    if (const auto pf = doc.find("preferences"); pf != doc.end()) {
        if (!onlyKeys(*pf, {"networkSessionEnabled", "seededProjects", "haptics", "repeatTempo"})) {
            return std::nullopt;
        }
        if (pf->contains("networkSessionEnabled")) {
            if (!(*pf)["networkSessionEnabled"].is_boolean()) {
                return std::nullopt;
            }
            s.networkSessionEnabled = (*pf)["networkSessionEnabled"].get<bool>();
        }
        if (pf->contains("haptics")) {
            if (!(*pf)["haptics"].is_boolean()) {
                return std::nullopt;
            }
            s.haptics = (*pf)["haptics"].get<bool>();
        }
        if (pf->contains("repeatTempo")) {
            if (!(*pf)["repeatTempo"].is_number_integer()) {
                return std::nullopt;
            }
            s.repeatTempo = (*pf)["repeatTempo"].get<int>();
        }
        if (pf->contains("seededProjects")) {
            const auto& a = (*pf)["seededProjects"];
            if (!a.is_array() ||
                !std::all_of(a.begin(), a.end(), [](const J& e) { return e.is_string(); })) {
                return std::nullopt;
            }
            s.seededProjects = a.get<std::vector<std::string>>();
        }
    }
    return s;
}

}  // namespace

FileSettingsStore::FileSettingsStore(std::filesystem::path file) : file_(std::move(file)) {}

LoadedSettings FileSettingsStore::load() {
    const auto text = io::readFile(file_);
    if (!text) {
        return {};
    }
    if (auto s = parse(*text)) {
        return {std::move(*s), false};
    }
    auto aside =
        file_.parent_path() / ("settings.invalid-" + io::utcNow("%Y%m%dT%H%M%S") + ".json");
    std::error_code
        ignore;  // ponytail: a failed rename still returns defaults; the next save replaces it
    fs::rename(file_, aside, ignore);
    return {{}, true};
}

foundation::Result<void> FileSettingsStore::save(const DeviceSettings& settings) {
    J doc = J::object();
    doc["format"] = kFormat;
    doc["schemaVersion"] = kCurrentSchemaVersion;
    doc["defaultEndpoints"] = {{"input", writeRef(settings.defaultInput)},
                               {"output", writeRef(settings.defaultOutput)}};
    J projects = J::object();
    for (const auto& [id, ports] : settings.projects) {
        J p = J::object();
        for (const auto& [portId, ep] : ports) {
            p[portId] = {{"input", writeRef(ep.input)}, {"output", writeRef(ep.output)}};
        }
        projects[id] = {{"ports", std::move(p)}};
    }
    doc["projects"] = std::move(projects);
    doc["preferences"] = {{"networkSessionEnabled", settings.networkSessionEnabled}};
    if (settings.seededProjects) {
        doc["preferences"]["seededProjects"] = *settings.seededProjects;
    }
    if (settings.haptics) {
        doc["preferences"]["haptics"] = *settings.haptics;
    }
    if (settings.repeatTempo) {
        doc["preferences"]["repeatTempo"] = *settings.repeatTempo;
    }
    return io::writeAtomic(file_, doc.dump(2) + "\n");
}

}  // namespace ms::storage
