// The AUv3 plug-in, without a host (design auv3-design.md §9 row P3): the processor is driven
// directly with a MidiBuffer and a fake AudioPlayHead, as the JUCE wrapper would drive it. Needs a
// GUI session like CompositionRootTest.

#include "plugin/PluginProcessor.h"

#include "ManualClock.h"
#include "plugin/PluginEditor.h"

#include "ms/application/AppPaths.h"
#include "ms/controls/NoteGeometry.h"
#include "ms/editing/Commands.h"
#include "ms/storage/ExchangeSync.h"
#include "ms/storage/FileProjectRepository.h"
#include "ms/storage/SettingsStore.h"

#include <CoreFoundation/CoreFoundation.h>
#include <catch2/catch_test_macros.hpp>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_events/juce_events.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <memory>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace ms;
using app::PluginProcessor;
namespace fs = std::filesystem;

namespace {

class TempPaths final : public application::AppPaths {
public:
    explicit TempPaths(fs::path root) : root_(std::move(root)) {
        for (const auto* name : {"Projects", "State", "Settings", "Logs"}) {
            fs::create_directories(root_ / name);
        }
    }
    [[nodiscard]] fs::path projectsDirectory() const override { return root_ / "Projects"; }
    [[nodiscard]] fs::path stateDirectory() const override { return root_ / "State"; }
    [[nodiscard]] fs::path settingsDirectory() const override { return root_ / "Settings"; }
    [[nodiscard]] fs::path logsDirectory() const override { return root_ / "Logs"; }

private:
    fs::path root_;
};

// A unique scratch directory, removed at the end (concurrent test processes share the temp dir).
struct Scratch {
    Scratch()
        : dir(fs::temp_directory_path() /
              ("ms-plugin-test-" + std::to_string(std::random_device{}()))) {
        fs::create_directories(dir);
    }
    ~Scratch() {
        std::error_code ignore;
        fs::remove_all(dir, ignore);
    }
    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;
    fs::path dir;
};

struct FakePlayHead final : juce::AudioPlayHead {
    juce::Optional<PositionInfo> getPosition() const override { return info; }
    void set(bool playing, double ppq, double bpm) {
        PositionInfo p;
        p.setIsPlaying(playing);
        p.setPpqPosition(ppq);
        p.setBpm(bpm);
        info = p;
    }
    juce::Optional<PositionInfo> info;
};

using Bytes = std::vector<std::uint8_t>;

juce::MidiBuffer buffer(const std::vector<Bytes>& messages) {
    juce::MidiBuffer b;
    for (const auto& m : messages) {
        b.addEvent(m.data(), static_cast<int>(m.size()), 0);
    }
    return b;
}

// One render block; returns the MIDI the processor wrote.
std::vector<Bytes> block(PluginProcessor& p, const std::vector<Bytes>& in = {}, int samples = 512) {
    auto midi = buffer(in);
    juce::AudioBuffer<float> audio(0, samples);
    p.processBlock(audio, midi);
    std::vector<Bytes> out;
    for (const auto meta : midi) {
        CHECK(meta.samplePosition == 0);
        out.emplace_back(meta.data, meta.data + meta.numBytes);
    }
    return out;
}

// JUCE's modal loops are off in this build; its message queue and timers are sources of the main
// CFRunLoop on macOS, so running that delivers async updates and timer callbacks.
void pump(int ms) { CFRunLoopRunInMode(kCFRunLoopDefaultMode, ms / 1000.0, false); }

std::unique_ptr<PluginProcessor> fallbackProcessor(const fs::path& root) {
    auto p = std::make_unique<PluginProcessor>(fs::path{}, std::make_unique<TempPaths>(root));
    p->prepareToPlay(48000.0, 512);
    return p;
}

std::unique_ptr<PluginProcessor> sharedProcessor(const fs::path& group) {
    auto p = std::make_unique<PluginProcessor>(group);
    p->prepareToPlay(48000.0, 512);
    return p;
}

// Opens a seeded built-in project ("MIDI Mixer", "Live Set") in Performance.
void openBuiltin(PluginProcessor& p, const std::string& name) {
    auto& f = p.root().facade();
    const auto listed = f.listProjects();
    REQUIRE(listed.ok());
    for (const auto& summary : listed.value()) {
        if (summary.name == name) {
            REQUIRE(f.openProject(summary.id, application::Mode::performance).ok());
            return;
        }
    }
    FAIL("no built-in project " << name);
}

void openFirst(PluginProcessor& p) { openBuiltin(p, "MIDI Mixer"); }

const model::ControlId kKnob{"knob-1-a"};  // MIDI Mixer: CC 16 on channel 1

void dragKnob(PluginProcessor& p) {
    auto& f = p.root().facade();
    const auto& clock = p.root().clock();
    control_engine::PointerEvent e;
    e.pointerId = 1;
    e.controlSize = {120, 140};
    e.position = {60, 100};
    e.timestamp = clock.now();
    e.phase = control_engine::PointerPhase::down;
    f.pointer(kKnob, e);
    e.phase = control_engine::PointerPhase::move;
    e.position.y = 20;
    f.pointer(kKnob, e);
    e.phase = control_engine::PointerPhase::up;
    f.pointer(kKnob, e);
    f.frame();
}

fs::path exchangeProjects(const fs::path& group) { return group / "Exchange" / "Projects"; }

std::set<std::string> projectFiles(const fs::path& group) {
    std::set<std::string> out;
    for (const auto& entry : fs::directory_iterator(exchangeProjects(group))) {
        if (entry.path().extension() == ".midisurface") {
            out.insert(entry.path().stem().string());
        }
    }
    return out;
}

model::Project loadFile(PluginProcessor& p, const fs::path& group, const std::string& id) {
    storage::FileProjectRepository repo(exchangeProjects(group), p.root().uiDeps().types);
    auto loaded = repo.load(model::ProjectId{id});
    REQUIRE(loaded.ok());
    return loaded.value().project;
}

}  // namespace

