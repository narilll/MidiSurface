#include "ms/foundation/Signal.h"

#include <catch2/catch_test_macros.hpp>

#include <functional>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

using ms::foundation::Connection;
using ms::foundation::Signal;

TEST_CASE("Signal delivers in connection order", "[unit][foundation]") {
    Signal<int> signal;
    std::vector<std::string> log;
    const Connection c1 = signal.connect([&](int v) { log.push_back("a" + std::to_string(v)); });
    const Connection c2 = signal.connect([&](int v) { log.push_back("b" + std::to_string(v)); });
    const Connection c3 = signal.connect([&](int v) { log.push_back("c" + std::to_string(v)); });
    signal.emit(7);
    REQUIRE(log == std::vector<std::string>{"a7", "b7", "c7"});
}

TEST_CASE("Signal passes every argument", "[unit][foundation]") {
    Signal<int, std::string> signal;
    int n = 0;
    std::string s;
    const Connection c = signal.connect([&](int a, const std::string& b) {
        n = a;
        s = b;
    });
    signal.emit(3, "x");
    REQUIRE(n == 3);
    REQUIRE(s == "x");
}

TEST_CASE("Signal with no slots emits harmlessly", "[unit][foundation]") {
    Signal<> signal;
    signal.emit();
    SUCCEED();
}

TEST_CASE("Connection disconnects on destruction", "[unit][foundation]") {
    Signal<> signal;
    int calls = 0;
    {
        const Connection c = signal.connect([&] { ++calls; });
        signal.emit();
        REQUIRE(calls == 1);
    }
    signal.emit();
    REQUIRE(calls == 1);
}

TEST_CASE("Connection disconnect is explicit and may be called twice", "[unit][foundation]") {
    Signal<> signal;
    int calls = 0;
    int others = 0;
    Connection c = signal.connect([&] { ++calls; });
    const Connection other = signal.connect([&] { ++others; });
    c.disconnect();
    c.disconnect();
    signal.emit();
    REQUIRE(calls == 0);
    REQUIRE(others == 1);
}

TEST_CASE("A default Connection is empty and inert", "[unit][foundation]") {
    Connection c;
    c.disconnect();
    SUCCEED();
}

TEST_CASE("A slot disconnected during delivery by itself is not called again",
          "[unit][foundation]") {
    Signal<> signal;
    int calls = 0;
    Connection self;
    self = signal.connect([&] {
        ++calls;
        self.disconnect();
    });
    signal.emit();
    signal.emit();
    REQUIRE(calls == 1);
}

TEST_CASE("A slot disconnected by an earlier slot is not called in that delivery",
          "[unit][foundation]") {
    Signal<> signal;
    int later = 0;
    Connection victim;
    const Connection killer = signal.connect([&] { victim.disconnect(); });
    victim = signal.connect([&] { ++later; });
    signal.emit();
    signal.emit();
    REQUIRE(later == 0);
}

TEST_CASE("A slot disconnected by a later slot is still called before it", "[unit][foundation]") {
    Signal<> signal;
    int early = 0;
    Connection victim;
    victim = signal.connect([&] { ++early; });
    const Connection killer = signal.connect([&] { victim.disconnect(); });
    signal.emit();
    signal.emit();
    REQUIRE(early == 1);
}

TEST_CASE("A slot connected during delivery is first called by the next emit",
          "[unit][foundation]") {
    Signal<> signal;
    int added = 0;
    int adders = 0;
    Connection extra;
    const Connection adder = signal.connect([&] {
        ++adders;
        if (adders == 1) {
            extra = signal.connect([&] { ++added; });
        }
    });
    signal.emit();
    REQUIRE(added == 0);
    signal.emit();
    REQUIRE(added == 1);
    REQUIRE(adders == 2);
}

TEST_CASE("A slot may emit the same Signal again", "[unit][foundation]") {
    Signal<int> signal;
    std::vector<int> seen;
    const Connection c = signal.connect([&](int v) {
        seen.push_back(v);
        if (v > 0) {
            signal.emit(v - 1);
        }
    });
    signal.emit(2);
    REQUIRE(seen == std::vector<int>{2, 1, 0});
}

TEST_CASE("A slot disconnected during a nested emit is not called by the outer one",
          "[unit][foundation]") {
    Signal<int> signal;
    int victimCalls = 0;
    Connection victim;
    const Connection first = signal.connect([&](int v) {
        if (v == 1) {
            signal.emit(0);
        }
    });
    const Connection killer = signal.connect([&](int v) {
        if (v == 0) {
            victim.disconnect();
        }
    });
    victim = signal.connect([&](int) { ++victimCalls; });
    signal.emit(1);
    REQUIRE(victimCalls == 0);
}

TEST_CASE("Destroying the Signal during delivery skips the slots not yet called",
          "[unit][foundation]") {
    auto signal = std::make_unique<Signal<>>();
    int first = 0;
    int second = 0;
    const Connection c1 = signal->connect([&] {
        ++first;
        signal.reset();
    });
    const Connection c2 = signal->connect([&] { ++second; });
    signal->emit();
    REQUIRE(first == 1);
    REQUIRE(second == 0);
}

TEST_CASE("A Connection that outlives its Signal is inert", "[unit][foundation]") {
    Connection c;
    {
        Signal<> signal;
        c = signal.connect([] {});
    }
    c.disconnect();
    c.disconnect();
    SUCCEED();  // destruction of c follows
}

