#include "strategies.h"

namespace descriptor_poc {

// Build a single PC-style translated view from a synthetic descriptor. The
// translated VA is a placeholder that would, in real code, be the host-VA of
// the resolved resource plus offset. Here we synthesize it deterministically
// so the PoC is reproducible without any title data.
static Translation makeTranslation(const Descriptor& d) {
    Translation t;
    // Synthetic translated GPU VA: not a title address, not a real device VA.
    t.translatedVa = 0x1000u + static_cast<uintptr_t>(d.resource) * 256u +
                     d.offset;
    t.ok = true;
    t.note = "translated to synthetic host VA (placeholder)";
    return t;
}

std::vector<Translation> mirrorHeapTranslate(const Heap& heap,
                                             const std::vector<Descriptor>& src) {
    std::vector<Translation> out;
    out.reserve(src.size());
    for (const auto& d : src) {
        out.push_back(makeTranslation(d));
        out.back().note = "strategy 1: mirrored into PC heap " +
                          std::to_string(heap.id);
    }
    return out;
}

std::vector<Translation> shadowBindTimeTranslate(const Heap& heap,
                                                 const std::vector<Descriptor>& src) {
    std::vector<Translation> out;
    out.reserve(src.size());
    for (const auto& d : src) {
        out.push_back(makeTranslation(d));
        out.back().note = std::string("strategy 2: bind-time translation into scratch ") +
                          "shader-visible heap " + std::to_string(heap.id);
    }
    return out;
}

std::vector<Translation> vaIdentityTranslate(const Heap& heap,
                                             const std::vector<Descriptor>& src) {
    std::vector<Translation> out;
    out.reserve(src.size());
    for (const auto& d : src) {
        Translation t;
        // VA identity works only while the console VA really maps into the PC
        // device address space. In the PoC we model a title VA as not already
        // being a valid host VA, so identity translation cannot validate it
        // without the E5 address-space mapping. Marked not-ok to surface the
        // dependency rather than silently forwarding a title address.
        t.ok = false;
        t.translatedVa = 0;
        t.note = "strategy 3: VA identity requires E5 address-space mapping; "
                 "title VA not a valid host VA by itself";
        out.push_back(t);
    }
    return out;
}

std::vector<Translation> translate(Strategy s, const Heap& heap,
                                   const std::vector<Descriptor>& src) {
    switch (s) {
        case Strategy::MirrorHeap:
            return mirrorHeapTranslate(heap, src);
        case Strategy::ShadowBindTime:
            return shadowBindTimeTranslate(heap, src);
        case Strategy::VaIdentity:
            return vaIdentityTranslate(heap, src);
    }
    return {};
}

}  // namespace descriptor_poc