TEST_CASE("plugin: a CC on the host input sets the control value", "[integration][plugin]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    const Scratch s;
    auto p = fallbackProcessor(s.dir);
    openFirst(*p);
    auto& f = p->root().facade();
    dragKnob(*p);
    block(*p);  // drain the gesture's CCs
    REQUIRE(f.live(kKnob).positions[0] > 0.0);
    block(*p, {{0xB0, 0x10, 0x00}});  // CC 16 = 0
    f.frame();
    CHECK(f.live(kKnob).positions[0] == 0.0);
}

TEST_CASE("plugin: a pointer gesture comes out as CC in the next block, at offset 0",
          "[integration][plugin]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    const Scratch s;
    auto p = fallbackProcessor(s.dir);
    openFirst(*p);
    block(*p);  // the host is pulling
    dragKnob(*p);
    const auto out = block(*p);  // `block` checks every event is at offset 0
    REQUIRE_FALSE(out.empty());
    for (const auto& m : out) {
        REQUIRE(m.size() == 3);
        CHECK(m[0] == 0xB0);
        CHECK(m[1] == 0x10);
    }
    CHECK(block(*p).empty());  // sent once
}

TEST_CASE("plugin: no MIDI thru", "[integration][plugin]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    const Scratch s;
    auto p = fallbackProcessor(s.dir);
    openFirst(*p);
    block(*p);
    // Input is feedback, not material to forward; nothing the facade sent: an empty buffer.
    CHECK(block(*p, {{0x90, 0x3C, 0x64}, {0xB0, 0x07, 0x40}, {0xF8}}).empty());
}

namespace {

// Live Set's drum pad grid with REPEAT latched (a tap on the REPEAT cell).
model::ControlId latchRepeat(PluginProcessor& p) {
    auto& f = p.root().facade();
    model::ControlId pad;
    model::Placement placement;
    for (const auto& page : f.project().pages) {
        for (const auto& c : page.controls) {
            if (c.type != "padGrid") {
                continue;
            }
            pad = c.id;
            for (const auto& [variant, layout] : page.layouts) {
                for (const auto& [id, pl] : layout.placements) {
                    if (id == c.id && placement.width == 0) {
                        placement = pl;
                    }
                }
            }
        }
    }
    REQUIRE(placement.width > 0);
    const foundation::Size size{static_cast<float>(placement.width),
                                static_cast<float>(placement.height)};
    const auto cell = controls::padGridLayout(size).repeat;
    control_engine::PointerEvent e;
    e.pointerId = 1;
    e.controlSize = size;
    e.position = {cell.x + cell.width / 2, cell.y + cell.height / 2};
    e.timestamp = p.root().clock().now();
    e.phase = control_engine::PointerPhase::down;
    f.pointer(pad, e);
    e.phase = control_engine::PointerPhase::up;
    f.pointer(pad, e);
    f.frame();
    REQUIRE(f.live(pad).repeating);
    return pad;
}

}  // namespace

