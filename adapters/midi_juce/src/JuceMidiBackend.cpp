#include "ms/midi_juce/JuceMidiBackend.h"

#include "ms/foundation/TimePoint.h"

#include <juce_audio_devices/juce_audio_devices.h>

#include <algorithm>
#include <map>
#include <memory>

namespace ms::midi_juce {

namespace {

foundation::Error failure(std::string code, std::string message) {
    return foundation::Error{
        foundation::ErrorCategory::io, std::move(code), std::move(message), "", {}};
}

// Forwards JUCE's MIDI-thread callback to the port's raw handler.
class Callback final : public juce::MidiInputCallback {
public:
    explicit Callback(routing::RawMidiHandler& handler) : handler_(handler) {}

    void handleIncomingMidiMessage(juce::MidiInput* /*source*/,
                                   const juce::MidiMessage& message) override {
        handler_.bytesReceived(
            {message.getRawData(), static_cast<std::size_t>(message.getRawDataSize())},
            foundation::TimePoint{static_cast<std::int64_t>(message.getTimeStamp() * 1.0e6)});
    }
    // ponytail: SysEx arrives whole through handleIncomingMidiMessage; the Router drops it anyway.

private:
    routing::RawMidiHandler& handler_;
};

struct OpenInput {
    std::unique_ptr<Callback> callback;
    std::unique_ptr<juce::MidiInput> device;  // destroyed first: stops the callbacks
    OpenInput() = default;
    OpenInput(const OpenInput&) = delete;
    OpenInput& operator=(const OpenInput&) = delete;
    OpenInput(OpenInput&&) = delete;
    OpenInput& operator=(OpenInput&&) = delete;
    ~OpenInput() { device.reset(); }
};

std::string std_(const juce::String& s) { return s.toStdString(); }

}  // namespace

struct JuceMidiBackend::Impl {
    routing::EndpointListener* listener = nullptr;
    juce::MidiDeviceListConnection connection;
    std::uint32_t next = 1;
    std::map<std::uint32_t, std::unique_ptr<OpenInput>> inputs;
    std::map<std::uint32_t, std::unique_ptr<juce::MidiOutput>> outputs;
    // The app's own virtual endpoints, to flag them in list(). By identifier only: a foreign
    // endpoint with the same name is not ours (review 12).
    std::vector<routing::EndpointInfo> own;

