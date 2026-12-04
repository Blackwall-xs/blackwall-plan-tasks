#pragma once

#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>
#include <optional>

namespace descriptor_poc {

// ---------------------------------------------------------------------------
// Synthetic types only.
// ---------------------------------------------------------------------------
// Data discipline (AGENTS.md section 4 and the E4 study): this PoC uses no
// descriptor size, no offset, no address and no field value taken from any
// title binary. Every value below is a synthetic placeholder. Real code
// queries the host device (GetDescriptorHandleIncrementSize, resource VA,
// placement alignment) at runtime instead of hardcoding anything here.
// ---------------------------------------------------------------------------

using ResourceId = uint32_t;
using HeapId = uint32_t;

// Descriptor kind. A view heap holds CBV/SRV/UAV mixed with one increment;
// sampler heaps are separate; RTV/DSV heaps are CPU-only and out of scope here.
enum class ViewKind { Cbv, Srv, Uav, Sampler };

// A synthetic descriptor payload. Real code builds this from a resolved
// resource plus an offset; here all fields are placeholders.
struct Descriptor {
    ViewKind kind = ViewKind::Cbv;
    ResourceId resource = 0;
    uintptr_t offset = 0;   // synthetic placeholder, not a real byte offset
    uintptr_t size = 0;     // synthetic placeholder, not a real size
};

// A console GPU handle is documented as the address of the descriptor. On PC
// the handle is opaque, so the runner re-resolves it rather than forwarding it.
struct Handle {
    uintptr_t value = 0;
    bool operator==(const Handle& o) const { return value == o.value; }
    bool operator!=(const Handle& o) const { return value != o.value; }
};

// A descriptor heap. The increment is queried from the host device at startup
// and cached; it is never a hardcoded constant.
struct Heap {
    HeapId id = 0;
    ViewKind type = ViewKind::Cbv;
    uint32_t count = 0;
    uintptr_t increment = 0;   // filled by queryIncrementSize at startup
};

// Synthetic GPU virtual address. A PC CBV/SRV/UAV stores a GPU VA inside a
// resource the device knows about; a title VA has none of those properties.
struct GpuVa {
    uintptr_t value = 0;
};

// A host resource a translated view may point at.
struct Resource {
    ResourceId id = 0;
    GpuVa base = {};
    uintptr_t size = 0;   // synthetic placeholder, not a real size
};

// Query the host device for the descriptor handle increment size for a heap
// type. Returns a synthetic placeholder in this PoC; real code calls
// ID3D12Device::GetDescriptorHandleIncrementSize once per heap type and caches.
uintptr_t queryIncrementSize(ViewKind type);

// Result of translating one descriptor.
struct Translation {
    bool ok = false;
    uintptr_t translatedVa = 0;   // synthetic output, placeholder
    std::string note;
};

}  // namespace descriptor_poc