TEST_CASE("plugin: host transport at 120 BPM drives the repeat grid (live.synced)",
          "[integration][plugin]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    const Scratch s;
    auto p = fallbackProcessor(s.dir);
    auto& f = p->root().facade();
    openBuiltin(*p, "Live Set");
    const auto pad = latchRepeat(*p);
    CHECK_FALSE(f.live(pad).synced);  // no clock yet

    FakePlayHead head;
    p->setPlayHead(&head);
    constexpr int kSamples = 2000;  // 120 BPM at 48 kHz: 24000 samples per beat, 12 blocks
    const double perBlock = 120.0 / 60.0 * kSamples / 48000.0;
    for (int i = 0; i < 12; ++i) {
        head.set(true, perBlock * i, 120.0);
        block(*p, {}, kSamples);
    }
    f.frame();
    CHECK(f.live(pad).synced);
    p->setPlayHead(nullptr);
}

TEST_CASE("plugin: no clock is synthesised while the transport is stopped",
          "[integration][plugin]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    const Scratch s;
    auto p = fallbackProcessor(s.dir);
    openBuiltin(*p, "Live Set");
    const auto pad = latchRepeat(*p);
    FakePlayHead head;
    p->setPlayHead(&head);
    for (int i = 0; i < 12; ++i) {
        head.set(false, 0.0, 120.0);
        block(*p, {}, 2000);
    }
    p->root().facade().frame();
    CHECK_FALSE(p->root().facade().live(pad).synced);
    p->setPlayHead(nullptr);
}

TEST_CASE("plugin: the host clock passes while stopped and is dropped while the transport plays",
          "[integration][plugin]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    const Scratch s;
    const auto synced = [&](bool hostPlaying) {
        auto p = fallbackProcessor(s.dir / (hostPlaying ? "playing" : "stopped"));
        openBuiltin(*p, "Live Set");
        const auto pad = latchRepeat(*p);
        FakePlayHead head;
        p->setPlayHead(&head);
        // bpm 0: the transport plays but gives nothing to synthesise, so only a host byte could
        // reach the engine, and while the transport plays those are dropped.
        head.set(hostPlaying, 0.0, 0.0);
        block(*p, {{0xF8}, {0xFA}});
        p->root().facade().frame();
        const auto result = p->root().facade().live(pad).synced;
        p->setPlayHead(nullptr);
        return result;
    };
    CHECK(synced(false));  // stopped: F8 reaches TickSource
    CHECK_FALSE(synced(true));
}

TEST_CASE("plugin: with no editor open the 30 Hz timer runs the frames", "[integration][plugin]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    const Scratch s;
    auto p = fallbackProcessor(s.dir);
    openFirst(*p);
    auto& f = p->root().facade();
    dragKnob(*p);
    block(*p);
    REQUIRE(f.live(kKnob).positions[0] > 0.0);
    block(*p, {{0xB0, 0x10, 0x00}});
    pump(200);  // no frame() from the test: the timer applies the feedback
    CHECK(f.live(kKnob).positions[0] == 0.0);
}

TEST_CASE("plugin: two processors stay independent", "[integration][plugin]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    const Scratch s;
    auto a = fallbackProcessor(s.dir / "a");
    auto b = fallbackProcessor(s.dir / "b");
    openFirst(*a);
    openFirst(*b);
    block(*a);
    block(*b);
    dragKnob(*a);
    CHECK(a->root().facade().live(kKnob).positions[0] > 0.0);
    CHECK(b->root().facade().live(kKnob).positions[0] == 0.0);
    CHECK_FALSE(block(*a).empty());
    CHECK(block(*b).empty());  // A's CCs did not reach B's host bus
    block(*b, {{0xB0, 0x10, 0x7F}});
    b->root().facade().frame();
    CHECK(b->root().facade().live(kKnob).positions[0] > 0.0);
    // The CC to B did not move A's knob: A still shows its own gesture value.
    const auto aValue = a->root().facade().live(kKnob).positions[0];
    block(*b, {{0xB0, 0x10, 0x00}});
    a->root().facade().frame();
    CHECK(a->root().facade().live(kKnob).positions[0] == aValue);
}

