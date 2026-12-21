#pragma once
#include "ms/foundation/Clock.h"

namespace ms::foundation {
class RealClock final
    : public Other<int, 2>,
      public ::ms::foundation::Clock {};
}
