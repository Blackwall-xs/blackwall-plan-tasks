#include "cbv.h"

namespace descriptor_poc {

// Synthetic placeholder for the PC constant-buffer placement alignment. Real
// code queries the device; this value is public API documentation, not title
// data, but the PoC treats it as a runtime value to avoid hardcoding.
static uintptr_t cbvPlacementAlignment() {
    return 256u;  // placeholder; real code: D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT
}

CbvCheck validateCbv(const std::vector<Resource>& resources,
                     GpuVa location, uintptr_t size) {
    const uintptr_t align = cbvPlacementAlignment();
    // Alignment requirement (E4 section 6.4 rule 4).
    if (location.value % align != 0) {
        return CbvCheck::Unaligned;
    }
    // Must belong to a known resource.
    bool inside = false;
    for (const auto& res : resources) {
        if (location.value >= res.base.value &&
            location.value < res.base.value + res.size) {
            inside = true;
            break;
        }
    }
    if (!inside) {
        return CbvCheck::InvalidResource;
    }
    // Size bounded by the resource end.
    for (const auto& res : resources) {
        if (location.value >= res.base.value) {
            uintptr_t room = (res.base.value + res.size) - location.value;
            if (size % align != 0 || size > room) {
                return CbvCheck::SizeOverrun;
            }
            return CbvCheck::Ok;
        }
    }
    return CbvCheck::InvalidResource;
}

CbvPathResult pathCreateConstantBufferView(const std::vector<Resource>& resources,
                                           GpuVa titleVa, uintptr_t size) {
    CbvPathResult r;
    r.path = "CreateConstantBufferView with title address";
    CbvCheck c = validateCbv(resources, titleVa, size);
    if (c == CbvCheck::Ok) {
        r.symptom = CbvSymptom::CreationError649; // not reached for a bad VA
        r.detail = "CBV accepted (title VA happened to map to a known resource)";
        return r;
    }
    // CreateConstantBufferView returns void; the runtime reports
    // CREATE_CONSTANT_BUFFER_VIEW_INVALID_RESOURCE (#649) through the debug
    // layer. A runner without validation misses it. This is the INVALID_CALL.
    r.symptom = CbvSymptom::CreationError649;
    r.detail = "debug layer: CREATE_CONSTANT_BUFFER_VIEW_INVALID_RESOURCE (#649); "
               "call returns void, so a runner without the debug layer misses it";
    return r;
}

CbvPathResult pathRawDescriptorBytes(const std::vector<Resource>& resources,
                                     GpuVa titleVa) {
    CbvPathResult r;
    r.path = "raw console descriptor bytes in shader-visible heap";
    // Validate as if the descriptor's VA were a title VA. It is not inside any
    // host resource, so the GPU dereferences a bad VA directly.
    (void)validateCbv(resources, titleVa, 0u);
    r.symptom = CbvSymptom::GpuFault;
    r.detail = "GPU page fault, device removal or hang; no API-level error and "
               "no debug message pointing at the descriptor";
    return r;
}

CbvPathResult pathRootCbv(GpuVa /*titleVa*/) {
    CbvPathResult r;
    r.path = "root CBV (SetGraphicsRootConstantBufferView with title VA)";
    r.symptom = CbvSymptom::DeviceRemoval;
    r.detail = "nothing at bind time; device removal or fault at GPU execution; "
               "the debug layer may only complain about alignment if at all";
    return r;
}

std::vector<CbvPathResult> reproduceCbvFailure(const std::vector<Resource>& resources,
                                               GpuVa titleVa) {
    std::vector<CbvPathResult> out;
    out.reserve(3);
    out.push_back(pathCreateConstantBufferView(resources, titleVa, 0u));
    out.push_back(pathRawDescriptorBytes(resources, titleVa));
    out.push_back(pathRootCbv(titleVa));
    return out;
}

}  // namespace descriptor_poc
