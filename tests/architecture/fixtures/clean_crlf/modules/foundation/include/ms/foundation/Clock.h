#pragma once
namespace ms::foundation {
class Clock {
public:
    virtual ~Clock() = default;
};
// class Ghost : public Clock {
/* struct Ghost2 : Clock { */
enum class Mode : int { a };
class TimedClock : public Clock {};  // a port that refines a port
}
