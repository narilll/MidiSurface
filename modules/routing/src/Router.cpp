#include "ms/routing/Router.h"

#include "InputPipeline.h"

#include "ms/midi/Midi1Codec.h"

#include <algorithm>

namespace ms::routing {

namespace {

// Looks `wanted` up among the listed endpoints of `direction`: by identifier, else exactly one
// by name; two or more name matches are ambiguous (MIDI_SPEC.md §12.3, RT-01..RT-04). The app's
// own virtual endpoints are candidates too (UX-CONN-02).
std::optional<EndpointInfo> find(const std::vector<EndpointInfo>& all, Direction direction,
                                 const EndpointRef& wanted) {
    std::optional<EndpointInfo> byName;
    int names = 0;
    for (const auto& e : all) {
        if (e.direction != direction) {
            continue;
        }
        if (e.ref.identifier == wanted.identifier) {
            return e;
        }
        if (e.ref.name == wanted.name && ++names == 1) {
            byName = e;
        }
    }
    return names == 1 ? byName : std::nullopt;
}

}  // namespace

struct Router::Impl {
    Impl(EndpointDirectory& d, MidiSender& s, MidiReceiver& r, VirtualEndpointHost& h)
        : directory(d), sender(s), receiver(r), host(h) {}

    EndpointDirectory& directory;
    MidiSender& sender;
    MidiReceiver& receiver;
    VirtualEndpointHost& host;
    midi::Midi1Codec codec;

    std::optional<EndpointRef> input;  // selection; updated when a replug changes the identifier
    PortStatus inputStatus = PortStatus::unmapped;
    std::optional<InputHandle> inputHandle;
    std::unique_ptr<InputPipeline> inputPipeline;
    std::optional<EndpointRef> inputOpened;  // what inputHandle was opened on, or the own port

    std::optional<EndpointRef> output;
    PortStatus outputStatus = PortStatus::unmapped;
    std::optional<OutputHandle> outputHandle;
    std::optional<EndpointRef> outputOpened;

    std::uint32_t epoch = 0;  // +1 per output handle opened on a selection

    std::optional<OutputHandle> virtualSource;
    std::optional<InputHandle> virtualDestination;
    std::unique_ptr<InputPipeline> virtualPipeline;

    void closeInput() {
        if (inputHandle) {
            receiver.close(*inputHandle);  // returns when no callback runs: the pipeline may go
            inputHandle.reset();
        }
        inputPipeline.reset();
        inputOpened.reset();
    }
    void closeOutput() {
        if (outputHandle) {
            sender.close(*outputHandle);
            outputHandle.reset();
        }
        outputOpened.reset();
    }

    // Brings handle and status in line with the selection and the directory.
    void reconcile() {
        const auto all = directory.list();

        if (!input) {
            closeInput();
            inputStatus = PortStatus::unmapped;
        } else if (const auto found = find(all, Direction::input, *input)) {
            input->identifier = found->ref.identifier;  // the stored name stays (RT-01)
            if (inputOpened != found->ref) {
                closeInput();
                // The own virtual destination is always received from: nothing to open
                // (MIDI_SPEC.md §12.2, no self-loop).
                if (found->ownVirtual) {
                    inputOpened = found->ref;
                } else {
                    auto pipeline = std::make_unique<InputPipeline>();
                    if (auto h = receiver.open(found->ref, *pipeline); h.ok()) {
                        inputHandle = h.value();
                        inputPipeline = std::move(pipeline);
                        inputOpened = found->ref;
                    }
                }
            }
            inputStatus = inputOpened ? PortStatus::connected : PortStatus::missing;
        } else {
            closeInput();
            inputStatus = PortStatus::missing;
        }

        if (!output) {
            closeOutput();
            outputStatus = PortStatus::unmapped;
        } else if (const auto found = find(all, Direction::output, *output)) {
            output->identifier = found->ref.identifier;  // the stored name stays (RT-01)
            if (outputOpened != found->ref) {
                closeOutput();
                // The own virtual source is always sent to: nothing to open (no double send).
                if (found->ownVirtual) {
                    outputOpened = found->ref;
                    ++epoch;
                } else if (auto h = sender.open(found->ref); h.ok()) {
                    outputHandle = h.value();
                    outputOpened = found->ref;
                    ++epoch;
                }
            }
            outputStatus = outputOpened ? PortStatus::connected : PortStatus::missing;
        } else {
            closeOutput();
            outputStatus = PortStatus::missing;
        }
    }
};

Router::Router(EndpointDirectory& directory, MidiSender& sender, MidiReceiver& receiver,
               VirtualEndpointHost& host)
    : impl_(std::make_unique<Impl>(directory, sender, receiver, host)) {
    directory.setListener(this);
}

Router::~Router() {
    impl_->directory.setListener(nullptr);
    impl_->closeInput();
    impl_->closeOutput();
    if (impl_->virtualDestination) {
        impl_->receiver.close(*impl_->virtualDestination);
    }
    if (impl_->virtualSource) {
        impl_->sender.close(*impl_->virtualSource);
    }
}

foundation::Result<void> Router::openVirtualPorts(std::string_view name) {
    auto& i = *impl_;
    if (i.virtualSource) {
        return {};
    }
    auto source = i.host.createSource(name);
    if (!source.ok()) {
        return source.error();
    }
    auto pipeline = std::make_unique<InputPipeline>();
    auto destination = i.host.createDestination(name, *pipeline);
    if (!destination.ok()) {
        i.sender.close(source.value());
        return destination.error();
    }
    i.virtualSource = source.value();
    i.virtualDestination = destination.value();
    i.virtualPipeline = std::move(pipeline);
    changed.emit();
    return {};
}

bool Router::virtualPortsOpen() const { return impl_->virtualSource.has_value(); }

std::vector<EndpointInfo> Router::endpoints() const { return impl_->directory.list(); }

foundation::Result<void> Router::selectInput(std::optional<EndpointRef> endpoint) {
    impl_->input = std::move(endpoint);
    impl_->reconcile();
    changed.emit();
    return {};
}

foundation::Result<void> Router::selectOutput(std::optional<EndpointRef> endpoint) {
    impl_->output = std::move(endpoint);
    impl_->reconcile();
    changed.emit();
    return {};
}

std::optional<EndpointRef> Router::selectedInput() const { return impl_->input; }

std::optional<EndpointRef> Router::selectedOutput() const { return impl_->output; }

PortStatus Router::inputStatus() const { return impl_->inputStatus; }

PortStatus Router::outputStatus() const { return impl_->outputStatus; }

void Router::send(const midi::MidiEvent& event) noexcept {
    auto& i = *impl_;
    const auto encoded = i.codec.encode(event);
    if (!encoded.ok()) {
        return;
    }
    const auto bytes = encoded.value().bytes();
    if (i.outputHandle) {
        (void)i.sender.send(*i.outputHandle, bytes);
    }
    if (i.virtualSource) {
        (void)i.sender.send(*i.virtualSource, bytes);
    }
}

std::size_t Router::drainInbound(const std::function<void(const midi::MidiEvent&)>& visit) {
    std::size_t count = 0;
    for (InputPipeline* p : {impl_->inputPipeline.get(), impl_->virtualPipeline.get()}) {
        while (p != nullptr) {
            const auto e = p->pop();
            if (!e) {
                break;
            }
            visit(*e);
            ++count;
        }
    }
    return count;
}

void Router::endpointsChanged() {
    impl_->reconcile();
    changed.emit();
}

std::uint32_t Router::connectionEpoch() const { return impl_->epoch; }

}  // namespace ms::routing
