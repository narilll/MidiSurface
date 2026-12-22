#include "ms/storage/ExchangeSync.h"

#include "JsonIo.h"

#include "ms/model/Operations.h"
#include "ms/storage/ProjectCodec.h"

#include <algorithm>
#include <charconv>
#include <set>
#include <utility>

namespace ms::storage {

namespace {

namespace fs = std::filesystem;

constexpr const char* kExt = ".midisurface";

std::string hex(std::uint64_t v) {
    char buf[17];
    const auto r = std::to_chars(buf, buf + 16, v, 16);
    return {buf, r.ptr};
}

std::optional<std::uint64_t> unhex(const std::string& s) {
    std::uint64_t v = 0;
    const auto r = std::from_chars(s.data(), s.data() + s.size(), v, 16);
    if (s.empty() || r.ec != std::errc{} || r.ptr != s.data() + s.size()) {
        return std::nullopt;
    }
    return v;
}

bool idChar(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' ||
           c == '-';
}

// Project ids found as "<id>.midisurface" in `dir`; false when the folder cannot be listed.
// `found` counts the ids of this folder.
bool collectIds(const fs::path& dir, std::set<std::string>& ids, std::size_t& found) {
    std::error_code ec;
    found = 0;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        const auto stem = it->path().stem().string();
        if (it->path().extension() == kExt && !stem.empty() && stem.size() <= 64 &&
            std::all_of(stem.begin(), stem.end(), idChar)) {
            ids.insert(stem);
            ++found;
        }
    }
    return !ec;
}

using Hash = std::optional<std::uint64_t>;

// The state of one pass; every side effect goes through here so a failure leaves L untouched.
struct Pass {
    fs::path a;
    fs::path e;
    const registry::ControlTypeRegistry& types;
    ExchangeLedger ledger;
    SyncReport report;

    fs::path file(const fs::path& dir, const std::string& id) const { return dir / (id + kExt); }

    // Copies `bytes` to `dir/<id>`, or removes the file when `bytes` is empty (a deletion).
    bool put(const fs::path& dir, const std::string& id, const std::optional<std::string>& bytes) {
        const auto path = file(dir, id);
        if (bytes) {
            std::error_code ignore;
            fs::create_directories(dir, ignore);  // a replica folder that vanished comes back
            return io::writeAtomic(path, *bytes).ok();
        }
        std::error_code ec;
        fs::remove(path, ec);
        return !ec;
    }

    void setLedger(const std::string& id, Hash h) {
        if (h) {
            ledger[id] = *h;
        } else {
            ledger.erase(id);
        }
    }

    void one(const std::string& id) {
        const auto pa = file(a, id);
        const auto pe = file(e, id);
        const auto ra = readExchangeFile(pa);
        const auto re = readExchangeFile(pe);
        if (ra.state == FileRead::State::unreadable || re.state == FileRead::State::unreadable) {
            report.skipped.push_back(id);  // never treated as a deletion
            return;
        }
        const std::optional<std::string> ba =
            ra.state == FileRead::State::present ? std::optional{ra.bytes} : std::nullopt;
        const std::optional<std::string> be =
            re.state == FileRead::State::present ? std::optional{re.bytes} : std::nullopt;
        const Hash ha = ba ? Hash{fnv1a64(*ba)} : std::nullopt;
        const Hash he = be ? Hash{fnv1a64(*be)} : std::nullopt;
        const auto it = ledger.find(id);
        const Hash hl = it == ledger.end() ? std::nullopt : Hash{it->second};

        if (ha == he) {  // row 1: only the ledger is fixed
            setLedger(id, ha);
        } else if (ha == hl) {  // row 2: E changed (a deletion included)
            if (put(a, id, be)) {
                setLedger(id, he);
                report.changedApp = true;
            } else {
                report.skipped.push_back(id);
            }
        } else if (he == hl) {  // row 3: A changed
            if (put(e, id, ba)) {
                setLedger(id, ha);
                report.changedExchange = true;
            } else {
                report.skipped.push_back(id);
            }
        } else if (!ba) {  // row 4, A deleted and E edited: the edit wins
            if (put(a, id, be)) {
                setLedger(id, he);
                report.changedApp = true;
            } else {
                report.skipped.push_back(id);
            }
        } else if (!be) {  // row 4, E deleted and A edited
            if (put(e, id, ba)) {
                setLedger(id, ha);
                report.changedExchange = true;
            } else {
                report.skipped.push_back(id);
            }
        } else {
            conflict(id, *ba, *be, *ha);
        }
    }

