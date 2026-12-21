#pragma once
#include "ms/foundation/Clock.h"

class JuceBridge : public juce::Clock {};
struct Wrapped : private std::Clock, public Other {};
class Outer::Impl : public ms::foundation::Clock {};
inline const char* kText = R"doc(
/* an unterminated comment and a quote "
)doc";
struct AfterRaw : ms::foundation::Clock {};