TEST_CASE("plugin: the fallback seeds the built-ins in its own library; a group does not",
          "[integration][plugin]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    const Scratch s;
    {
        auto p = fallbackProcessor(s.dir / "own");
        CHECK_FALSE(p->root().librarySharedWithApp());
        CHECK(p->root().uiDeps().hosted);               // the plug-in's views are the hosted UI
        CHECK_FALSE(p->root().uiDeps().libraryShared);  // Settings says "not shared"
        CHECK(p->root().guarded() == nullptr);
        const auto listed = p->root().facade().listProjects();
        REQUIRE(listed.ok());
        CHECK(listed.value().size() == 2);
    }
    {
        auto p = sharedProcessor(s.dir / "group");
        CHECK(p->root().librarySharedWithApp());
        CHECK(p->root().uiDeps().libraryShared);
        CHECK(p->root().guarded() != nullptr);
        const auto listed = p->root().facade().listProjects();
        REQUIRE(listed.ok());
        CHECK(listed.value().empty());  // the app seeds them
        CHECK(fs::exists(s.dir / "group" / "Exchange" / ".lock"));
        const auto settings =
            storage::FileSettingsStore(s.dir / "group" / "Plugin" / "Settings" / "settings.json")
                .load();
        REQUIRE(settings.settings.seededProjects.has_value());
        CHECK(settings.settings.seededProjects->size() == 2);
    }
}

TEST_CASE("plugin: the state blob round trips the project and the page", "[integration][plugin]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    const Scratch s;
    juce::MemoryBlock blob;
    std::string id;
    {
        auto a = sharedProcessor(s.dir);
        auto& f = a->root().facade();
        const auto created = f.createProject("Session");
        REQUIRE(created.ok());
        id = created.value().value();
        REQUIRE(f.openProject(created.value(), application::Mode::performance).ok());
        REQUIRE(f.execute(editing::AddPageCommand(model::PageId{"page-2"}, "Two")).ok());
        REQUIRE(f.saveNow());
        f.setCurrentPage(1);
        a->getStateInformation(blob);
    }
    REQUIRE(blob.getSize() > 24);
    CHECK(std::string(static_cast<const char*>(blob.getData()), 4) == "MSAU");

    auto b = sharedProcessor(s.dir);
    auto& f = b->root().facade();
    CHECK(f.mode() == application::Mode::library);  // no state yet: the library
    b->setStateInformation(blob.getData(), static_cast<int>(blob.getSize()));
    pump(100);
    REQUIRE(f.mode() == application::Mode::performance);
    CHECK(f.project().id.value() == id);
    CHECK(f.project().meta.name == "Session");
    CHECK(f.project().pages.size() == 2);
    CHECK(f.currentPage() == 1);
    CHECK(projectFiles(s.dir).size() == 1);  // a restore writes nothing to the library

    // The library state blob is just the header.
    juce::MemoryBlock empty;
    auto c = sharedProcessor(s.dir);
    c->getStateInformation(empty);
    CHECK(empty.getSize() == 24);
    // A damaged blob is ignored.
    const std::string junk = "not a blob at all, not at all";
    c->setStateInformation(junk.data(), static_cast<int>(junk.size()));
    pump(50);
    CHECK(c->root().facade().mode() == application::Mode::library);
}

