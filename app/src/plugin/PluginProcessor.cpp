#include "PluginProcessor.h"

#include "PluginEditor.h"

#include "ms/storage/ProjectCodec.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <span>

namespace ms::app {

namespace {

constexpr char kMagic[4] = {'M', 'S', 'A', 'U'};
constexpr std::size_t kHeaderSize = 4 + 4 + 4 + 4 + 8;
constexpr std::uint32_t kHasBase = 1U;

void putU32(std::string& out, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) {
        out.push_back(static_cast<char>((v >> (8 * i)) & 0xFFU));
    }
}

void putU64(std::string& out, std::uint64_t v) {
    for (int i = 0; i < 8; ++i) {
        out.push_back(static_cast<char>((v >> (8 * i)) & 0xFFU));
    }
}

std::uint64_t getLe(const std::string& in, std::size_t at, int bytes) {
    std::uint64_t v = 0;
    for (int i = 0; i < bytes; ++i) {
        v |= static_cast<std::uint64_t>(
                 static_cast<unsigned char>(in[at + static_cast<std::size_t>(i)]))
             << (8 * i);
    }
    return v;
}

bool isHostTransportByte(const juce::MidiMessageMetadata& m) {
    return m.numBytes == 1 &&
           (m.data[0] == 0xF8 || m.data[0] == 0xFA || m.data[0] == 0xFB || m.data[0] == 0xFC);
}

}  // namespace

PluginProcessor::PluginProcessor(const std::filesystem::path& groupRoot,
                                 std::unique_ptr<application::AppPaths> fallbackPaths)
    : AudioProcessor(BusesProperties()),  // MIDI effect: no audio buses
      root_(groupRoot, std::move(fallbackPaths)) {
    refreshState();
    startTimerHz(30);
}

PluginProcessor::~PluginProcessor() {
    stopTimer();
    cancelPendingUpdate();
}

void PluginProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    setRateAndBufferSizeDetails(sampleRate, samplesPerBlock);
}

// Design §2 steps 1 to 4. Render thread: no allocation, no lock, no logging.
void PluginProcessor::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) {
    audio.clear();
    auto& backend = root_.backend();
    const auto now = root_.clock().now();

    bool playing = false;
    double ppq = 0.0;
    double bpm = 0.0;
    if (auto* head = getPlayHead()) {
        if (const auto position = head->getPosition()) {
            const auto p = position->getPpqPosition();
            const auto b = position->getBpm();
            // Without both, the host gives nothing to synthesise a clock from: its own clock bytes
            // (if routed) then stay the only clock.
            playing = position->getIsPlaying() && p.hasValue() && b.hasValue();
            ppq = p.orFallback(0.0);
            bpm = b.orFallback(0.0);
        }
    }

    // 1. Host input; while the host transport plays, its clock and transport bytes are dropped so
    //    that a tick is never counted twice (design §3).
    for (const auto meta : midi) {
        if (playing && isHostTransportByte(meta)) {
            continue;
        }
        backend.pushIncoming({meta.data, static_cast<std::size_t>(meta.numBytes)}, now);
    }

    // 2. The clock synthesised from the transport.
    const double rate = getSampleRate();
    const double blockSeconds = rate > 0.0 ? audio.getNumSamples() / rate : 0.0;
    hostClock_.process({playing, ppq, bpm, blockSeconds},
                       [&](std::uint8_t status) { backend.pushIncoming({&status, 1}, now); });

    // 3. No thru: the input is feedback, not material to forward.
    midi.clear();

    // 4. What the facade sent since the last block, at offset 0.
    backend.pullOutgoing(
        [&](std::span<const std::uint8_t> bytes) {
            midi.addEvent(bytes.data(), static_cast<int>(bytes.size()), 0);
        },
        kMaxPullPerBlock);
}

void PluginProcessor::timerCallback() {
    auto& facade = root_.facade();
    if (editors_ <= 0 || facade.mode() == application::Mode::library) {
        facade.frame();  // the views call frame() on VBlank while an editor shows
    }
    // A save can move the instance's file (a conflict copy) without a facade change, so the
    // cache is also refreshed about once a second.
    if (++ticksSinceRefresh_ >= 30) {
        refreshState();
    }
}

