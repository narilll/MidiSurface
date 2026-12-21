#pragma once

#include "ms/application/AppFacade.h"
#include "ms/foundation/Result.h"
#include "ms/model/Project.h"

#include <cstddef>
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

    struct Item {
        model::ProjectId id;
        std::string name;
        std::string modified;  // display text; "" when unknown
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
    // The new-project menu rows (UX-LIB-05, UX-LIB-18) and what each creates; the name is
    // the template's, then "<name> 2", ... — the smallest free number.
    struct TemplateChoice {
        std::string label;
        std::string baseName;
        application::ProjectTemplate content;
    };
    [[nodiscard]] static const std::vector<TemplateChoice>& templateChoices();
    [[nodiscard]] foundation::Result<model::ProjectId> createFromTemplate(std::size_t choice);
    [[nodiscard]] foundation::Result<void> rename(std::size_t index, std::string_view name);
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