TEST_CASE("plugin: a session reload after a conflict continues the copy, no new copy each time",
          "[integration][plugin]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    const Scratch s;
    auto a = sharedProcessor(s.dir);
    auto& fa = a->root().facade();
    const auto created = fa.createProject("Mix");
    REQUIRE(created.ok());
    const auto origin = created.value().value();
    REQUIRE(fa.openProject(created.value(), application::Mode::performance).ok());

    // The app's sync (or another instance) changes the file behind the instance.
    {
        auto other = loadFile(*a, s.dir, origin);
        other.meta.name = "Mix from the app";
        storage::FileProjectRepository repo(exchangeProjects(s.dir), a->root().uiDeps().types);
        REQUIRE(repo.save(other).ok());
    }
    REQUIRE(fa.execute(editing::RenameProjectCommand("Mix in AUM")).ok());
    REQUIRE(fa.saveNow());  // a stale base: a conflict copy
    REQUIRE(projectFiles(s.dir).size() == 2);
    std::string copy;
    for (const auto& id : projectFiles(s.dir)) {
        if (id != origin) {
            copy = id;
        }
    }
    CHECK(loadFile(*a, s.dir, origin).meta.name == "Mix from the app");  // untouched
    CHECK(loadFile(*a, s.dir, copy).meta.name == "Mix in AUM (AUM)");

    // The session blob names the copy, not the origin.
    juce::MemoryBlock blob;
    a->getStateInformation(blob);

    // Reload the session again and again: edit and save each time, never another copy.
    for (int round = 0; round < 3; ++round) {
        auto b = sharedProcessor(s.dir);
        b->setStateInformation(blob.getData(), static_cast<int>(blob.getSize()));
        pump(100);
        auto& fb = b->root().facade();
        REQUIRE(fb.mode() == application::Mode::performance);
        CHECK(fb.project().id.value() == copy);
        REQUIRE(fb.execute(editing::RenameProjectCommand("Round " + std::to_string(round))).ok());
        REQUIRE(fb.saveNow());
        CHECK(projectFiles(s.dir).size() == 2);
        CHECK(loadFile(*b, s.dir, copy).meta.name == "Round " + std::to_string(round));
        CHECK(loadFile(*b, s.dir, origin).meta.name == "Mix from the app");
        b->getStateInformation(blob);  // the next reload starts from this instance's session
    }
}

TEST_CASE("plugin: a session whose file was deleted comes back under its old id",
          "[integration][plugin]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    const Scratch s;
    juce::MemoryBlock blob;
    std::string id;
    {
        auto a = sharedProcessor(s.dir);
        const auto created = a->root().facade().createProject("Gone");
        REQUIRE(created.ok());
        id = created.value().value();
        REQUIRE(
            a->root().facade().openProject(created.value(), application::Mode::performance).ok());
        a->getStateInformation(blob);
    }
    fs::remove(exchangeProjects(s.dir) / (id + ".midisurface"));
    auto b = sharedProcessor(s.dir);
    b->setStateInformation(blob.getData(), static_cast<int>(blob.getSize()));
    pump(100);
    auto& f = b->root().facade();
    REQUIRE(f.mode() == application::Mode::performance);
    REQUIRE(f.execute(editing::RenameProjectCommand("Back")).ok());
    REQUIRE(f.saveNow());
    CHECK(projectFiles(s.dir) == std::set<std::string>{id});
}

TEST_CASE("plugin: the editor has its own look, 960 x 600, resizable down to 480 x 320",
          "[integration][plugin]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    const Scratch s;
    auto p = fallbackProcessor(s.dir);
    auto* before = &juce::LookAndFeel::getDefaultLookAndFeel();
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor{p->createEditor()};
        REQUIRE(editor != nullptr);
        CHECK(editor->getWidth() == 960);
        CHECK(editor->getHeight() == 600);
        CHECK(editor->isResizable());
        CHECK(editor->getConstrainer()->getMinimumWidth() == 480);
        CHECK(editor->getConstrainer()->getMinimumHeight() == 320);
        CHECK(&juce::LookAndFeel::getDefaultLookAndFeel() == before);
        CHECK(&editor->getLookAndFeel() != before);
        // The library has no VBlank frame: the timer runs it while the editor shows.
        CHECK(p->root().facade().mode() == application::Mode::library);
        openFirst(*p);
        pump(50);  // the deferred view swap
        editor->setSize(480, 320);
        pump(20);
    }
    CHECK(&juce::LookAndFeel::getDefaultLookAndFeel() == before);
    pump(20);
}

