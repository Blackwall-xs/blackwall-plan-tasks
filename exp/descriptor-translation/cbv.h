#pragma once

#include "types.h"
#include <vector>
#include <string>

namespace descriptor_poc {

// Validation outcome for a PC constant buffer view. Mirrors the documented PC
// checks (E4 section 6.2): the buffer location must belong to a known
// resource, be aligned to constant-buffer placement alignment, and the size
// must be a multiple of the alignment and not overrun the resource.
enum class CbvCheck { Ok, InvalidResource, Unaligned, SizeOverrun };

// Validate a CBV as PC D3D12 would. Returns Ok only when the location is
// inside a registered resource, aligned and bounded.
CbvCheck validateCbv(const std::vector<Resource>& resources,
                     GpuVa location, uintptr_t size);

// Symptom observed on each of the three CBV paths when a title VA reaches the
// PC driver without translation (E4 section 6.3).
enum class CbvSymptom {
    CreationError649,   // debug layer: CREATE_CONSTANT_BUFFER_VIEW_INVALID_RESOURCE
    GpuFault,           // page fault / device removal / hang, no API error
    DeviceRemoval       // root-CBV path: device removed at execution
};

struct CbvPathResult {
    CbvSymptom symptom;
    std::string path;
    std::string detail;
};

// Path 1: runner calls CreateConstantBufferView with a translated-but-not-
// remapped VA. The call returns void; without the debug layer the failure is
// invisible at the API level.
CbvPathResult pathCreateConstantBufferView(const std::vector<Resource>& resources,
                                           GpuVa titleVa, uintptr_t size);

// Path 2: runner copies the title's descriptor bytes straight into a
// shader-visible PC heap. The GPU dereferences the descriptor's VA directly;
// nowhwere at API level to catch it.
CbvPathResult pathRawDescriptorBytes(const std::vector<Resource>& resources,
                                     GpuVa titleVa);

// Path 3: root CBV via SetGraphicsRootConstantBufferView with the title's VA.
// Nothing at bind time; device removal or fault at execution.
CbvPathResult pathRootCbv(GpuVa titleVa);

// Model the INVALID_CALL on all three paths, returning one result per path.
// Nothing here talks to a D3D12 device: the per-path symptom comes from the
// E4 expected-symptom model, so this models the failure rather than
// reproducing it on a host.
std::vector<CbvPathResult> reproduceCbvFailure(const std::vector<Resource>& resources,
                                               GpuVa titleVa);

}  // namespace descriptor_poc
