#include "ms/control_engine/Engine.h"

// ponytail: contract stub, WP-05 replaces it

namespace ms::control_engine {

struct Engine::Impl {};

Engine::Engine(MidiEventSink& /*sink*/, const BehaviorRegistry& /*behaviors*/,
               const registry::ControlTypeRegistry& /*types*/, const foundation::Clock& /*clock*/)
    : impl_(std::make_unique<Impl>()) {}

Engine::~Engine() = default;

void Engine::publish(EngineSnapshot /*snapshot*/) {}

void Engine::pointer(const model::ControlId& /*control*/, const PointerEvent& /*event*/) {}

void Engine::cancelAllPointers() {}

void Engine::applyIncoming(const InboundEvent& /*event*/) {}

FrameChanges Engine::pullFrame() { return {}; }

ControlLive Engine::live(const model::ControlId& /*control*/) const { return {}; }

void Engine::setPosition(const model::ControlId& /*control*/, std::string_view /*channel*/,
                         double /*position*/) {}

}  // namespace ms::control_engine
