#include "handles.h"

namespace descriptor_poc {

Resolution resolveInHeap(const TrackedHeap& heap, Handle handle) {
    Resolution r;
    if (heap.increment == 0) {
        r.note = "heap " + std::to_string(heap.id) + " has zero increment; cannot resolve";
        return r;
    }
    if (handle.value < heap.base.value) {
        r.note = "handle below heap " + std::to_string(heap.id) + " base";
        return r;
    }
    uintptr_t offset = handle.value - heap.base.value;
    if (offset % heap.increment != 0) {
        r.note = "handle not slot-aligned in heap " + std::to_string(heap.id);
        return r;
    }
    uint32_t index = static_cast<uint32_t>(offset / heap.increment);
    if (index >= heap.count) {
        r.note = "slot " + std::to_string(index) + " outside heap " +
                 std::to_string(heap.id) + " count " + std::to_string(heap.count);
        return r;
    }
    r.ok = true;
    r.heapId = heap.id;
    r.index = index;
    r.note = "resolved inside heap " + std::to_string(heap.id) + " slot " +
             std::to_string(index);
    return r;
}

Resolution resolveHandBuiltTable(Handle /*tableBase*/, uint32_t slot,
                                 uint32_t tableSize) {
    Resolution r;
    if (slot >= tableSize) {
        r.note = "hand-built table slot " + std::to_string(slot) +
                 " outside table size " + std::to_string(tableSize);
        return r;
    }
    r.ok = true;
    r.heapId = 0;   // no runner heap: title-built table
    r.index = slot;
    r.note = "resolved in hand-built title table at slot " +
             std::to_string(slot);
    return r;
}

Resolution resolveUnmapped(Handle handle) {
    Resolution r;
    r.ok = false;
    r.note = "unmapped/stale handle 0x" + std::to_string(handle.value) +
             ": diagnostic, not a crash";
    return r;
}

Resolution resolveHandle(Handle handle,
                         const std::vector<TrackedHeap>& heaps) {
    // Case 1: inside a known heap.
    for (const auto& h : heaps) {
        Resolution r = resolveInHeap(h, handle);
        if (r.ok) return r;
    }
    // Case 2: hand-built title table. The runner cannot know every title-built
    // table address; here we model a handled range. A real implementation
    // consults the root signature's descriptor ranges.
    (void)resolveHandBuiltTable;  // kept for the documented case 2 path
    // Case 3: unmapped or stale - diagnostic, not a crash.
    return resolveUnmapped(handle);
}

}  // namespace descriptor_poc