TEST_CASE("A moved Connection keeps the slot and the source is empty", "[unit][foundation]") {
    Signal<> signal;
    int calls = 0;
    Connection a = signal.connect([&] { ++calls; });
    Connection b = std::move(a);
    a.disconnect();  // NOLINT(bugprone-use-after-move) moved-from is defined: empty
    signal.emit();
    REQUIRE(calls == 1);
    b.disconnect();
    signal.emit();
    REQUIRE(calls == 1);
}

TEST_CASE("Move assignment disconnects what the target held", "[unit][foundation]") {
    Signal<> signal;
    int first = 0;
    int second = 0;
    Connection target = signal.connect([&] { ++first; });
    Connection source = signal.connect([&] { ++second; });
    target = std::move(source);
    signal.emit();
    REQUIRE(first == 0);
    REQUIRE(second == 1);
    source.disconnect();  // NOLINT(bugprone-use-after-move) moved-from is defined: empty
    signal.emit();
    REQUIRE(second == 2);
}

TEST_CASE("Signal is neither copyable nor movable and Connection is move-only",
          "[unit][foundation]") {
    STATIC_REQUIRE_FALSE(std::is_copy_constructible_v<Signal<int>>);
    STATIC_REQUIRE_FALSE(std::is_copy_assignable_v<Signal<int>>);
    STATIC_REQUIRE_FALSE(std::is_move_constructible_v<Signal<int>>);
    STATIC_REQUIRE_FALSE(std::is_move_assignable_v<Signal<int>>);
    STATIC_REQUIRE_FALSE(std::is_copy_constructible_v<Connection>);
    STATIC_REQUIRE_FALSE(std::is_copy_assignable_v<Connection>);
    STATIC_REQUIRE(std::is_nothrow_move_constructible_v<Connection>);
    STATIC_REQUIRE(std::is_nothrow_move_assignable_v<Connection>);
}

namespace {
// Owned by a slot's captures: its destructor runs when that slot is destroyed.
struct Holder {
    Connection connection;
};
}  // namespace

TEST_CASE("A slot's destructor may disconnect from the same Signal", "[unit][foundation]") {
    Signal<> signal;
    int calls = 0;
    auto holder = std::make_shared<Holder>();
    Connection first = signal.connect([holder] {});
    holder->connection = signal.connect([&] { ++calls; });
    holder.reset();      // the first slot is now the only owner
    first.disconnect();  // destroying the first slot disconnects the second
    signal.emit();
    REQUIRE(calls == 0);
}

TEST_CASE("Destroying a Signal whose slot owns a Connection to it is safe", "[unit][foundation]") {
    {
        Signal<> signal;
        auto holder = std::make_shared<Holder>();
        holder->connection = signal.connect([holder] {});  // the subscription keeps its owner alive
        auto first = std::make_shared<Holder>();
        auto second = std::make_shared<Holder>();
        first->connection = signal.connect([first, second] {});
        second->connection = signal.connect([first, second] {});
    }
    SUCCEED();
}

TEST_CASE("Self move-assignment keeps the slot", "[unit][foundation]") {
    Signal<> signal;
    int calls = 0;
    Connection c = signal.connect([&] { ++calls; });
    Connection& alias = c;
    c = std::move(alias);  // NOLINT(bugprone-use-after-move) self-move must be harmless
    signal.emit();
    REQUIRE(calls == 1);
}

TEST_CASE("A Signal destroyed during a nested emit stops the outer delivery",
          "[unit][foundation]") {
    auto signal = std::make_unique<Signal<int>>();
    int outerLater = 0;
    int after = 0;
    const Connection c1 = signal->connect([&](int v) {
        if (v == 1) {
            signal->emit(0);
            ++after;  // the slot that emitted resumes safely
        } else {
            signal.reset();
        }
    });
    const Connection c2 = signal->connect([&](int) { ++outerLater; });
    signal->emit(1);
    REQUIRE(outerLater == 0);
    REQUIRE(after == 1);
}

TEST_CASE("A slot connected during a delivery is called by a nested emit in it",
          "[unit][foundation]") {
    Signal<int> signal;
    int added = 0;
    Connection extra;
    const Connection c = signal.connect([&](int v) {
        if (v == 1) {
            extra = signal.connect([&](int) { ++added; });
            signal.emit(0);  // a nested emit is a next emit
        }
    });
    signal.emit(1);
    REQUIRE(added == 1);
}

TEST_CASE("A slot may disconnect and reconnect itself", "[unit][foundation]") {
    Signal<> signal;
    int calls = 0;
    Connection self;
    std::function<void()> slot = [&] {
        ++calls;
        self.disconnect();
        self = signal.connect(slot);
    };
    self = signal.connect(slot);
    signal.emit();
    signal.emit();
    REQUIRE(calls == 2);
}

TEST_CASE("A throwing slot leaves the Signal usable", "[unit][foundation]") {
    Signal<> signal;
    int calls = 0;
    Connection thrower = signal.connect([] { throw 1; });
    const Connection counter = signal.connect([&] { ++calls; });
    REQUIRE_THROWS(signal.emit());
    REQUIRE(calls == 0);
    thrower.disconnect();  // the delivery depth was restored, so this sweeps
    signal.emit();
    REQUIRE(calls == 1);
}

TEST_CASE("Move assignment may destroy the object that holds the target", "[unit][foundation]") {
    Signal<> signal;
    int fresh = 0;
    auto owner = std::make_shared<Holder>();
    Holder* raw = owner.get();
    raw->connection = signal.connect([owner] {});
    owner.reset();                                       // the slot is now the last owner of *raw
    raw->connection = signal.connect([&] { ++fresh; });  // destroys *raw: no member access after
    signal.emit();
    REQUIRE(fresh == 0);  // *raw died with the Connection it had just taken in
}
