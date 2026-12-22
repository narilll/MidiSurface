#pragma once

#include "ms/foundation/Result.h"
#include "ms/model/Project.h"

#include <filesystem>
#include <map>
#include <optional>
#include <string>

namespace ms::storage {

// Runtime values and current page of one project, DATA_MODEL.md §9.1 (R2-01).
struct RuntimeState {
    std::optional<std::string> currentPage;                       // page id
    std::map<std::string, std::map<std::string, double>> values;  // control id → channel → 0-1
    std::map<std::string, int>
        octaves;  // control id → octave (keyboard) or bank (padGrid) shift, non-zero only
    friend bool operator==(const RuntimeState&, const RuntimeState&) = default;
};

// Runtime state persistence (port). Thread: main.
class RuntimeStateStore {
public:
    RuntimeStateStore() = default;
    RuntimeStateStore(const RuntimeStateStore&) = delete;
    RuntimeStateStore& operator=(const RuntimeStateStore&) = delete;
    RuntimeStateStore(RuntimeStateStore&&) = delete;
    RuntimeStateStore& operator=(RuntimeStateStore&&) = delete;
    virtual ~RuntimeStateStore() = default;

    [[nodiscard]] virtual RuntimeState load(const model::ProjectId& id) = 0;  // any problem: empty
    [[nodiscard]] virtual foundation::Result<void> save(const model::ProjectId& id,
                                                        const RuntimeState& state) = 0;
    virtual void remove(const model::ProjectId& id) = 0;  // missing: nothing happens
};

// Files "<directory>/<projectId>.state.json"; `directory` must exist.
class FileRuntimeStateStore final : public RuntimeStateStore {
public:
    explicit FileRuntimeStateStore(std::filesystem::path directory);

    [[nodiscard]] RuntimeState load(const model::ProjectId& id) override;
    [[nodiscard]] foundation::Result<void> save(const model::ProjectId& id,
                                                const RuntimeState& state) override;
    void remove(const model::ProjectId& id) override;

private:
    std::filesystem::path directory_;
};

}  // namespace ms::storage
