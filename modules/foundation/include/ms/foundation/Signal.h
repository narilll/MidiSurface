#pragma once

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <thread>
#include <utility>
#include <vector>

namespace ms::foundation {

namespace detail {
// What a Connection needs from the Signal's shared state, without knowing the argument types.
class SignalState {
public:
    SignalState() = default;
    SignalState(const SignalState&) = delete;
    SignalState& operator=(const SignalState&) = delete;
    SignalState(SignalState&&) = delete;
    SignalState& operator=(SignalState&&) = delete;
    virtual ~SignalState() = default;
    virtual void disconnect(std::uint64_t id) noexcept = 0;
};
}  // namespace detail

// RAII handle of one slot (ARCHITECTURE.md §5.1). Main thread only. Move-only; a moved-from
// Connection is empty. Outliving the Signal is safe: it is then inert.
class Connection {
public:
    Connection() = default;
    Connection(std::weak_ptr<detail::SignalState> state, std::uint64_t id)
        : state_(std::move(state)), id_(id) {}
    Connection(Connection&& other) noexcept
        : state_(std::exchange(other.state_, {})), id_(other.id_) {}
    Connection& operator=(Connection&& other) noexcept {
        if (this != &other) {
            // Take the new state in first and disconnect the old one last, from locals: that can
            // destroy a slot that owned *this, so no member is touched after it.
            auto oldState = std::exchange(state_, std::exchange(other.state_, {}));
            const auto oldId = std::exchange(id_, other.id_);
            if (const auto state = oldState.lock()) {
                state->disconnect(oldId);
            }
        }
        return *this;
    }
    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;
    ~Connection() { disconnect(); }

    // Idempotent. Does nothing once the Signal is gone.
    void disconnect() noexcept {
        // No member access after state->disconnect: a destroyed slot may have owned *this.
        if (const auto state = std::exchange(state_, {}).lock()) {
            state->disconnect(id_);
        }
    }

private:
    std::weak_ptr<detail::SignalState> state_;
    std::uint64_t id_ = 0;
};

// Main-thread observer list (connect, emit and disconnect assert, in debug builds, that they run on
// the thread that constructed the Signal). Delivery is in connection order. During a delivery: a
// slot disconnected (by itself or another) is not called later in it; a slot connected is first
// called by the next emit; a nested emit is allowed; destroying the Signal skips the slots not
// yet called. emit may allocate: it is off the real-time path (ARCHITECTURE.md §9.3).
template <class... Args>
class Signal {
public:
    using Slot = std::function<void(Args...)>;

    Signal() : state_(std::make_shared<State>()) {}
    Signal(const Signal&) = delete;
    Signal& operator=(const Signal&) = delete;
    Signal(Signal&&) = delete;
    Signal& operator=(Signal&&) = delete;
    ~Signal() { state_->shutdown(); }

    [[nodiscard]] Connection connect(Slot slot) {
        const auto id = state_->add(std::move(slot));
        return Connection{state_, id};
    }

    void emit(const Args&... args) {
        const auto state = state_;  // keeps the list alive if a slot destroys the Signal
        state->deliver(args...);
    }

private:
    struct Entry {
        std::uint64_t id = 0;
        Slot slot;
        bool active = true;
    };

    class State final : public detail::SignalState {
    public:
        std::uint64_t add(Slot slot) {
            assertOwner();
            entries_.push_back(std::make_shared<Entry>(Entry{nextId_, std::move(slot), true}));
            return nextId_++;
        }

        void disconnect(std::uint64_t id) noexcept override {
            assertOwner();
            for (const auto& e : entries_) {
                if (e->id == id) {
                    e->active = false;
                }
            }
            sweep();
        }

        void shutdown() noexcept {
            for (const auto& e : entries_) {
                e->active = false;
            }
            sweep();
        }

        void deliver(const Args&... args) {
            assertOwner();
            const Delivering guard{*this};
            const auto count = entries_.size();  // later connections wait for the next emit
            for (std::size_t i = 0; i < count; ++i) {
                const auto entry = entries_[i];  // a copy: the entry outlives its own call
                if (entry->active) {
                    entry->slot(args...);
                }
            }
        }

    private:
        void assertOwner() const noexcept { assert(std::this_thread::get_id() == owner_); }

        // Entries are erased only when no delivery is running, so indices stay valid. Live entries
        // are compacted first and each dead one is destroyed after entries_ is consistent again:
        // a slot's destructor may connect to or disconnect from this Signal.
        void sweep() noexcept {
            if (depth_ != 0) {
                return;
            }
            std::size_t keep = 0;
            for (std::size_t i = 0; i < entries_.size(); ++i) {
                if (entries_[i]->active) {
                    std::swap(entries_[keep], entries_[i]);
                    ++keep;
                }
            }
            // Stops at a live entry that a destructor appended.
            while (!entries_.empty() && !entries_.back()->active) {
                const auto doomed = std::move(entries_.back());
                entries_.pop_back();
            }
        }

        struct Delivering {
            explicit Delivering(State& s) : state(s) { ++state.depth_; }
            Delivering(const Delivering&) = delete;
            Delivering& operator=(const Delivering&) = delete;
            Delivering(Delivering&&) = delete;
            Delivering& operator=(Delivering&&) = delete;
            ~Delivering() {
                --state.depth_;
                state.sweep();
            }
            State& state;
        };

        std::vector<std::shared_ptr<Entry>> entries_;
        std::uint64_t nextId_ = 1;
        int depth_ = 0;
        [[maybe_unused]] std::thread::id owner_ = std::this_thread::get_id();
    };

    std::shared_ptr<State> state_;
};

}  // namespace ms::foundation