void PluginProcessor::refreshState() {
    ticksSinceRefresh_ = 0;
    auto& facade = root_.facade();
    std::uint32_t page = 0;
    std::uint32_t flags = 0;
    std::uint64_t base = 0;
    std::string json;  // empty: the library is shown
    if (facade.mode() != application::Mode::library) {
        auto project = facade.project();
        if (auto* guarded = root_.guarded()) {
            // The session follows the id the saves actually land on: after a conflict that is
            // the copy, with the name the repository gives it. A restore then continues the copy
            // instead of making another one.
            const auto placed = guarded->placementOf(project.id);
            if (placed.isCopy) {
                project.id = placed.id;
                project.meta.name += " (AUM)";
            }
            if (placed.base) {
                flags |= kHasBase;
                base = *placed.base;
            }
        }
        page = static_cast<std::uint32_t>(facade.currentPage());
        json = storage::ProjectCodec::encode(project, root_.uiDeps().types);
    }
    std::string blob(kMagic, sizeof kMagic);
    putU32(blob, kBlobVersion);
    putU32(blob, page);
    putU32(blob, flags);
    putU64(blob, base);
    blob += json;
    const std::lock_guard lock(stateMutex_);
    cache_ = std::move(blob);
}

void PluginProcessor::getStateInformation(juce::MemoryBlock& destData) {
    if (juce::MessageManager::getInstance()->isThisTheMessageThread()) {
        refreshState();  // fresh when the host asks from main
    }
    const std::lock_guard lock(stateMutex_);
    destData.replaceAll(cache_.data(), cache_.size());
}

void PluginProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (data == nullptr || sizeInBytes <= 0) {
        return;
    }
    {
        const std::lock_guard lock(stateMutex_);
        pending_.assign(static_cast<const char*>(data), static_cast<std::size_t>(sizeInBytes));
    }
    triggerAsyncUpdate();
}

void PluginProcessor::handleAsyncUpdate() {
    std::string blob;
    {
        const std::lock_guard lock(stateMutex_);
        blob.swap(pending_);
    }
    if (!blob.empty()) {
        restoreState(blob);
    }
}

void PluginProcessor::restoreState(const std::string& blob) {
    if (blob.size() < kHeaderSize || std::memcmp(blob.data(), kMagic, sizeof kMagic) != 0 ||
        getLe(blob, 4, 4) != kBlobVersion) {
        DBG("plug-in state: unknown blob ignored");
        return;
    }
    const auto page = static_cast<std::size_t>(getLe(blob, 8, 4));
    const auto flags = static_cast<std::uint32_t>(getLe(blob, 12, 4));
    const auto base = getLe(blob, 16, 8);
    const std::string json = blob.substr(kHeaderSize);
    if (json.empty()) {
        return;  // the library was shown
    }
    auto& facade = root_.facade();
    auto decoded = storage::ProjectCodec::decode(json, root_.uiDeps().types);
    if (!decoded.ok()) {
        DBG("plug-in state: project rejected: " << decoded.error().message);
        return;
    }
    auto project = std::move(decoded).value().project;
    // The base goes in before the project opens: a restore never writes the library, and a later
    // save is checked against what this session started from (design §4).
    if (auto* guarded = root_.guarded(); guarded != nullptr && (flags & kHasBase) != 0) {
        guarded->noteBase(project.id, base);
    }
    const auto pages = project.pages.size();
    if (const auto opened =
            facade.openProjectFromMemory(std::move(project), application::Mode::performance);
        !opened.ok()) {
        DBG("plug-in state: project not opened: " << opened.error().message);
        return;
    }
    facade.setCurrentPage(std::min(page, pages > 0 ? pages - 1 : 0));
    refreshState();
}

juce::AudioProcessorEditor* PluginProcessor::createEditor() { return new PluginEditor(*this); }

}  // namespace ms::app
