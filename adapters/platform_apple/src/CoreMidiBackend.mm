#include "ms/platform_apple/CoreMidiBackend.h"

#import <CoreMIDI/CoreMIDI.h>
#import <Foundation/Foundation.h>
#include <mach/mach_time.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <map>
#include <string>
#include <utility>

// ponytail: the MIDIPacketList calls (deprecated since macOS 11 / iOS 14, still working) carry
// MIDI 1.0 bytes as they are, SysEx included; move to the MIDIEventList (UMP) calls when Apple
// removes them.
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

namespace ms::platform_apple {

namespace {

foundation::Error failure(std::string code, std::string message) {
    return foundation::Error{
        foundation::ErrorCategory::io, std::move(code), std::move(message), "", {}};
}

std::string stringProperty(MIDIObjectRef object, CFStringRef property) {
    CFStringRef value = nullptr;
    if (MIDIObjectGetStringProperty(object, property, &value) != noErr || value == nullptr) {
        return {};
    }
    NSString* ns = CFBridgingRelease(value);
    return ns.UTF8String != nullptr ? std::string(ns.UTF8String) : std::string();
}

std::string identifierOf(MIDIEndpointRef e) {
    SInt32 id = 0;
    MIDIObjectGetIntegerProperty(e, kMIDIPropertyUniqueID, &id);
    return std::to_string(id);
}

std::string nameOf(MIDIEndpointRef e) {
    auto name = stringProperty(e, kMIDIPropertyDisplayName);
    return name.empty() ? stringProperty(e, kMIDIPropertyName) : name;
}

// The endpoint of `type` whose unique ID is `identifier`; 0 when there is none.
MIDIEndpointRef find(const std::string& identifier, MIDIObjectType type) {
    SInt32 id = 0;
    const auto* end = identifier.data() + identifier.size();
    if (const auto [ptr, ec] = std::from_chars(identifier.data(), end, id);
        ec != std::errc{} || ptr != end) {
        return 0;
    }
    MIDIObjectRef object = 0;
    MIDIObjectType found = kMIDIObjectType_Other;
    if (MIDIObjectFindByUniqueID(id, &object, &found) != noErr || found != type) {
        return 0;
    }
    return static_cast<MIDIEndpointRef>(object);
}

// A unique ID that stays the same across launches, so other apps keep their selection of the
// app's virtual ports (FNV-1a over direction and name).
SInt32 stableId(char direction, std::string_view name) {
    std::uint32_t h = 2166136261U;
    const auto mix = [&h](char c) { h = (h ^ static_cast<std::uint8_t>(c)) * 16777619U; };
    mix(direction);
    for (const char c : name) {
        mix(c);
    }
    return static_cast<SInt32>(h);
}

// One open input or virtual destination. The read block runs on CoreMIDI's thread; `close` sets
// `alive` false, then waits until no block is inside, so the handler is never called after close.
struct Input {
    explicit Input(routing::RawMidiHandler& h) : handler(h) { mach_timebase_info(&timebase); }
    routing::RawMidiHandler& handler;
    mach_timebase_info_data_t timebase{};  // host ticks to nanoseconds
    std::atomic<bool> alive{true};
    std::atomic<int> inside{0};
    MIDIPortRef port = 0;             // an input port (selected source)
    MIDIEndpointRef destination = 0;  // or the app's virtual destination

    void receive(const MIDIPacketList* list) noexcept {
        inside.fetch_add(1);
        if (alive.load()) {
            const MIDIPacket* p = &list->packet[0];
            for (UInt32 i = 0; i < list->numPackets; ++i) {
                const auto ns = p->timeStamp * timebase.numer / timebase.denom;
                handler.bytesReceived({p->data, p->length},
                                      foundation::TimePoint{static_cast<std::int64_t>(ns)});
                p = MIDIPacketNext(p);
            }
        }
        inside.fetch_sub(1);
    }
};

struct Output {
    MIDIEndpointRef endpoint = 0;
    bool virtualSource = false;  // send with MIDIReceived instead of MIDISend
};

}  // namespace

struct CoreMidiBackend::Impl {
    MIDIClientRef client = 0;
    MIDIPortRef outPort = 0;
    // Shared with the notification block, which may run after this object is gone.
    std::shared_ptr<routing::EndpointListener*> listener =
        std::make_shared<routing::EndpointListener*>(nullptr);
    std::uint32_t next = 1;
    std::map<std::uint32_t, std::unique_ptr<Input>> inputs;
    // ponytail: closed inputs are kept until destruction, so a read block CoreMIDI still has in
    // flight never touches freed memory; one small object per selection change.
    std::vector<std::unique_ptr<Input>> closed;
    std::map<std::uint32_t, Output> outputs;
    std::vector<MIDIEndpointRef> own;  // the app's virtual source and destination
    // Bumped (release) once an Input is built, loaded (acquire) by its read block before it
    // touches the Input: CoreMIDI hands the block to its thread over mach IPC, which gives no
    // happens-before the C++ memory model (or TSan) can see. Exists before CoreMIDI's thread does.
    std::atomic<std::uint32_t> published{0};

