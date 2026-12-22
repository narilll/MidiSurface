#pragma once

#include "ms/foundation/Result.h"

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace ms::storage {

// Device settings file of DATA_MODEL.md §9.2 (R2-01). Kept apart from routing::EndpointRef
// (storage may not depend on routing); the facade converts.
struct EndpointRef {
    std::string identifier;
    std::string name;
    friend bool operator==(const EndpointRef&, const EndpointRef&) = default;
};

struct PortEndpoints {
    std::optional<EndpointRef> input;
    std::optional<EndpointRef> output;
    friend bool operator==(const PortEndpoints&, const PortEndpoints&) = default;
};

struct DeviceSettings {
    std::optional<EndpointRef> defaultInput;
    std::optional<EndpointRef> defaultOutput;
    std::map<std::string, std::map<std::string, PortEndpoints>> projects;  // project id → port id →
    bool networkSessionEnabled = false;
    // Ids of the built-in projects already seeded into the library (UX-LIB-18); absent: a settings
    // file from before the key, where a non-empty library counts as having the first built-in.
    std::optional<std::vector<std::string>> seededProjects;
    // Haptic feedback on (absent: on) and the beat-repeat tempo in BPM (absent: 120; the facade
    // clamps to 20-300); written only when set.
    std::optional<bool> haptics;
    std::optional<int> repeatTempo;
    friend bool operator==(const DeviceSettings&, const DeviceSettings&) = default;
};

struct LoadedSettings {
    DeviceSettings settings;
    bool reset = false;  // the file was invalid and renamed aside; settings are the defaults
};

// Device settings persistence (port). Thread: main.
class SettingsStore {
public:
    SettingsStore() = default;
    SettingsStore(const SettingsStore&) = delete;
    SettingsStore& operator=(const SettingsStore&) = delete;
    SettingsStore(SettingsStore&&) = delete;
    SettingsStore& operator=(SettingsStore&&) = delete;
    virtual ~SettingsStore() = default;

    [[nodiscard]] virtual LoadedSettings load() = 0;  // missing file: defaults, reset false
    [[nodiscard]] virtual foundation::Result<void>
    save(const DeviceSettings& settings) = 0;  // atomic
};

// One JSON file; an invalid file is renamed to "settings.invalid-<UTC yyyymmddThhmmss>.json" next
// to it. The file's directory must exist.
class FileSettingsStore final : public SettingsStore {
public:
    explicit FileSettingsStore(std::filesystem::path file);

    [[nodiscard]] LoadedSettings load() override;
    [[nodiscard]] foundation::Result<void> save(const DeviceSettings& settings) override;

private:
    std::filesystem::path file_;
};

}  // namespace ms::storage
