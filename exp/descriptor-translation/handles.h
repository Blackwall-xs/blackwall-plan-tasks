#pragma once

#include "types.h"
#include <vector>
#include <optional>
#include <string>

namespace descriptor_poc {

// Outcome of resolving a console handle to a (heap, index) pair the runner
// can translate.
struct Resolution {
    bool ok = false;
    HeapId heapId = 0;
    uint32_t index = 0;
    std::string note;
};

// Tracked heap the runner knows about (created by the runner or observed).
struct TrackedHeap {
    HeapId id = 0;
    Handle base = {};       // synthetic base handle of the heap
    uintptr_t increment = 0; // queried console increment for this heap type
    uint32_t count = 0;
};

// Case 1: handle inside a heap the runner knows about. Compute the index
// from the offset and the heap's console increment.
Resolution resolveInHeap(const TrackedHeap& heap, Handle handle);

// Case 2: handle inside title memory that is not a heap object - the title
// built a table by hand. Treat the memory as a raw descriptor array and
// translate the range named by the root signature.
Resolution resolveHandBuiltTable(Handle tableBase, uint32_t slot,
                                 uint32_t tableSize);

// Case 3: unmapped or stale handle - must be a diagnostic, not a crash.
Resolution resolveUnmapped(Handle handle);

// Resolve a handle through all three cases in order.
Resolution resolveHandle(Handle handle,
                         const std::vector<TrackedHeap>& heaps);

}  // namespace descriptor_poc
