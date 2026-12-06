#pragma once

// Windows only. This file needs the D3D12 headers (<windows.h>, <d3d12.h>,
// <dxgi1_6.h>, <wrl/client.h>), which only the Windows SDK provides, so the
// whole file is empty on every other platform. main.cpp guards its own use of
// the host device path the same way and falls back to the device-free model,
// so the demo still builds and runs where the host device cannot exist. That
// keeps the Linux CI job (.github/workflows/ci.yml), which builds every exp/
// demo, building this one; a green Linux run says nothing about the device
// path, which needs Windows and a hardware adapter by design.
#if defined(_WIN32)

// Host D3D12 device for the V3 descriptor-translation PoC.
//
// Nothing here is vendor specific. The device is chosen by capability only:
// every adapter DXGI reports is tried in preference order, software adapters
// are rejected, and the adapter class (integrated vs discrete) comes from
// D3D12_FEATURE_ARCHITECTURE (UMA / cache-coherent UMA), never from a vendor
// ID. There is no WARP fallback: if no hardware adapter accepts D3D12 the PoC
// reports that and stops, because a software device would not measure the
// per-bind cost of a real driver or reproduce a real GPU fault.

#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <cstdint>
#include <string>
#include <vector>

namespace descriptor_poc {

using Microsoft::WRL::ComPtr;

// Adapter class as a capability query (E5: integrated vs discrete heap
// selection). Not a vendor classification.
enum class AdapterClass { Unknown, Integrated, Discrete };

std::string adapterClassName(AdapterClass c);

struct AdapterInfo {
    std::string description;         // driver-reported name, printed only
    uint32_t vendorId = 0;           // reported, never used for branching
    uint32_t deviceId = 0;
    uint64_t dedicatedVideoMemory = 0;
    uint64_t sharedSystemMemory = 0;
    bool software = false;           // DXGI_ADAPTER_FLAG_SOFTWARE (WARP/basic render)
    bool uma = false;                // D3D12_FEATURE_DATA_ARCHITECTURE.UMA
    bool cacheCoherentUma = false;   // ...CacheCoherentUMA
    bool d3d12Supported = false;     // D3D12CreateDevice succeeded on a probe
    AdapterClass adapterClass = AdapterClass::Unknown;
    std::string driverVersion;       // empty when the driver does not answer
};

struct HostDevice {
    ComPtr<IDXGIAdapter1> adapter;
    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12CommandQueue> queue;
    AdapterInfo info;
    std::string featureLevel;   // reported, informational
    bool debugLayerEnabled = false;
};

// Every adapter DXGI reports, in the order DXGI prefers, with the D3D12
// capability probe result filled in.
std::vector<AdapterInfo> enumerateAdapters();

// Create a device and a direct command queue on the first hardware adapter
// that accepts D3D12. Returns false with a reason when no hardware device is
// available. Software/WARP adapters are skipped, never used as a fallback.
bool createHostDevice(HostDevice& out, std::string& error);

// Enable the D3D12 debug layer. Must be called before createHostDevice.
// Returns false when the optional Windows "Graphics Tools" component is not
// installed; the caller then runs without validation and says so.
bool enableD3D12DebugLayer(std::string& error);

// True when the debug layer is already enabled in this process.
bool isDebugLayerEnabled();

// Block until every command list submitted to the queue has retired.
// timedOut is set when the wait hit the timeout (which is itself a symptom of
// a wedged GPU).
bool waitForQueueIdle(HostDevice& host, uint32_t timeoutMs, bool& timedOut);

// Human readable text for a device removal reason.
std::string deviceRemovedReasonText(HRESULT reason);

}  // namespace descriptor_poc

#endif  // defined(_WIN32)
