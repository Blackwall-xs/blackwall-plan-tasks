#include "types.h"

namespace descriptor_poc {

// Synthetic placeholder. Real code queries the host device once per heap type
// and caches the result; it never hardcodes a value (E4 section 3.4).
uintptr_t queryIncrementSize(ViewKind /*type*/) {
    // Placeholder: the real value comes from GetDescriptorHandleIncrementSize
    // on the host device and varies by hardware. Returning a small nonzero
    // value keeps the PoC's index arithmetic well-defined without pretending
    // it is a real console or driver increment.
    return 64u;
}

}  // namespace descriptor_poc