TEST_CASE("plugin: the timer frames unless the display stamps, never both",
          "[integration][plugin]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    const Scratch s;
    foundation::ManualClock clock;
    auto p =
        std::make_unique<PluginProcessor>(fs::path{}, std::make_unique<TempPaths>(s.dir), &clock);
    p->prepareToPlay(48000.0, 512);
    openFirst(*p);
    auto& f = p->root().facade();
    dragKnob(*p);
    block(*p);
    REQUIRE(f.live(kKnob).positions[0] > 0.0);

    // No stamp yet (an editor may exist but its display is not running): the timer frames.
    block(*p, {{0xB0, 0x10, 0x00}});
    pump(200);
    CHECK(f.live(kKnob).positions[0] == 0.0);

    // Fresh stamps: the display frames, the timer leaves the feedback queued.
    dragKnob(*p);
    block(*p);
    REQUIRE(f.live(kKnob).positions[0] > 0.0);
    p->displayRefreshed();
    block(*p, {{0xB0, 0x10, 0x00}});
    pump(200);
    CHECK(f.live(kKnob).positions[0] > 0.0);
    // The stamps go stale: the timer takes over again.
    clock.advance(std::chrono::milliseconds(100));
    pump(200);
    CHECK(f.live(kKnob).positions[0] == 0.0);
}

TEST_CASE("plugin: a blob that cannot be read stays what the host stored",
          "[integration][plugin]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    const Scratch s;
    std::string good;
    {
        auto a = sharedProcessor(s.dir);
        const auto created = a->root().facade().createProject("Keep me");
        REQUIRE(created.ok());
        REQUIRE(
            a->root().facade().openProject(created.value(), application::Mode::performance).ok());
        juce::MemoryBlock blob;
        a->getStateInformation(blob);
        good.assign(static_cast<const char*>(blob.getData()), blob.getSize());
    }
    auto future = good;
    future[4] = 2;  // a version from a newer build
    const std::vector<std::string> bad{"junk, junk, junk, junk, junk, junk",
                                       good.substr(0, good.size() - 40), future};
    auto c = sharedProcessor(s.dir);
    const auto stored = [&] {
        juce::MemoryBlock out;
        c->getStateInformation(out);
        return std::string(static_cast<const char*>(out.getData()), out.getSize());
    };
    bool first = true;
    for (const auto& blob : bad) {
        c->setStateInformation(blob.data(), static_cast<int>(blob.size()));
        CHECK(stored() == blob);   // still pending: main has not decoded it yet
        pump(first ? 1100 : 100);  // the first also crosses the 1 s cache refresh
        first = false;
        CHECK(c->root().facade().mode() == application::Mode::library);
        CHECK(stored() == blob);  // rejected: kept byte for byte
    }
    c->setStateInformation(good.data(), static_cast<int>(good.size()));
    pump(100);
    REQUIRE(c->root().facade().mode() == application::Mode::performance);
    CHECK(c->root().facade().project().meta.name == "Keep me");
    CHECK(stored().size() > 24);
}

TEST_CASE("plugin: the library file changed, then restore and edit: nothing lost, one copy",
          "[integration][plugin]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    const Scratch s;
    juce::MemoryBlock blob;
    std::string id;
    {
        auto a = sharedProcessor(s.dir);
        const auto created = a->root().facade().createProject("Doc");
        REQUIRE(created.ok());
        id = created.value().value();
        REQUIRE(
            a->root().facade().openProject(created.value(), application::Mode::performance).ok());
        a->getStateInformation(blob);
    }
    auto b = sharedProcessor(s.dir);
    {
        auto changed = loadFile(*b, s.dir, id);  // the app syncs an edit into E
        changed.meta.name = "Doc from the app";
        storage::FileProjectRepository repo(exchangeProjects(s.dir), b->root().uiDeps().types);
        REQUIRE(repo.save(changed).ok());
    }
    b->setStateInformation(blob.getData(), static_cast<int>(blob.getSize()));
    pump(100);
    auto& f = b->root().facade();
    REQUIRE(f.mode() == application::Mode::performance);
    REQUIRE(f.execute(editing::RenameProjectCommand("Doc in AUM")).ok());
    REQUIRE(f.saveNow());
    const auto files = projectFiles(s.dir);
    REQUIRE(files.size() == 2);
    CHECK(loadFile(*b, s.dir, id).meta.name == "Doc from the app");
    for (const auto& other : files) {
        if (other != id) {
            CHECK(loadFile(*b, s.dir, other).meta.name == "Doc in AUM (AUM)");
        }
    }
}

