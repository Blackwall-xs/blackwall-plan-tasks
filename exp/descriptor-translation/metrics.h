#pragma once

#include "types.h"
#include "cbv.h"
#include <chrono>
#include <cstddef>
#include <string>
#include <vector>

namespace descriptor_poc {

// Host GPU class the symptom is recorded against. The classification is a
// capability query (UMA / cache-coherent UMA), never a vendor check; the
// vendor-named members exist only so the device-free expected-symptom matrix
// can still be labelled the way E4 section 6.3 wrote it.
enum class GpuClass {
    Unknown,
    Integrated,
    Discrete,
    DiscreteAmd,
    DiscreteNvidia
};

struct CbvSymptomRecord {
    GpuClass gpuClass;
    std::string path;
    CbvSymptom symptom;
    std::string detail;
    bool measuredOnHost;   // true only after a real host-D3D12 run
};

// Per-bind bind-time translation cost (strategy 2). Measured as the time to
// translate a batch of descriptors into a scratch shader-visible heap.
struct BindCost {
    uint32_t descriptorCount = 0;
    std::chrono::nanoseconds totalTime = std::chrono::nanoseconds::zero();
    double nanosecondsPerBind = 0.0;
    bool measuredOnHost = false;
};

// Time a bind-time translation pass and report per-bind cost.
BindCost measureBindTimeCost(const Heap& heap,
                             const std::vector<Descriptor>& descriptors);

// Record the CBV failure symptom expected for each path, per host GPU class.
// measuredOnHost is false until a real host run confirms it.
std::vector<CbvSymptomRecord> recordCbvSymptomsPerGpuClass();

}  // namespace descriptor_poc
