#pragma once

#include "types.h"
#include <vector>
#include <string>

namespace descriptor_poc {

// The three descriptor translation strategies from E4, implemented side by
// side. They are not mutually exclusive; the recommended base is strategy 2
// (shadow memory + bind-time translation) because it gives one place where
// every descriptor is rewritten and can be validated (E4 section 4.3).
enum class Strategy {
    MirrorHeap,     // 1. real heap plus mirror
    ShadowBindTime, // 2. shadow memory + bind-time translation
    VaIdentity      // 3. VA identity
};

// Translate a range of descriptors with strategy 1 (real heap plus mirror):
// create a PC heap of the same type and count, mirror title-written
// descriptors into it as PC descriptors built from translated resources, and
// map console handles to mirror handles.
std::vector<Translation> mirrorHeapTranslate(const Heap& heap,
                                             const std::vector<Descriptor>& src);

// Translate a range of descriptors with strategy 2 (shadow memory + bind-time
// translation): track the console heap's shadow copy in runner-owned memory
// and build the PC descriptor on demand into a scratch shader-visible heap at
// bind time. Returns one translation per input descriptor; this is the path
// whose per-bind cost is measured.
std::vector<Translation> shadowBindTimeTranslate(const Heap& heap,
                                                 const std::vector<Descriptor>& src);

// Translate a range of descriptors with strategy 3 (VA identity): map the
// title's address space into the PC device's VA space so a console VA is a
// valid PC VA, letting the title's own descriptor bytes through unchanged
// where the hardware layout matches.
std::vector<Translation> vaIdentityTranslate(const Heap& heap,
                                             const std::vector<Descriptor>& src);

// Translate using the selected strategy.
std::vector<Translation> translate(Strategy s, const Heap& heap,
                                   const std::vector<Descriptor>& src);

}  // namespace descriptor_poc
