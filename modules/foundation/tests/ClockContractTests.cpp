#include "ClockContract.h"
#include "ManualClock.h"

#include "ms/foundation/SteadyClock.h"

#include <memory>

TEST_CASE("contract.Clock: SteadyClock", "[contract][Clock]") {
    runClockContract([] { return std::make_unique<ms::foundation::SteadyClock>(); });
}

TEST_CASE("contract.Clock: ManualClock", "[contract][Clock]") {
    runClockContract([] { return std::make_unique<ms::foundation::ManualClock>(); });
}
