#pragma once

#include "types.h"
#include "cbv.h"
#include <chrono>
#include <cstddef>
#include <string>
#include <vector>

namespace descriptor_poc {

// Host GPU class the symptom is recorded against. The actual per-driver
// symptom depends on the host and must be measured on a real device (E4
// section 6.3, evidence C); the PoC records the expected symptom matrix and
// the measurement harness.
enum class GpuClass { Unknown, Integrated, DiscreteAmd, DiscreteNvidia };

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