    bool isOwn(const juce::MidiDeviceInfo& info) const {
        return std::any_of(own.begin(), own.end(), [&](const routing::EndpointInfo& o) {
            return o.ref.identifier == std_(info.identifier);
        });
    }
};

JuceMidiBackend::JuceMidiBackend() : impl_(std::make_unique<Impl>()) {
    impl_->connection = juce::MidiDeviceListConnection::make([this] {
        if (impl_->listener != nullptr) {
            impl_->listener->endpointsChanged();
        }
    });
}

JuceMidiBackend::~JuceMidiBackend() {
    impl_->connection = {};
    impl_->inputs.clear();
    impl_->outputs.clear();
}

std::vector<routing::EndpointInfo> JuceMidiBackend::list() const {
    std::vector<routing::EndpointInfo> result;
    // JUCE lists sources as inputs and destinations as outputs. The app's own virtual source is a
    // source in that list, but the port contract lists it as an `output`, and the own virtual
    // destination as an `input`.
    for (const auto& d : juce::MidiInput::getAvailableDevices()) {
        const bool own = impl_->isOwn(d);
        result.push_back({{std_(d.identifier), std_(d.name)},
                          own ? routing::Direction::output : routing::Direction::input,
                          own});
    }
    for (const auto& d : juce::MidiOutput::getAvailableDevices()) {
        const bool own = impl_->isOwn(d);
        result.push_back({{std_(d.identifier), std_(d.name)},
                          own ? routing::Direction::input : routing::Direction::output,
                          own});
    }
    // JUCE hides the app's own virtual endpoints from its device lists; add them, flagged.
    for (const auto& o : impl_->own) {
        const bool listed = std::any_of(result.begin(), result.end(), [&](const auto& e) {
            return e.ref.identifier == o.ref.identifier;
        });
        if (!listed) {
            result.push_back(o);
        }
    }
    return result;
}

void JuceMidiBackend::setListener(routing::EndpointListener* listener) {
    impl_->listener = listener;
}

foundation::Result<routing::OutputHandle>
JuceMidiBackend::open(const routing::EndpointRef& endpoint) {
    auto device = juce::MidiOutput::openDevice(endpoint.identifier);
    if (device == nullptr) {
        return failure("midi.output.open_failed", "cannot open " + endpoint.name);
    }
    const auto id = impl_->next++;
    impl_->outputs.emplace(id, std::move(device));
    return routing::OutputHandle{id};
}

void JuceMidiBackend::close(routing::OutputHandle handle) noexcept {
    impl_->outputs.erase(handle.id);
}

// Silenced: only an allocation failure can throw; the port is noexcept
// NOLINTNEXTLINE(bugprone-exception-escape)
routing::SendStatus JuceMidiBackend::send(routing::OutputHandle handle,
                                          std::span<const std::uint8_t> bytes) noexcept {
    const auto it = impl_->outputs.find(handle.id);
    if (it == impl_->outputs.end()) {
        return routing::SendStatus::endpointGone;
    }
    const juce::MidiMessage message(bytes.data(), static_cast<int>(bytes.size()));
    return it->second->sendMessageNow(message) ? routing::SendStatus::ok
                                               : routing::SendStatus::failed;
}

foundation::Result<routing::InputHandle> JuceMidiBackend::open(const routing::EndpointRef& endpoint,
                                                               routing::RawMidiHandler& handler) {
    auto input = std::make_unique<OpenInput>();
    input->callback = std::make_unique<Callback>(handler);
    input->device = juce::MidiInput::openDevice(endpoint.identifier, input->callback.get());
    if (input->device == nullptr) {
        return failure("midi.input.open_failed", "cannot open " + endpoint.name);
    }
    input->device->start();
    const auto id = impl_->next++;
    impl_->inputs.emplace(id, std::move(input));
    return routing::InputHandle{id};
}

void JuceMidiBackend::close(routing::InputHandle handle) noexcept {
    if (const auto it = impl_->inputs.find(handle.id); it != impl_->inputs.end()) {
        it->second->device->stop();  // returns when no callback runs
        impl_->inputs.erase(it);
    }
}

foundation::Result<routing::OutputHandle> JuceMidiBackend::createSource(std::string_view name) {
    auto device = juce::MidiOutput::createNewDevice(juce::String(std::string(name)));
    if (device == nullptr) {
        return failure("midi.virtual.create_failed", "cannot create the virtual source");
    }
    impl_->own.push_back({{std_(device->getIdentifier()), std_(device->getName())},
                          routing::Direction::output,
                          true});
    const auto id = impl_->next++;
    impl_->outputs.emplace(id, std::move(device));
    return routing::OutputHandle{id};
}

foundation::Result<routing::InputHandle>
JuceMidiBackend::createDestination(std::string_view name, routing::RawMidiHandler& handler) {
    auto input = std::make_unique<OpenInput>();
    input->callback = std::make_unique<Callback>(handler);
    input->device =
        juce::MidiInput::createNewDevice(juce::String(std::string(name)), input->callback.get());
    if (input->device == nullptr) {
        return failure("midi.virtual.create_failed", "cannot create the virtual destination");
    }
    impl_->own.push_back({{std_(input->device->getIdentifier()), std_(input->device->getName())},
                          routing::Direction::input,
                          true});
    input->device->start();
    const auto id = impl_->next++;
    impl_->inputs.emplace(id, std::move(input));
    return routing::InputHandle{id};
}

}  // namespace ms::midi_juce
