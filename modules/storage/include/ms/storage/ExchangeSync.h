#pragma once

#include "ms/foundation/Result.h"
#include "ms/model/Project.h"
#include "ms/registry/ControlTypeRegistry.h"
#include "ms/storage/ExchangeLock.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ms::storage {

// FNV-1a 64 bit over raw bytes: the change detector of the exchange sync (not a security hash).
[[nodiscard]] std::uint64_t fnv1a64(std::string_view bytes);
// Hash of the file's bytes; nullopt when the file is missing or unreadable ("missing" is a value).
[[nodiscard]] std::optional<std::uint64_t> hashFile(const std::filesystem::path& file);

// A file read that tells "not there" from "cannot be read": only the first may mean a deletion.
struct FileRead {
    enum class State { present, missing, unreadable };
    State state = State::missing;
    std::string bytes;  // only when present
};
[[nodiscard]] FileRead readExchangeFile(const std::filesystem::path& file);

// Ledger: project id -> hash of the file bytes at the last sync. An id not in it was missing.
using ExchangeLedger = std::map<std::string, std::uint64_t>;
// A missing or unreadable ledger file is an empty ledger (the safe direction: nothing is deleted).
[[nodiscard]] ExchangeLedger loadLedger(const std::filesystem::path& file);
// Temp file + rename.
[[nodiscard]] foundation::Result<void> saveLedger(const std::filesystem::path& file,
                                                  const ExchangeLedger& ledger);

struct SyncReport {
    bool changedApp = false;       // a file of A was written or removed
    bool changedExchange = false;  // a file of E was written or removed
    std::size_t conflicts = 0;     // conflict copies made
    // Ids left alone this pass (unreadable file, failed write); they are tried again next pass.
    std::vector<std::string> skipped;
};

// Three-way merge of the app library `app` (A) and the exchange library `exchange` (E) against the
// ledger file (L) under `lock` (design auv3-design.md §4). `skipId` (the project open in the app)
// is left alone. A side whose folder is missing or cannot be listed, or is empty while the ledger
// lists two or more projects, looks like a lost replica: that pass propagates no deletions (copies
// and merges only, as with a lost ledger). A file that cannot be read is skipped, never "missing".
// Fails only when the lock or the ledger cannot be used. Thread: main.
[[nodiscard]] foundation::Result<SyncReport>
syncExchange(const std::filesystem::path& app, const std::filesystem::path& exchange,
             const std::filesystem::path& ledgerFile, ExchangeLock& lock,
             const std::optional<model::ProjectId>& skipId,
             const registry::ControlTypeRegistry& types);

}  // namespace ms::storage
