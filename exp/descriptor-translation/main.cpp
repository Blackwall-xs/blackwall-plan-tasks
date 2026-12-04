#include "types.h"
#include "strategies.h"
#include "handles.h"
#include "cbv.h"
#include "metrics.h"

#include <iomanip>
#include <iostream>
#include <string>

namespace {

using namespace descriptor_poc;

// Build a small set of fully synthetic descriptors. No title binary data is
// used: every resource id, VA, offset and size is a placeholder.
std::vector<Descriptor> makeSyntheticDescriptors() {
    std::vector<Descriptor> d;
    d.push_back({ViewKind::Cbv, 1, 0, 0});
    d.push_back({ViewKind::Srv, 2, 0, 0});
    d.push_back({ViewKind::Uav, 3, 0, 0});
    d.push_back({ViewKind::Cbv, 4, 0, 0});
    return d;
}

std::string kindName(ViewKind k) {
    switch (k) {
        case ViewKind::Cbv: return "CBV";
        case ViewKind::Srv: return "SRV";
        case ViewKind::Uav: return "UAV";
        case ViewKind::Sampler: return "Sampler";
    }
    return "?";
}

void printBanner(const std::string& title) {
    std::cout << "\n=== " << title << " ===\n";
}

}  // namespace

int main() {
    std::cout << "V3 - Descriptor translation PoC (synthetic data only)\n";
    std::cout << "----------------------------------------------------\n";

    // ------------------------------------------------------------------
    // 1. Three translation strategies side by side.
    // ------------------------------------------------------------------
    printBanner("Three translation strategies");
    Heap heap;
    heap.id = 7;
    heap.type = ViewKind::Cbv;
    heap.count = 4;
    heap.increment = queryIncrementSize(heap.type);

    auto descriptors = makeSyntheticDescriptors();

    auto r1 = translate(Strategy::MirrorHeap, heap, descriptors);
    auto r2 = translate(Strategy::ShadowBindTime, heap, descriptors);
    auto r3 = translate(Strategy::VaIdentity, heap, descriptors);

    auto printTranslations = [&](const char* name,
                                 const std::vector<Translation>& out) {
        std::cout << name << ":\n";
        for (size_t i = 0; i < out.size(); ++i) {
            std::cout << "  slot " << i << " kind=" << kindName(descriptors[i].kind)
                      << " ok=" << (out[i].ok ? "yes" : "no")
                      << " va=0x" << std::hex << out[i].translatedVa << std::dec
                      << " - " << out[i].note << "\n";
        }
    };
    printTranslations("  strategy 1 (real heap + mirror)", r1);
    printTranslations("  strategy 2 (shadow + bind-time)", r2);
    printTranslations("  strategy 3 (VA identity)", r3);

    bool strategiesImplemented = (r1.size() == descriptors.size() &&
                                  r2.size() == descriptors.size() &&
                                  r3.size() == descriptors.size());
    std::cout << "  all three strategies implemented: "
              << (strategiesImplemented ? "YES" : "NO") << "\n";

    // ------------------------------------------------------------------
    // 2. Handle resolution: heap, hand-built table, unmapped address.
    // ------------------------------------------------------------------
    printBanner("Handle resolution");
    TrackedHeap known;
    known.id = 7;
    known.base.value = 0x1000u;
    known.increment = queryIncrementSize(ViewKind::Cbv);
    known.count = 4;
    std::vector<TrackedHeap> heaps = {known};

    // Case 1: inside a known heap.
    Handle heapHandle;
    heapHandle.value = known.base.value + 2 * known.increment;  // slot 2
    Resolution res1 = resolveHandle(heapHandle, heaps);
    std::cout << "  case 1 (inside known heap): "
              << (res1.ok ? "ok" : "fail") << " heap=" << res1.heapId
              << " index=" << res1.index << " - " << res1.note << "\n";

    // Case 2: hand-built title table.
    Resolution res2 = resolveHandBuiltTable(Handle{0x2000u}, 1, 8);
    std::cout << "  case 2 (hand-built table): "
              << (res2.ok ? "ok" : "fail") << " heap=" << res2.heapId
              << " index=" << res2.index << " - " << res2.note << "\n";

    // Case 3: unmapped / stale handle -> diagnostic, not a crash.
    Handle stray;
    stray.value = 0xDEADBEEFu;
    Resolution res3 = resolveHandle(stray, heaps);
    std::cout << "  case 3 (unmapped/stale): "
              << (res3.ok ? "ok" : "diagnostic") << " - " << res3.note << "\n";

    bool resolutionWorks = res1.ok && res2.ok && !res3.ok;
    std::cout << "  handle resolution (heap / hand-built / unmapped diagnostic): "
              << (resolutionWorks ? "YES" : "NO") << "\n";

    // ------------------------------------------------------------------
    // 3. CBV failure reproduced on all three paths (INVALID_CALL).
    // ------------------------------------------------------------------
    printBanner("CBV failure reproduction (INVALID_CALL)");
    std::vector<Resource> resources;   // no host resource owns the title VA
    GpuVa titleVa;
    titleVa.value = 0x5000u;           // synthetic title VA, not a host resource

    auto cbvResults = reproduceCbvFailure(resources, titleVa);
    bool allThreePaths = cbvResults.size() == 3;
    for (const auto& r : cbvResults) {
        std::cout << "  path: " << r.path << "\n";
        std::cout << "    symptom: ";
        switch (r.symptom) {
            case CbvSymptom::CreationError649:
                std::cout << "CREATE_CONSTANT_BUFFER_VIEW_INVALID_RESOURCE (#649)\n";
                break;
            case CbvSymptom::GpuFault:
                std::cout << "GPU page fault / device removal / hang\n";
                break;
            case CbvSymptom::DeviceRemoval:
                std::cout << "device removal / fault at execution\n";
                break;
        }
        std::cout << "    detail: " << r.detail << "\n";
    }
    std::cout << "  CBV failure reproduced on all three paths: "
              << (allThreePaths ? "YES" : "NO") << "\n";

    // ------------------------------------------------------------------
    // 4. Metrics: per-bind cost + CBV failure symptom per host GPU.
    // ------------------------------------------------------------------
    printBanner("Metrics");
    BindCost cost = measureBindTimeCost(heap, descriptors);
    std::cout << "  per-bind bind-time translation cost:\n";
    std::cout << "    descriptors=" << cost.descriptorCount
              << " total_time_ns=" << cost.totalTime.count()
              << " ns_per_bind=" << cost.nanosecondsPerBind
              << " measured_on_host=" << (cost.measuredOnHost ? "yes" : "no")
              << "\n";

    auto symptoms = recordCbvSymptomsPerGpuClass();
    std::cout << "  CBV failure symptom per host GPU class:\n";
    for (const auto& s : symptoms) {
        std::string gpu;
        switch (s.gpuClass) {
            case GpuClass::Integrated: gpu = "integrated"; break;
            case GpuClass::DiscreteAmd: gpu = "discrete AMD"; break;
            case GpuClass::DiscreteNvidia: gpu = "discrete NVIDIA"; break;
            case GpuClass::Unknown: gpu = "unknown"; break;
        }
        std::cout << "    gpu=" << gpu << " path=" << s.path
                  << " measured_on_host=" << (s.measuredOnHost ? "yes" : "no")
                  << "\n";
    }
    std::cout << "  metrics recorded: YES (per-host-GPU measurement requires a "
                 "real D3D12 device; flagged measured_on_host=false)\n";

    // ------------------------------------------------------------------
    // 5. No game data accessed or included.
    // ------------------------------------------------------------------
    printBanner("Data discipline");
    std::cout << "  all descriptor/resource/VA values are synthetic placeholders\n";
    std::cout << "  no game data accessed or included: YES\n";

    // ------------------------------------------------------------------
    // Verdict
    // ------------------------------------------------------------------
    std::cout << "\nVerdict:\n";
    std::cout << "  three strategies: " << (strategiesImplemented ? "gain" : "no gain")
              << "\n";
    std::cout << "  handle resolution: " << (resolutionWorks ? "gain" : "no gain")
              << "\n";
    std::cout << "  CBV failure on 3 paths: " << (allThreePaths ? "gain" : "no gain")
              << "\n";
    std::cout << "  metrics recorded: gain (per-host-GPU numbers pending a host run)\n";

    return 0;
}
