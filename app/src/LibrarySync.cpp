#include "LibrarySync.h"

#include "ms/storage/ExchangeSync.h"

#include <utility>

namespace ms::app {

namespace {
constexpr int kIntervalMs = 5000;
}

LibrarySync::LibrarySync(Folders folders, storage::ExchangeLock& lock,
                         const registry::ControlTypeRegistry& types,
                         std::function<std::optional<model::ProjectId>()> openProject,
                         std::function<void()> appChanged)
    : folders_(std::move(folders)), lock_(lock), types_(types),
      openProject_(std::move(openProject)), appChanged_(std::move(appChanged)) {}

LibrarySync::~LibrarySync() { stopTimer(); }

void LibrarySync::run() {
    const auto result = storage::syncExchange(folders_.app, folders_.exchange, folders_.ledger,
                                              lock_, openProject_(), types_);
    if (!result.ok()) {
        DBG("library sync failed: " << result.error().message);  // tried again at the next moment
        return;
    }
    if (result.value().changedApp) {
        appChanged_();
    }
}

void LibrarySync::start() { startTimer(kIntervalMs); }

void LibrarySync::stop() { stopTimer(); }

}  // namespace ms::app
