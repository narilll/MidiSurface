#pragma once

#include "ms/application/AppFacade.h"
#include "ms/foundation/Geometry.h"
#include "ms/foundation/Result.h"
#include "ms/model/Project.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ms::presentation {

// The project library screen (WP-09). Every operation: Thread: main.
class LibraryModel {
public:
    explicit LibraryModel(application::AppFacade& facade);  // outlives the model
    ~LibraryModel();
    LibraryModel(const LibraryModel&) = delete;
    LibraryModel& operator=(const LibraryModel&) = delete;
    LibraryModel(LibraryModel&&) = delete;
    LibraryModel& operator=(LibraryModel&&) = delete;

    // One mark of a row's layout thumbnail (UX-LIB-02): a control of the first page, in the
    // page canvas scaled to 0-1 on both axes.
    struct Mark {
        enum class Shape : std::uint8_t { block, dot, bar };
        foundation::Rect rect;  // 0-1 of the canvas
        Shape shape = Shape::block;
        std::string colour;  // colour token, e.g. "palette.amber.base"
        friend bool operator==(const Mark&, const Mark&) = default;
    };

    struct Item {
        model::ProjectId id;
        std::string name;
        std::string modified;  // display text; "" when unknown
        bool builtIn = false;  // a seeded built-in (meta.author kBuiltinAuthor)
        std::string meta;      // "3 PAGES · 87 CONTROLS · CH 2"; "" when the file can't be read
        float aspect = 0;      // canvas width / height of the thumbnail; 0 = no thumbnail
        std::vector<Mark> thumbnail;
        friend bool operator==(const Item&, const Item&) = default;
    };

    void refresh();  // re-reads the list from the facade
    [[nodiscard]] const std::vector<Item>& items() const;
    [[nodiscard]] std::optional<std::string> lastError() const;
    [[nodiscard]] foundation::Result<void> open(std::size_t index, application::Mode target);
    [[nodiscard]] foundation::Result<void> create(std::string name);
    [[nodiscard]] foundation::Result<void> remove(std::size_t index);

    // Round 2 (R2-07). Indexes are into items().
    [[nodiscard]] foundation::Result<model::ProjectId>
    createUntitled();  // "Untitled", "Untitled 2"
    [[nodiscard]] foundation::Result<void> rename(std::size_t index, std::string_view name);
    [[nodiscard]] foundation::Result<std::size_t>
    restoreBuiltins();  // facade restoreBuiltinProjects
    [[nodiscard]] foundation::Result<model::ProjectId> duplicate(std::size_t index);
    [[nodiscard]] foundation::Result<application::ImportResult>
    importBytes(std::string_view bytes, application::ImportMode mode);
    [[nodiscard]] foundation::Result<std::string> exportBytes(std::size_t index);
    // The name with each of /\:*?"<>| replaced by '-', plus ".midisurface".
    [[nodiscard]] std::string exportFileName(std::size_t index) const;
    [[nodiscard]] std::optional<std::size_t> indexOf(const model::ProjectId& id) const;
    // Issue dialog lines (UX-LIB-13): "path: message" per issue, "(file)" for an empty path.
    [[nodiscard]] static std::vector<std::string> issueLines(const foundation::Error& error);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ms::presentation
