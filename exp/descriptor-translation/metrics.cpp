#include "metrics.h"
#include "strategies.h"

namespace descriptor_poc {

BindCost measureBindTimeCost(const Heap& heap,
                             const std::vector<Descriptor>& descriptors) {
    BindCost cost;
    cost.descriptorCount = static_cast<uint32_t>(descriptors.size());
    if (descriptors.empty()) {
        cost.nanosecondsPerBind = 0.0;
        return cost;
    }
    const auto start = std::chrono::steady_clock::now();
    // Strategy 2: translate each descriptor on demand into a scratch
    // shader-visible heap at bind time.
    (void)shadowBindTimeTranslate(heap, descriptors);
    const auto end = std::chrono::steady_clock::now();
    cost.totalTime = end - start;
    cost.nanosecondsPerBind =
        static_cast<double>(cost.totalTime.count()) /
        static_cast<double>(descriptors.size());
    // measuredOnHost stays false: real per-bind timing requires a host D3D12
    // device and GPU-lifetime-managed scratch ring (E4 section 4.3).
    return cost;
}

std::vector<CbvSymptomRecord> recordCbvSymptomsPerGpuClass() {
    std::vector<CbvSymptomRecord> out;
    const std::vector<GpuClass> classes = {
        GpuClass::Integrated, GpuClass::DiscreteAmd, GpuClass::DiscreteNvidia,
        GpuClass::Unknown};
    // Expected symptom per path from E4 section 6.3. Per-driver symptoms
    // depend on the host GPU and are evidence level C until measured on a
    // real device.
    for (GpuClass g : classes) {
        out.push_back({g, "CreateConstantBufferView with title address",
                       CbvSymptom::CreationError649,
                       "debug layer #649; call returns void, missed without validation",
                       false});
        out.push_back({g, "raw console descriptor bytes in shader-visible heap",
                       CbvSymptom::GpuFault,
                       "GPU page fault / device removal / hang, no API error",
                       false});
        out.push_back({g, "root CBV (SetGraphicsRootConstantBufferView)",
                       CbvSymptom::DeviceRemoval,
                       "device removal or fault at GPU execution",
                       false});
    }
    return out;
}

}  // namespace descriptor_poc