    // Both sides edited: A keeps the id; E's version becomes "<name> (AUM)" under a new id on both
    // sides. Order: the copy first, then the overwrite, so a crash in between loses nothing (the
    // next pass sees the same conflict and may make a second copy).
    void conflict(const std::string& id, const std::string& bytesA, const std::string& bytesE,
                  std::uint64_t hashA) {
        auto decoded = ProjectCodec::decode(bytesE, types);
        if (!decoded.ok()) {
            report.skipped.push_back(id);  // E's file is unreadable: keep both files as they are
            return;
        }
        auto copy = std::move(decoded).value().project;
        copy.id = model::newProjectId();
        copy.meta.name += " (AUM)";
        const auto copyBytes = ProjectCodec::encode(copy, types);
        const auto copyId = copy.id.value();
        if (!put(a, copyId, copyBytes) || !put(e, copyId, copyBytes) || !put(e, id, bytesA)) {
            report.skipped.push_back(id);
            return;
        }
        setLedger(copyId, fnv1a64(copyBytes));
        setLedger(id, hashA);
        ++report.conflicts;
        report.changedApp = report.changedExchange = true;
    }
};

}  // namespace

std::uint64_t fnv1a64(std::string_view bytes) {
    std::uint64_t h = 14695981039346656037ULL;
    for (const char c : bytes) {
        h ^= static_cast<unsigned char>(c);
        h *= 1099511628211ULL;
    }
    return h;
}

FileRead readExchangeFile(const fs::path& file) {
    FileRead out;
    std::error_code ec;
    const auto status = fs::status(file, ec);
    if (status.type() == fs::file_type::not_found || ec == std::errc::no_such_file_or_directory ||
        ec == std::errc::not_a_directory) {
        return out;
    }
    auto bytes = ec ? std::nullopt : io::readFile(file);
    if (!bytes) {
        out.state = FileRead::State::unreadable;
        return out;
    }
    out.state = FileRead::State::present;
    out.bytes = std::move(*bytes);
    return out;
}

std::optional<std::uint64_t> hashFile(const fs::path& file) {
    const auto read = readExchangeFile(file);
    return read.state == FileRead::State::present ? Hash{fnv1a64(read.bytes)} : std::nullopt;
}

ExchangeLedger loadLedger(const fs::path& file) {
    ExchangeLedger out;
    const auto text = io::readFile(file);
    if (!text) {
        return out;
    }
    const auto json = nlohmann::json::parse(io::stripBom(*text), nullptr, false);
    if (!json.is_object() || !json.contains("hashes") || !json["hashes"].is_object()) {
        return out;
    }
    for (const auto& [id, value] : json["hashes"].items()) {
        if (const auto h = value.is_string() ? unhex(value.get<std::string>()) : std::nullopt) {
            out[id] = *h;
        }
    }
    return out;
}

foundation::Result<void> saveLedger(const fs::path& file, const ExchangeLedger& ledger) {
    nlohmann::json hashes = nlohmann::json::object();
    for (const auto& [id, h] : ledger) {
        hashes[id] = hex(h);
    }
    const nlohmann::json json{{"version", 1}, {"hashes", hashes}};
    return io::writeAtomic(file, json.dump(2) + "\n");
}

foundation::Result<SyncReport> syncExchange(const fs::path& app, const fs::path& exchange,
                                            const fs::path& ledgerFile, ExchangeLock& lock,
                                            const std::optional<model::ProjectId>& skipId,
                                            const registry::ControlTypeRegistry& types) {
    const ExchangeGuard guard(lock);
    if (!guard.ok()) {
        return guard.error();
    }
    Pass pass{app, exchange, types, loadLedger(ledgerFile), {}};
    const auto before = pass.ledger;

    std::set<std::string> ids;
    std::size_t inApp = 0;
    std::size_t inExchange = 0;
    const bool appListed = collectIds(app, ids, inApp);
    const bool exchangeListed = collectIds(exchange, ids, inExchange);
    const bool listed = appListed && exchangeListed;
    // A replica that is gone or empty while the ledger knows several projects is more likely a
    // reset container than a user deleting everything: merge as with a lost ledger.
    const bool replicaLost = !listed || (before.size() >= 2 && (inApp == 0 || inExchange == 0));
    if (replicaLost) {
        pass.ledger.clear();
    }
    for (const auto& entry : before) {
        ids.insert(entry.first);
    }
    for (const auto& id : ids) {
        if (skipId && skipId->value() == id) {
            continue;
        }
        pass.one(id);
    }
    if (replicaLost) {  // ids left alone keep what the ledger knew of them
        auto keep = pass.report.skipped;
        if (skipId) {
            keep.push_back(skipId->value());
        }
        for (const auto& id : keep) {
            if (const auto it = before.find(id); it != before.end()) {
                pass.ledger[id] = it->second;
            }
        }
    }
    if (pass.ledger != before) {  // L last
        if (const auto saved = saveLedger(ledgerFile, pass.ledger); !saved.ok()) {
            return saved.error();
        }
    }
    return pass.report;
}

}  // namespace ms::storage
