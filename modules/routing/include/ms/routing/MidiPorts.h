#pragma once

#include "ms/foundation/Result.h"
#include "ms/foundation/TimePoint.h"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ms::routing {

// The MIDI ports of ARCHITECTURE.md §7.3 with the types they use (T-017 rulings Q1).

// An OS endpoint: stable identifier and display name.
struct EndpointRef {
    std::string identifier;
    std::string name;
    friend bool operator==(const EndpointRef&, const EndpointRef&) = default;
};

// Seen from the app: an `input` endpoint is one the app receives from, an `output` one it sends to.
// The app's own virtual destination is listed as `input`, its own virtual source as `output`.
enum class Direction : std::uint8_t { input, output };

struct EndpointInfo {
    EndpointRef ref;
    Direction direction = Direction::input;
    bool ownVirtual = false;
    friend bool operator==(const EndpointInfo&, const EndpointInfo&) = default;
};

// Handles of one backend object; failure travels in Result, so a handle has no invalid state.
struct InputHandle {
    std::uint32_t id = 0;
    friend bool operator==(const InputHandle&, const InputHandle&) = default;
};
struct OutputHandle {
    std::uint32_t id = 0;
    friend bool operator==(const OutputHandle&, const OutputHandle&) = default;
};

// Callback interface, implemented by Router.
class EndpointListener {
public:
    EndpointListener() = default;
    EndpointListener(const EndpointListener&) = delete;
    EndpointListener& operator=(const EndpointListener&) = delete;
    EndpointListener(EndpointListener&&) = delete;
    EndpointListener& operator=(EndpointListener&&) = delete;
    virtual ~EndpointListener() = default;

    virtual void endpointsChanged() = 0;  // Thread: main
};

class EndpointDirectory {
public:
    EndpointDirectory() = default;
    EndpointDirectory(const EndpointDirectory&) = delete;
    EndpointDirectory& operator=(const EndpointDirectory&) = delete;
    EndpointDirectory(EndpointDirectory&&) = delete;
    EndpointDirectory& operator=(EndpointDirectory&&) = delete;
    virtual ~EndpointDirectory() = default;

    [[nodiscard]] virtual std::vector<EndpointInfo> list() const = 0;  // Thread: main
    virtual void setListener(EndpointListener* listener) = 0;          // Thread: main
};

enum class SendStatus : std::uint8_t { ok, endpointGone, failed };

class MidiSender {
public:
    MidiSender() = default;
    MidiSender(const MidiSender&) = delete;
    MidiSender& operator=(const MidiSender&) = delete;
    MidiSender(MidiSender&&) = delete;
    MidiSender& operator=(MidiSender&&) = delete;
    virtual ~MidiSender() = default;

    [[nodiscard]] virtual foundation::Result<OutputHandle> open(const EndpointRef&) = 0;  // main
    virtual void close(OutputHandle) noexcept = 0;                                        // main
    // Thread: main; never concurrently per handle.
    [[nodiscard]] virtual SendStatus send(OutputHandle, std::span<const std::uint8_t>) noexcept = 0;
};

// Callback interface, implemented by the Router's input pipeline.
class RawMidiHandler {
public:
    RawMidiHandler() = default;
    RawMidiHandler(const RawMidiHandler&) = delete;
    RawMidiHandler& operator=(const RawMidiHandler&) = delete;
    RawMidiHandler(RawMidiHandler&&) = delete;
    RawMidiHandler& operator=(RawMidiHandler&&) = delete;
    virtual ~RawMidiHandler() = default;

    // Thread: midi-input; serialised per handle.
    virtual void bytesReceived(std::span<const std::uint8_t>, foundation::TimePoint) noexcept = 0;
};

class MidiReceiver {
public:
    MidiReceiver() = default;
    MidiReceiver(const MidiReceiver&) = delete;
    MidiReceiver& operator=(const MidiReceiver&) = delete;
    MidiReceiver(MidiReceiver&&) = delete;
    MidiReceiver& operator=(MidiReceiver&&) = delete;
    virtual ~MidiReceiver() = default;

    // Thread: main
    [[nodiscard]] virtual foundation::Result<InputHandle> open(const EndpointRef&,
                                                               RawMidiHandler&) = 0;
    // Thread: main; returns only when no callback runs or will run.
    virtual void close(InputHandle) noexcept = 0;
};

// Handles are valid with the MidiSender and MidiReceiver of the same backend object.
class VirtualEndpointHost {
public:
    VirtualEndpointHost() = default;
    VirtualEndpointHost(const VirtualEndpointHost&) = delete;
    VirtualEndpointHost& operator=(const VirtualEndpointHost&) = delete;
    VirtualEndpointHost(VirtualEndpointHost&&) = delete;
    VirtualEndpointHost& operator=(VirtualEndpointHost&&) = delete;
    virtual ~VirtualEndpointHost() = default;

    // Thread: main
    [[nodiscard]] virtual foundation::Result<OutputHandle> createSource(std::string_view name) = 0;
    // Thread: main
    [[nodiscard]] virtual foundation::Result<InputHandle> createDestination(std::string_view name,
                                                                            RawMidiHandler&) = 0;
};

}  // namespace ms::routing
