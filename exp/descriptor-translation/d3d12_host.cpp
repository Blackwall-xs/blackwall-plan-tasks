// Windows only, for the reason written in d3d12_host.h. On any other platform
// this is an empty translation unit: the Linux CI job still compiles it, and
// main.cpp does not call into it.
#if defined(_WIN32)

#include "d3d12_host.h"

#include <cstdio>

namespace descriptor_poc {

namespace {

std::string hresultText(HRESULT hr) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "0x%08X", static_cast<unsigned>(hr));
    return std::string(buf);
}

}  // namespace

std::string adapterClassName(AdapterClass c) {
    switch (c) {
        case AdapterClass::Integrated: return "Integrated";
        case AdapterClass::Discrete: return "Discrete";
        case AdapterClass::Unknown: break;
    }
    return "Unknown";
}

std::string deviceRemovedReasonText(HRESULT reason) {
    if (reason == S_OK) return "S_OK (device present)";
    std::string text;
    switch (reason) {
        case DXGI_ERROR_DEVICE_HUNG: text = "DXGI_ERROR_DEVICE_HUNG"; break;
        case DXGI_ERROR_DEVICE_REMOVED: text = "DXGI_ERROR_DEVICE_REMOVED"; break;
        case DXGI_ERROR_DEVICE_RESET: text = "DXGI_ERROR_DEVICE_RESET"; break;
        case DXGI_ERROR_DRIVER_INTERNAL_ERROR:
            text = "DXGI_ERROR_DRIVER_INTERNAL_ERROR";
            break;
        case DXGI_ERROR_INVALID_CALL: text = "DXGI_ERROR_INVALID_CALL"; break;
        default: text = "unrecognised removal reason"; break;
    }
    return text + " (" + hresultText(reason) + ")";
}

namespace {

// This SDK's ID3D12Debug has no query method, so the PoC tracks what it asked
// for itself. Enabling is process-wide and irreversible.
bool g_debugLayerEnabled = false;

}  // namespace

bool isDebugLayerEnabled() { return g_debugLayerEnabled; }

bool enableD3D12DebugLayer(std::string& error) {
    if (g_debugLayerEnabled) return true;
    ComPtr<ID3D12Debug> debug;
    HRESULT hr = D3D12GetDebugInterface(IID_PPV_ARGS(&debug));
    if (FAILED(hr)) {
        error = "D3D12GetDebugInterface failed with " + hresultText(hr) +
                "; the optional Windows \"Graphics Tools\" component is not "
                "installed, so no validation messages can be read";
        return false;
    }
    debug->EnableDebugLayer();
    g_debugLayerEnabled = true;
    return true;
}

namespace {

// Capability classification. Never looks at the vendor ID: UMA with a
// cache-coherent view of host memory is what makes a zero-copy host heap
// work (E5 section 3.2), and that is what "integrated" means here.
void classifyAdapter(ID3D12Device* device, AdapterInfo& info) {
    D3D12_FEATURE_DATA_ARCHITECTURE arch = {};
    if (SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_ARCHITECTURE,
                                             &arch, sizeof(arch)))) {
        info.uma = arch.UMA != FALSE;
        info.cacheCoherentUma = arch.CacheCoherentUMA != FALSE;
    }
    if (info.uma || info.cacheCoherentUma) {
        info.adapterClass = AdapterClass::Integrated;
    } else {
        info.adapterClass = AdapterClass::Discrete;
    }
}

bool probeD3D12(IDXGIAdapter1* adapter) {
    return SUCCEEDED(D3D12CreateDevice(adapter, D3D_FEATURE_LEVEL_11_0,
                                       __uuidof(ID3D12Device), nullptr));
}

}  // namespace
std::vector<AdapterInfo> enumerateAdapters() {
    std::vector<AdapterInfo> out;

    ComPtr<IDXGIFactory1> factory;
    HRESULT hr = CreateDXGIFactory1(IID_PPV_ARGS(&factory));
    if (FAILED(hr)) return out;

    for (UINT i = 0;; ++i) {
        ComPtr<IDXGIAdapter1> adapter;
        if (factory->EnumAdapters1(i, &adapter) == DXGI_ERROR_NOT_FOUND) break;
        if (!adapter) continue;

        DXGI_ADAPTER_DESC1 desc = {};
        if (FAILED(adapter->GetDesc1(&desc))) continue;

        AdapterInfo info;
        info.vendorId = desc.VendorId;
        info.deviceId = desc.DeviceId;
        info.dedicatedVideoMemory = desc.DedicatedVideoMemory;
        info.sharedSystemMemory = desc.SharedSystemMemory;
        info.software = (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0;

        // Adapter name as a UTF-8 string for the report only.
        char name[256] = {0};
        WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, name,
                            sizeof(name) - 1, nullptr, nullptr);
        info.description = name;

        LARGE_INTEGER umd = {};
        if (SUCCEEDED(adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice),
                                                     &umd))) {
            char ver[64];
            std::snprintf(ver, sizeof(ver), "%u.%u.%u.%u",
                          static_cast<unsigned>((umd.HighPart >> 16) & 0xFFFF),
                          static_cast<unsigned>(umd.HighPart & 0xFFFF),
                          static_cast<unsigned>((umd.LowPart >> 16) & 0xFFFF),
                          static_cast<unsigned>(umd.LowPart & 0xFFFF));
            info.driverVersion = ver;
        }

        // Probe each adapter so the report can name its class. The temporary
        // device is released immediately; the probe device is never used for
        // measurements.
        if (!info.software) {
            ComPtr<ID3D12Device> probe;
            if (SUCCEEDED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0,
                                            IID_PPV_ARGS(&probe)))) {
                info.d3d12Supported = true;
                classifyAdapter(probe.Get(), info);
            }
        }
        out.push_back(info);
    }
    return out;
}

