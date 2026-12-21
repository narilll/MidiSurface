#include "ms/control_engine/ValueStore.h"

namespace ms::control_engine {

ValueStore::ValueStore(std::size_t channelCount)
    : values_(channelCount), origins_(channelCount), touched_(channelCount),
      dirty_((channelCount + kWordBits - 1) / kWordBits) {}

}  // namespace ms::control_engine
