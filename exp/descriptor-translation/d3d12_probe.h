#pragma once

// Windows only, for the reason written in d3d12_host.h: it includes that
// header, so it is empty on every platform without the Windows SDK.
#if defined(_WIN32)

// The three CBV paths from E4 section 6.3, executed on a real host device:
//
//   path A: CreateConstantBufferView with a title-shaped (unmapped) address
//   path B: raw descriptor bytes written straight into a shader-visible heap
//   path C: root CBV (SetComputeRootConstantBufferView) with a title address
//
// Each probe first runs a control with a valid descriptor on the same pipeline
// and reads the result back, so a fault in the probe cannot be blamed on a
// broken fixture. Every probe runs on its own device: a GPU fault removes the
// device and the next probe needs a live one.

#include "d3d12_host.h"

#include <string>
#include <vector>

namespace descriptor_poc {

struct CbvProbeResult {
    std::string path;          // short path name
    std::string detail;        // what was called
    bool controlOk = false;    // valid descriptor executed and read back
    std::string controlDetail;
    bool faulted = false;      // device removed / hang / timeout
    bool timedOut = false;     // fence never signalled
    std::string symptom;       // observed symptom in words
    std::string removedReason;
    bool debugMessageSeen = false;
    std::string debugDetail;   // validation message id and text, if any
    std::string extra;         // extra observations for this path
    bool apiError = false;     // an API call returned a failure HRESULT
    std::string apiErrorDetail;
    bool measuredOnHost = true;
};

// Path A on its own device.
CbvProbeResult probePathCreateConstantBufferView();

// Paths B and C: control dispatch, then the faulting dispatch, on one device
// each.
CbvProbeResult probePathRawDescriptorBytes();
CbvProbeResult probePathRootCbv();

// All three, in the order above.
std::vector<CbvProbeResult> probeCbvPathsOnHost();

}  // namespace descriptor_poc

#endif  // defined(_WIN32)
