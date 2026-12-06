#pragma once

// Windows only, for the reason written in d3d12_host.h: it includes that
// header, so it is empty on every platform without the Windows SDK.
#if defined(_WIN32)

// Per-bind cost of the three descriptor translation strategies, measured on a
// real host device. The cost of a bind is the CPU work the runner does between
// "the title asks for descriptor N" and "the descriptor is in a shader-visible
// heap and the table is bound": descriptor creation or copy plus the bind call
// itself. Strategy 3 (VA identity) has no per-descriptor work at all, which is
// the lower bound every other strategy pays against.

#include "d3d12_host.h"

#include <cstdint>
#include <string>

namespace descriptor_poc {

struct HostBindCost {
    uint32_t slots = 0;        // descriptors per pass
    uint32_t passes = 0;       // timed passes per strategy
    double nsPerBindMirror = 0.0;    // strategy 1: CopyDescriptorsSimple + bind
    double nsPerBindShadow = 0.0;    // strategy 2: CreateConstantBufferView + bind
    double nsPerBindIdentity = 0.0;  // strategy 3: bind only (lower bound)
    double nsPerBindBindOnly = 0.0;  // = identity, kept for the readme table
    uint32_t incrementCbvSrvUav = 0; // queried, never hardcoded
    uint32_t incrementSampler = 0;
    uint32_t incrementRtv = 0;
    uint32_t incrementDsv = 0;
    bool measuredOnHost = false;
    std::string note;
};

// Measure the three strategies on `host`. Returns measuredOnHost=false with a
// note when the fixture could not be built.
HostBindCost measureHostBindCost(HostDevice& host, uint32_t slots,
                                 uint32_t passes);

}  // namespace descriptor_poc

#endif  // defined(_WIN32)
