#pragma once

#include "ms/model/Project.h"
#include "ms/registry/ControlTypeRegistry.h"
#include "ms/storage/ExchangeLock.h"

#include <juce_events/juce_events.h>

#include <filesystem>
#include <functional>
#include <optional>

namespace ms::app {

// Runs storage::syncExchange between the app library and the App Group exchange folder (design
// auv3-design.md §4): `run()` is one pass, `start()` repeats it every 5 s until `stop()`. A pass
// is synchronous and holds the lock only inside it. Thread: main.
class LibrarySync final : private juce::Timer {
public:
    struct Folders {
        std::filesystem::path app;       // Documents/MidiSurface/Projects
        std::filesystem::path exchange;  // <group>/Exchange/Projects
        std::filesystem::path ledger;    // State/exchange-ledger.json
    };
    LibrarySync(Folders folders, storage::ExchangeLock& lock,
                const registry::ControlTypeRegistry& types,
                std::function<std::optional<model::ProjectId>()> openProject,
                std::function<void()> appChanged);
    ~LibrarySync() override;
    LibrarySync(const LibrarySync&) = delete;
    LibrarySync& operator=(const LibrarySync&) = delete;
    LibrarySync(LibrarySync&&) = delete;
    LibrarySync& operator=(LibrarySync&&) = delete;

    void run();
    void start();
    void stop();

private:
    void timerCallback() override { run(); }

    Folders folders_;
    storage::ExchangeLock& lock_;
    const registry::ControlTypeRegistry& types_;
    std::function<std::optional<model::ProjectId>()> openProject_;
    std::function<void()> appChanged_;
};

}  // namespace ms::app
