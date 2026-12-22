#pragma once

namespace ms::application {

// Keeps the display awake (port, ARCHITECTURE.md §7.3, REQ-PERF-008).
class KeepAwake {
public:
    KeepAwake() = default;
    KeepAwake(const KeepAwake&) = delete;
    KeepAwake& operator=(const KeepAwake&) = delete;
    KeepAwake(KeepAwake&&) = delete;
    KeepAwake& operator=(KeepAwake&&) = delete;
    virtual ~KeepAwake() = default;

    virtual void setKeepAwake(bool on) = 0;  // Thread: main; idempotent
};

// The adapter where the display cannot be held awake (an app extension must not reach
// UIApplication).
class NoKeepAwake final : public KeepAwake {
public:
    void setKeepAwake(bool /*on*/) override {}
};

}  // namespace ms::application