bool createHostDevice(HostDevice& out, std::string& error) {
    out = HostDevice{};

    ComPtr<IDXGIFactory1> factory;
    HRESULT hr = CreateDXGIFactory1(IID_PPV_ARGS(&factory));
    if (FAILED(hr)) {
        error = "CreateDXGIFactory1 failed with " + hresultText(hr);
        return false;
    }

    std::string skipped;
    for (UINT i = 0;; ++i) {
        ComPtr<IDXGIAdapter1> adapter;
        if (factory->EnumAdapters1(i, &adapter) == DXGI_ERROR_NOT_FOUND) break;
        if (!adapter) continue;

        DXGI_ADAPTER_DESC1 desc = {};
        if (FAILED(adapter->GetDesc1(&desc))) continue;

        // Hardware only. The software adapter is the WARP device; using it
        // would replace the measurement with a CPU rasteriser.
        if ((desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0) {
            skipped += " [software adapter rejected]";
            continue;
        }

        ComPtr<ID3D12Device> device;
        hr = D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0,
                               IID_PPV_ARGS(&device));
        if (FAILED(hr)) {
            skipped += " [" + std::to_string(i) + ": D3D12CreateDevice " +
                       hresultText(hr) + "]";
            continue;
        }

        D3D12_COMMAND_QUEUE_DESC qdesc = {};
        qdesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
        qdesc.Priority = D3D12_COMMAND_QUEUE_PRIORITY_NORMAL;
        qdesc.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;
        ComPtr<ID3D12CommandQueue> queue;
        hr = device->CreateCommandQueue(&qdesc, IID_PPV_ARGS(&queue));
        if (FAILED(hr)) {
            skipped += " [queue " + hresultText(hr) + "]";
            continue;
        }

        AdapterInfo info;
        info.vendorId = desc.VendorId;
        info.deviceId = desc.DeviceId;
        info.dedicatedVideoMemory = desc.DedicatedVideoMemory;
        info.sharedSystemMemory = desc.SharedSystemMemory;
        info.software = false;
        info.d3d12Supported = true;
        char name[256] = {0};
        WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, name,
                            sizeof(name) - 1, nullptr, nullptr);
        info.description = name;
        classifyAdapter(device.Get(), info);

        LARGE_INTEGER umd = {};
        if (SUCCEEDED(adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice),
                                                     &umd))) {
            char ver[64];
            std::snprintf(ver, sizeof(ver), "%u.%u.%u.%u",
                          static_cast<unsigned>((umd.HighPart >> 16) & 0xFFFF),
                          static_cast<unsigned>(umd.HighPart & 0xFFFF),
                          static_cast<unsigned>((umd.LowPart >> 16) & 0xFFFF),
                          static_cast<unsigned>(umd.LowPart & 0xFFFF));
            info.driverVersion = ver;
        }

        out.adapter = adapter;
        out.device = device;
        out.queue = queue;
        out.info = info;
        out.debugLayerEnabled = isDebugLayerEnabled();
        out.featureLevel = "11_0";
        return true;
    }

    error = "no hardware adapter accepted D3D12CreateDevice; WARP is not an "
            "acceptable fallback for this PoC" + skipped;
    return false;
}

bool waitForQueueIdle(HostDevice& host, uint32_t timeoutMs, bool& timedOut) {
    timedOut = false;
    if (!host.device || !host.queue) return false;

    ComPtr<ID3D12Fence> fence;
    if (FAILED(host.device->CreateFence(0, D3D12_FENCE_FLAG_NONE,
                                        IID_PPV_ARGS(&fence)))) {
        return false;
    }
    HANDLE event = CreateEventExW(nullptr, nullptr, 0, EVENT_ALL_ACCESS);
    if (!event) return false;

    bool ok = true;
    HRESULT hr = host.queue->Signal(fence.Get(), 1);
    if (FAILED(hr)) {
        ok = false;
    } else if (fence->GetCompletedValue() < 1) {
        if (FAILED(fence->SetEventOnCompletion(1, event))) {
            ok = false;
        } else {
            DWORD wait = WaitForSingleObject(event, timeoutMs);
            if (wait == WAIT_TIMEOUT) {
                timedOut = true;
                ok = false;
            } else if (wait != WAIT_OBJECT_0) {
                ok = false;
            }
        }
    }
    CloseHandle(event);
    return ok;
}

}  // namespace descriptor_poc

#endif  // defined(_WIN32)
