#pragma once

#include "ms/foundation/Logger.h"

#include <mutex>
#include <string>
#include <vector>

namespace ms::foundation {

// Test double: keeps every (level, message) in call order. Safe to call from several threads.
class RecordingLogger final : public Logger {
public:
    struct Entry {
        LogLevel level;
        std::string message;
        friend bool operator==(const Entry&, const Entry&) = default;
    };

    void log(LogLevel level, std::string_view message) override {
        const std::scoped_lock lock(mutex_);
        entries_.push_back(Entry{level, std::string{message}});
    }

    [[nodiscard]] std::vector<Entry> entries() const {
        const std::scoped_lock lock(mutex_);
        return entries_;
    }

private:
    mutable std::mutex mutex_;
    std::vector<Entry> entries_;
};

}  // namespace ms::foundation
