#pragma once
#include "ms/foundation/Clock.h"

inline const char* kText = R"doc(
/* an unterminated comment and a quote "
)doc";
struct RealClock : ms::foundation::Clock {};