    bool isOwn(MIDIEndpointRef e) const {
        return std::find(own.begin(), own.end(), e) != own.end();
    }

    void dispose(Input& in) noexcept {
        in.alive.store(false);
        while (in.inside.load() != 0) {
        }
        if (in.port != 0) {
            MIDIPortDispose(in.port);
        }
        if (in.destination != 0) {
            MIDIEndpointDispose(in.destination);
            std::erase(own, in.destination);
        }
    }
};

CoreMidiBackend::CoreMidiBackend() : impl_(std::make_unique<Impl>()) {
    std::weak_ptr<routing::EndpointListener*> weak = impl_->listener;
    MIDIClientCreateWithBlock(CFSTR("MidiSurface"), &impl_->client, ^(const MIDINotification* n) {
      if (n->messageID != kMIDIMsgSetupChanged && n->messageID != kMIDIMsgObjectAdded &&
          n->messageID != kMIDIMsgObjectRemoved && n->messageID != kMIDIMsgPropertyChanged) {
          return;
      }
      dispatch_async(dispatch_get_main_queue(), ^{
        if (const auto l = weak.lock(); l && *l != nullptr) {
            (*l)->endpointsChanged();
        }
      });
    });
    MIDIOutputPortCreate(impl_->client, CFSTR("MidiSurface out"), &impl_->outPort);
}

CoreMidiBackend::~CoreMidiBackend() {
    *impl_->listener = nullptr;
    for (auto& [id, in] : impl_->inputs) {
        impl_->dispose(*in);
    }
    for (const auto& [id, out] : impl_->outputs) {
        if (out.virtualSource) {
            MIDIEndpointDispose(out.endpoint);
        }
    }
    MIDIClientDispose(impl_->client);
}

std::vector<routing::EndpointInfo> CoreMidiBackend::list() const {
    std::vector<routing::EndpointInfo> result;
    // A source is an `input` to the app, a destination an `output`; the app's own virtual source
    // is listed as `output` and its own destination as `input` (MidiPorts.h).
    for (ItemCount i = 0, n = MIDIGetNumberOfSources(); i < n; ++i) {
        const auto e = MIDIGetSource(i);
        const bool own = impl_->isOwn(e);
        result.push_back({{identifierOf(e), nameOf(e)},
                          own ? routing::Direction::output : routing::Direction::input,
                          own});
    }
    for (ItemCount i = 0, n = MIDIGetNumberOfDestinations(); i < n; ++i) {
        const auto e = MIDIGetDestination(i);
        const bool own = impl_->isOwn(e);
        result.push_back({{identifierOf(e), nameOf(e)},
                          own ? routing::Direction::input : routing::Direction::output,
                          own});
    }
    return result;
}

void CoreMidiBackend::setListener(routing::EndpointListener* listener) {
    *impl_->listener = listener;
}

foundation::Result<routing::OutputHandle>
CoreMidiBackend::open(const routing::EndpointRef& endpoint) {
    const auto e = find(endpoint.identifier, kMIDIObjectType_Destination);
    if (e == 0) {
        return failure("midi.output.open_failed", "cannot open " + endpoint.name);
    }
    const auto id = impl_->next++;
    impl_->outputs.emplace(id, Output{e, false});
    return routing::OutputHandle{id};
}

void CoreMidiBackend::close(routing::OutputHandle handle) noexcept {
    if (const auto it = impl_->outputs.find(handle.id); it != impl_->outputs.end()) {
        if (it->second.virtualSource) {
            MIDIEndpointDispose(it->second.endpoint);
            std::erase(impl_->own, it->second.endpoint);
        }
        impl_->outputs.erase(it);
    }
}

routing::SendStatus CoreMidiBackend::send(routing::OutputHandle handle,
                                          std::span<const std::uint8_t> bytes) noexcept {
    const auto it = impl_->outputs.find(handle.id);
    if (it == impl_->outputs.end()) {
        return routing::SendStatus::endpointGone;
    }
    // Room for the largest MidiEvent (SysEx of kSysExMaxBytes plus F0/F7) and the list header.
    alignas(MIDIPacketList) std::array<std::uint8_t, 8192> buffer{};
    auto* list = reinterpret_cast<MIDIPacketList*>(buffer.data());
    MIDIPacket* packet = MIDIPacketListInit(list);
    packet = MIDIPacketListAdd(list, buffer.size(), packet, 0, bytes.size(), bytes.data());
    if (packet == nullptr) {
        return routing::SendStatus::failed;
    }
    const Output& out = it->second;
    const OSStatus status = out.virtualSource ? MIDIReceived(out.endpoint, list)
                                              : MIDISend(impl_->outPort, out.endpoint, list);
    if (status == kMIDIObjectNotFound) {
        return routing::SendStatus::endpointGone;
    }
    return status == noErr ? routing::SendStatus::ok : routing::SendStatus::failed;
}

foundation::Result<routing::InputHandle> CoreMidiBackend::open(const routing::EndpointRef& endpoint,
                                                               routing::RawMidiHandler& handler) {
    const auto e = find(endpoint.identifier, kMIDIObjectType_Source);
    if (e == 0) {
        return failure("midi.input.open_failed", "cannot open " + endpoint.name);
    }
    auto input = std::make_unique<Input>(handler);
    Input* raw = input.get();
    auto* published = &impl_->published;
    published->fetch_add(1, std::memory_order_release);
    if (MIDIInputPortCreateWithBlock(impl_->client, CFSTR("MidiSurface in"), &input->port,
                                     ^(const MIDIPacketList* list, void*) {
                                       (void)published->load(std::memory_order_acquire);
                                       raw->receive(list);
                                     }) != noErr ||
        MIDIPortConnectSource(input->port, e, nullptr) != noErr) {
        impl_->dispose(*input);
        return failure("midi.input.open_failed", "cannot open " + endpoint.name);
    }
    const auto id = impl_->next++;
    impl_->inputs.emplace(id, std::move(input));
    return routing::InputHandle{id};
}

void CoreMidiBackend::close(routing::InputHandle handle) noexcept {
    if (const auto it = impl_->inputs.find(handle.id); it != impl_->inputs.end()) {
        impl_->dispose(*it->second);
        impl_->closed.push_back(std::move(it->second));
        impl_->inputs.erase(it);
    }
}

foundation::Result<routing::OutputHandle> CoreMidiBackend::createSource(std::string_view name) {
    NSString* ns = [[NSString alloc] initWithBytes:name.data()
                                            length:name.size()
                                          encoding:NSUTF8StringEncoding];
    MIDIEndpointRef e = 0;
    // kMIDINotPermitted on iOS without the audio background mode (PLATFORM_SUPPORT.md §3.1).
    if (MIDISourceCreate(impl_->client, (__bridge CFStringRef)ns, &e) != noErr) {
        return failure("midi.virtual.create_failed", "cannot create the virtual source");
    }
    MIDIObjectSetIntegerProperty(e, kMIDIPropertyUniqueID, stableId('s', name));  // taken: keep
    impl_->own.push_back(e);
    const auto id = impl_->next++;
    impl_->outputs.emplace(id, Output{e, true});
    return routing::OutputHandle{id};
}

foundation::Result<routing::InputHandle>
CoreMidiBackend::createDestination(std::string_view name, routing::RawMidiHandler& handler) {
    NSString* ns = [[NSString alloc] initWithBytes:name.data()
                                            length:name.size()
                                          encoding:NSUTF8StringEncoding];
    auto input = std::make_unique<Input>(handler);
    Input* raw = input.get();
    auto* published = &impl_->published;
    published->fetch_add(1, std::memory_order_release);
    if (MIDIDestinationCreateWithBlock(impl_->client, (__bridge CFStringRef)ns, &input->destination,
                                       ^(const MIDIPacketList* list, void*) {
                                         (void)published->load(std::memory_order_acquire);
                                         raw->receive(list);
                                       }) != noErr) {
        return failure("midi.virtual.create_failed", "cannot create the virtual destination");
    }
    MIDIObjectSetIntegerProperty(input->destination, kMIDIPropertyUniqueID, stableId('d', name));
    impl_->own.push_back(input->destination);
    const auto id = impl_->next++;
    impl_->inputs.emplace(id, std::move(input));
    return routing::InputHandle{id};
}

}  // namespace ms::platform_apple
