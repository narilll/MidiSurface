#include "LoggerContract.h"
#include "RecordingLogger.h"

#include <memory>

TEST_CASE("contract.Logger: RecordingLogger", "[contract][Logger]") {
    runLoggerContract([] { return std::make_unique<ms::foundation::RecordingLogger>(); });
}
