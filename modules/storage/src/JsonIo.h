#pragma once

// Private helpers shared by the file stores and the codec (nlohmann/json stays inside storage).

#include "ms/foundation/Result.h"

#include <nlohmann/json.hpp>

#include <array>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace ms::storage::io {

inline std::string_view stripBom(std::string_view s) {
    if (s.size() >= 3 && s.starts_with("\xEF\xBB\xBF")) {
        s.remove_prefix(3);
    }
    return s;
}

inline std::string escapePointer(std::string_view key) {
    std::string out;
    for (const char c : key) {
        if (c == '~') {
            out += "~0";
        } else if (c == '/') {
            out += "~1";
        } else {
            out += c;
        }
    }
    return out;
}

// JSON Pointer of the first key that repeats inside one object (DATA_MODEL.md §1, E_DUPLICATE_KEY).
// Call on text that already parsed.
inline std::optional<std::string> findDuplicateKey(std::string_view json) {
    struct Frame {
        std::string ptr;
        bool array = false;
        std::size_t next = 0;
        std::set<std::string> keys;
        std::string key;
    };
    std::vector<Frame> stack;
    std::optional<std::string> dup;
    using Ev = nlohmann::json::parse_event_t;
    auto cb = [&](int, Ev ev, nlohmann::json& v) {
        if (ev == Ev::object_start || ev == Ev::array_start) {
            std::string ptr;
            if (!stack.empty()) {
                auto& top = stack.back();
                ptr = top.ptr + "/" +
                      (top.array ? std::to_string(top.next++) : escapePointer(top.key));
            }
            stack.push_back({ptr, ev == Ev::array_start, 0, {}, {}});
        } else if (ev == Ev::object_end || ev == Ev::array_end) {
            stack.pop_back();
        } else if (ev == Ev::key) {
            auto& top = stack.back();
            top.key = v.get<std::string>();
            if (!top.keys.insert(top.key).second && !dup) {
                dup = top.ptr + "/" + escapePointer(top.key);
            }
        } else if (!stack.empty() && stack.back().array) {
            ++stack.back().next;
        }
        return true;
    };
    [[maybe_unused]] const auto parsed = nlohmann::json::parse(json.begin(), json.end(), cb, false);
    return dup;
}

inline std::optional<std::string> readFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return std::nullopt;
    }
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

inline std::string utcNow(const char* format) {
    const auto sec = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    const auto day = std::chrono::floor<std::chrono::days>(sec);
    const std::chrono::year_month_day ymd{day};
    const std::chrono::hh_mm_ss hms{sec - day};
    std::tm tm{};
    tm.tm_year = static_cast<int>(ymd.year()) - 1900;
    tm.tm_mon = static_cast<int>(static_cast<unsigned>(ymd.month())) - 1;
    tm.tm_mday = static_cast<int>(static_cast<unsigned>(ymd.day()));
    tm.tm_hour = static_cast<int>(hms.hours().count());
    tm.tm_min = static_cast<int>(hms.minutes().count());
    tm.tm_sec = static_cast<int>(hms.seconds().count());
    std::array<char, 32> buf{};
    static_cast<void>(std::strftime(buf.data(), buf.size(), format, &tm));
    return buf.data();
}

// Temporary file, then rename (REQ-DATA-015).
inline foundation::Result<void> writeAtomic(const std::filesystem::path& target,
                                            const std::string& text) {
    namespace fs = std::filesystem;
    auto temp = target;
    temp += ".tmp";
    auto fail = [&](const char* code, const char* msg, const fs::path& p) {
        std::error_code ignore;
        fs::remove(temp, ignore);
        return foundation::Result<void>(
            foundation::Error{foundation::ErrorCategory::io, code, msg, p.string(), {}});
    };
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
        out.flush();
        if (!out) {
            return fail("storage.io.write_failed", "cannot write the file", temp);
        }
    }
    std::error_code ec;
    fs::rename(temp, target, ec);
    if (ec) {
        return fail("storage.io.rename_failed", "cannot replace the file", target);
    }
    return {};
}

}  // namespace ms::storage::io