TEST_CASE("plugin: two instances on one group folder editing one project make one copy",
          "[integration][plugin]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    const Scratch s;
    auto a = sharedProcessor(s.dir);
    auto b = sharedProcessor(s.dir);
    const auto created = a->root().facade().createProject("Shared");
    REQUIRE(created.ok());
    const auto id = created.value().value();
    REQUIRE(a->root().facade().openProject(created.value(), application::Mode::performance).ok());
    REQUIRE(b->root().facade().openProject(created.value(), application::Mode::performance).ok());
    REQUIRE(a->root().facade().execute(editing::RenameProjectCommand("From A")).ok());
    REQUIRE(a->root().facade().saveNow());
    REQUIRE(b->root().facade().execute(editing::RenameProjectCommand("From B")).ok());
    REQUIRE(b->root().facade().saveNow());  // stale base: a copy
    REQUIRE(projectFiles(s.dir).size() == 2);
    CHECK(loadFile(*a, s.dir, id).meta.name == "From A");
    REQUIRE(b->root().facade().execute(editing::RenameProjectCommand("From B again")).ok());
    REQUIRE(b->root().facade().saveNow());
    CHECK(projectFiles(s.dir).size() == 2);  // the same copy goes on
    CHECK(loadFile(*a, s.dir, id).meta.name == "From A");
}

namespace {

// The cached blob, as a host thread other than main gets it (no refresh on request).
std::string cachedBlob(PluginProcessor& p) {
    std::string out;
    std::thread host([&] {
        juce::MemoryBlock b;
        p.getStateInformation(b);
        out.assign(static_cast<const char*>(b.getData()), b.getSize());
    });
    host.join();
    return out;
}

std::uint64_t blobBase(const std::string& blob) {
    std::uint64_t v = 0;
    for (int i = 0; i < 8; ++i) {
        v |= static_cast<std::uint64_t>(
                 static_cast<unsigned char>(blob[16 + static_cast<std::size_t>(i)]))
             << (8 * i);
    }
    return v;
}

}  // namespace

TEST_CASE("plugin: the cache follows a save that moved the base, without a facade change",
          "[integration][plugin]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    const Scratch s;
    auto p = sharedProcessor(s.dir);
    auto& f = p->root().facade();
    const auto created = f.createProject("Base");
    REQUIRE(created.ok());
    const auto id = created.value().value();
    REQUIRE(f.openProject(created.value(), application::Mode::performance).ok());
    REQUIRE(f.execute(editing::RenameProjectCommand("Edited")).ok());
    pump(100);  // the cache is rebuilt from the edit, still on the old base
    REQUIRE(f.saveNow());
    const auto file = exchangeProjects(s.dir) / (id + ".midisurface");
    std::ifstream in(file, std::ios::binary);
    std::stringstream bytes;
    bytes << in.rdbuf();
    const auto saved = storage::fnv1a64(bytes.str());
    // a later tick sees the new base; wait for it up to 3 s (sanitizer runners tick slowly)
    std::string blob;
    for (int waited = 0; waited < 3000; waited += 50) {
        pump(50);
        blob = cachedBlob(*p);
        if (blob.size() > 24 && blobBase(blob) == saved) {
            break;
        }
    }
    REQUIRE(blob.size() > 24);
    CHECK(blobBase(blob) == saved);
}

TEST_CASE("plugin: a kept blob gives way when a project is opened from the library",
          "[integration][plugin]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    const Scratch s;
    auto p = sharedProcessor(s.dir);
    const auto created = p->root().facade().createProject("Opened");
    REQUIRE(created.ok());
    const std::string junk = "kept junk kept junk kept junk";
    p->setStateInformation(junk.data(), static_cast<int>(junk.size()));
    pump(100);
    CHECK(cachedBlob(*p) == junk);
    REQUIRE(p->root().facade().openProject(created.value(), application::Mode::performance).ok());
    pump(100);
    const auto blob = cachedBlob(*p);
    CHECK(blob != junk);
    CHECK(blob.substr(0, 4) == "MSAU");
    CHECK(blob.size() > 24);
}
