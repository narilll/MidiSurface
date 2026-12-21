// Two threads, released together, race on a copy of an 8-byte struct, which -O1 emits as a load
// and a store. A copy the compiler emits as memcpy is not reported; which copies those are depends
// on type and context (TESTING.md section 3.8, section 9 rule 6). The empty asm statements with a
// memory clobber stop the compiler from hoisting or removing the accesses.
#include <cstdint>
#include <cstdio>
#include <latch>
#include <thread>

struct P {
    std::int64_t v;
};

static P shared{0};

int main() {
    std::latch go{2};
    std::int64_t sink = 0;
    std::thread writer([&] {
        go.arrive_and_wait();
        for (std::int64_t i = 0; i < 100000; ++i) {
            shared = P{i};
            asm volatile("" ::: "memory");
        }
    });
    go.arrive_and_wait();
    for (int i = 0; i < 100000; ++i) {
        P copy = shared;
        asm volatile("" : : "r"(copy.v) : "memory");
        sink += copy.v;
    }
    writer.join();
    std::printf("%lld\n", static_cast<long long>(sink));
    return 0;
}
