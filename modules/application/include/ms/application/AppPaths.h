#pragma once

#include <filesystem>

namespace ms::application {

// Data directories (port, ARCHITECTURE.md §7.3). Thread: any; immutable after construction.
class AppPaths {
public:
    AppPaths() = default;
    AppPaths(const AppPaths&) = delete;
    AppPaths& operator=(const AppPaths&) = delete;
    AppPaths(AppPaths&&) = delete;
    AppPaths& operator=(AppPaths&&) = delete;
    virtual ~AppPaths() = default;

    [[nodiscard]] virtual std::filesystem::path projectsDirectory() const = 0;
    [[nodiscard]] virtual std::filesystem::path stateDirectory() const = 0;
    [[nodiscard]] virtual std::filesystem::path settingsDirectory() const = 0;
    [[nodiscard]] virtual std::filesystem::path logsDirectory() const = 0;
};

}  // namespace ms::application
