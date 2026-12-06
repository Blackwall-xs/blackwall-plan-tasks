#include "types.h"
#include "strategies.h"
#include "handles.h"
#include "cbv.h"
#include "metrics.h"

// The D3D12 device path (host device, per-bind cost, the three CBV probes) is
// Windows only: it needs the Windows SDK headers and a hardware D3D12 adapter,
// and there is no WARP fallback by design. Everything else in this demo is
// device free and builds everywhere, so the Linux CI job still builds and runs
// this demo; see the verdict it prints there for what that run covers.
#if defined(_WIN32)
#include "d3d12_host.h"
#include "d3d12_bind.h"
#include "d3d12_probe.h"
#define DESCRIPTOR_POC_HAVE_D3D12 1
#endif

#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

namespace {

using namespace descriptor_poc;

// Build a small set of fully synthetic descriptors. No title binary data is
// used: every resource id, VA, offset and size is a placeholder.
std::vector<Descriptor> makeSyntheticDescriptors() {
    std::vector<Descriptor> d;
    d.push_back({ViewKind::Cbv, 1, 0, 0});
    d.push_back({ViewKind::Srv, 2, 0, 0});
    d.push_back({ViewKind::Uav, 3, 0, 0});
    d.push_back({ViewKind::Cbv, 4, 0, 0});
    return d;
}

std::string kindName(ViewKind k) {
    switch (k) {
        case ViewKind::Cbv: return "CBV";
        case ViewKind::Srv: return "SRV";
        case ViewKind::Uav: return "UAV";
        case ViewKind::Sampler: return "Sampler";
    }
    return "?";
}

void printBanner(const std::string& title) {
    std::cout << "\n=== " << title << " ===\n";
}

std::string bytesAsMb(uint64_t bytes) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(0)
        << (static_cast<double>(bytes) / (1024.0 * 1024.0)) << " MB";
    return out.str();
}

void printHeader() {
    std::cout << "V3 - Descriptor translation PoC (synthetic data only)\n";
    std::cout << "----------------------------------------------------\n";
    std::cout << std::flush;
}

// ---------------------------------------------------------------------------
// Sections 1-3: the device-free model. This part runs on any C++17 platform.
// ---------------------------------------------------------------------------
struct ModelOutcome {
    bool strategiesImplemented = false;
    bool resolutionWorks = false;
    bool allThreePaths = false;
};

ModelOutcome runDeviceFreeModel() {
    ModelOutcome out;
    printBanner("Three translation strategies");
    Heap heap;
    heap.id = 7;
    heap.type = ViewKind::Cbv;
    heap.count = 4;
    heap.increment = queryIncrementSize(heap.type);

    auto descriptors = makeSyntheticDescriptors();

    auto r1 = translate(Strategy::MirrorHeap, heap, descriptors);
    auto r2 = translate(Strategy::ShadowBindTime, heap, descriptors);
    auto r3 = translate(Strategy::VaIdentity, heap, descriptors);

    auto printTranslations = [&](const char* name,
                                 const std::vector<Translation>& translated) {
        std::cout << name << ":\n";
        for (size_t i = 0; i < translated.size(); ++i) {
            std::cout << "  slot " << i << " kind=" << kindName(descriptors[i].kind)
                      << " ok=" << (translated[i].ok ? "yes" : "no")
                      << " va=0x" << std::hex << translated[i].translatedVa
                      << std::dec << " - " << translated[i].note << "\n";
        }
    };
    printTranslations("  strategy 1 (real heap + mirror)", r1);
    printTranslations("  strategy 2 (shadow + bind-time)", r2);
    printTranslations("  strategy 3 (VA identity)", r3);

    out.strategiesImplemented = (r1.size() == descriptors.size() &&
                                 r2.size() == descriptors.size() &&
                                 r3.size() == descriptors.size());
    std::cout << "  all three strategies implemented: "
              << (out.strategiesImplemented ? "YES" : "NO") << "\n";

    printBanner("Handle resolution");
    TrackedHeap known;
    known.id = 7;
    known.base.value = 0x1000u;
    known.increment = queryIncrementSize(ViewKind::Cbv);
    known.count = 4;
    std::vector<TrackedHeap> heaps = {known};

    Handle heapHandle;
    heapHandle.value = known.base.value + 2 * known.increment;  // slot 2
    Resolution res1 = resolveHandle(heapHandle, heaps);
    std::cout << "  case 1 (inside known heap): "
              << (res1.ok ? "ok" : "fail") << " heap=" << res1.heapId
              << " index=" << res1.index << " - " << res1.note << "\n";

    Resolution res2 = resolveHandBuiltTable(Handle{0x2000u}, 1, 8);
    std::cout << "  case 2 (hand-built table): "
              << (res2.ok ? "ok" : "fail") << " heap=" << res2.heapId
              << " index=" << res2.index << " - " << res2.note << "\n";

    Handle stray;
    stray.value = 0xDEADBEEFu;
    Resolution res3 = resolveHandle(stray, heaps);
    std::cout << "  case 3 (unmapped/stale): "
              << (res3.ok ? "ok" : "diagnostic") << " - " << res3.note << "\n";

    out.resolutionWorks = res1.ok && res2.ok && !res3.ok;
    std::cout << "  handle resolution (heap / hand-built / unmapped diagnostic): "
              << (out.resolutionWorks ? "YES" : "NO") << "\n";

    printBanner("CBV failure model (INVALID_CALL, device-free)");
    std::vector<Resource> resources;
    GpuVa titleVa;
    titleVa.value = 0x5000u;   // synthetic title VA, not a host resource

    auto cbvResults = modelCbvFailure(resources, titleVa);
    out.allThreePaths = cbvResults.size() == 3;
    for (const auto& r : cbvResults) {
        std::cout << "  path: " << r.path << "\n";
        std::cout << "    symptom: ";
        switch (r.symptom) {
            case CbvSymptom::CreationError649:
                std::cout << "CREATE_CONSTANT_BUFFER_VIEW_INVALID_RESOURCE (#649)\n";
                break;
            case CbvSymptom::GpuFault:
                std::cout << "GPU page fault / device removal / hang\n";
                break;
            case CbvSymptom::DeviceRemoval:
                std::cout << "device removal / fault at execution\n";
                break;
        }
        std::cout << "    detail: " << r.detail << "\n";
    }
    std::cout << "  CBV failure modelled on all three paths: "
              << (out.allThreePaths ? "YES" : "NO") << "\n";

    printBanner("Data discipline");
    std::cout << "  all descriptor/resource/VA values are synthetic placeholders\n";
    std::cout << "  no game data accessed or included: YES\n";
    return out;
}

#ifdef DESCRIPTOR_POC_HAVE_D3D12

// ---------------------------------------------------------------------------
// Section 4-5: host device and per-bind cost.
// ---------------------------------------------------------------------------
struct MeasurementOutcome {
    bool hostReady = false;
    bool measured = false;
    int exitCode = 1;
};

MeasurementOutcome runMeasurementPhase(uint32_t slots, uint32_t passes) {
    MeasurementOutcome out;
    printBanner("Host device");

    auto adapters = enumerateAdapters();
    std::cout << "  adapters DXGI reports (" << adapters.size() << "):\n";
    for (size_t i = 0; i < adapters.size(); ++i) {
        const auto& a = adapters[i];
        std::cout << "    [" << i << "] " << a.description << " | vendor 0x"
                  << std::hex << a.vendorId << " device 0x" << a.deviceId
                  << std::dec << " | dedicated " << bytesAsMb(a.dedicatedVideoMemory)
                  << " | shared " << bytesAsMb(a.sharedSystemMemory) << " | class "
                  << adapterClassName(a.adapterClass) << " | uma "
                  << (a.uma ? "yes" : "no") << " | cache-coherent "
                  << (a.cacheCoherentUma ? "yes" : "no") << " | d3d12 "
                  << (a.d3d12Supported ? "yes" : "no") << " | software "
                  << (a.software ? "yes" : "no")
                  << (a.driverVersion.empty() ? "" : " | driver ")
                  << a.driverVersion << "\n";
    }
    std::cout << "  selection rule: first non-software adapter that accepts "
                 "D3D12CreateDevice; no vendor check, no WARP fallback\n";

    HostDevice host;
    std::string error;
    if (!createHostDevice(host, error)) {
        std::cout << "  device: NOT CREATED - " << error << "\n";
        return out;
    }
    out.hostReady = true;
    std::cout << "  device created on: " << host.info.description << "\n";
    std::cout << "    class (capability query, not vendor): "
              << adapterClassName(host.info.adapterClass) << "\n";
    std::cout << "    dedicated video memory: "
              << bytesAsMb(host.info.dedicatedVideoMemory)
              << ", shared system memory: "
              << bytesAsMb(host.info.sharedSystemMemory) << "\n";

    printBanner("Per-bind cost on host");
    HostBindCost bindCost = measureHostBindCost(host, slots, passes);
    if (!bindCost.measuredOnHost) {
        std::cout << "  not measured: " << bindCost.note << "\n";
        return out;
    }
    out.measured = true;
    out.exitCode = 0;
    std::cout << "  descriptor increment, queried from the device:\n";
    std::cout << "    CBV/SRV/UAV " << bindCost.incrementCbvSrvUav
              << " B, sampler " << bindCost.incrementSampler << " B, RTV "
              << bindCost.incrementRtv << " B, DSV " << bindCost.incrementDsv
              << " B\n";
    std::cout << "  " << slots << " descriptors per pass, " << passes
              << " timed passes, " << (slots * passes) << " binds per strategy\n";
    std::cout << std::fixed << std::setprecision(3);
    std::cout << "    strategy 1 (real heap + mirror, CopyDescriptorsSimple + "
                 "bind): " << bindCost.nsPerBindMirror << " ns/bind\n";
    std::cout << "    strategy 2 (shadow + bind-time, "
                 "CreateConstantBufferView + bind): " << bindCost.nsPerBindShadow
              << " ns/bind\n";
    std::cout << "    strategy 3 (VA identity, bind only): "
              << bindCost.nsPerBindIdentity << " ns/bind\n";
    std::cout << std::defaultfloat;
    std::cout << "    measured_on_host=true (" << bindCost.note << ")\n";
    std::cout << std::flush;
    return out;
}

// ---------------------------------------------------------------------------
// Section 6: the three CBV paths. Each probe runs in its own process: a path
// that removes the device, or kills the process outright in the runtime, must
// not take the harness with it. The debug layer is opted into explicitly
// because D3D12 requires it to be enabled before the first device exists.
// ---------------------------------------------------------------------------
int runProbePhase(const std::string& only, bool debugLayer) {
    printBanner("CBV paths on host");
    if (debugLayer) {
        std::string debugError;
        if (!enableD3D12DebugLayer(debugError)) {
            std::cout << "  debug layer: " << debugError << "\n";
        } else {
            std::cout << "  debug layer: enabled (validation messages are readable)\n";
        }
    } else {
        std::cout << "  debug layer: off (as a runner without the SDK component runs)\n";
    }
    std::cout << std::flush;

    std::vector<CbvProbeResult> probes;
    if (only.empty() || only == "a") probes.push_back(probePathCreateConstantBufferView());
    if (only.empty() || only == "b") probes.push_back(probePathRawDescriptorBytes());
    if (only.empty() || only == "c") probes.push_back(probePathRootCbv());

    bool anyMeasured = false;
    for (const auto& p : probes) {
        std::cout << "  " << p.path << "\n";
        std::cout << "    called: " << p.detail << "\n";
        if (!p.measuredOnHost) {
            std::cout << "    NOT RUN: " << p.symptom << "\n";
            std::cout << std::flush;
            continue;
        }
        anyMeasured = true;
        std::cout << "    control: "
                  << (p.controlOk ? "valid descriptor executed" : "FAILED")
                  << " - " << p.controlDetail << "\n";
        std::cout << "    observed: " << p.symptom << "\n";
        if (p.faulted) {
            std::cout << "    fault: yes";
            if (p.timedOut) std::cout << " (fence timeout)";
            std::cout << "; removed reason " << p.removedReason << "\n";
        } else {
            std::cout << "    fault: no\n";
        }
        if (p.debugMessageSeen) {
            std::cout << "    validation message: " << p.debugDetail;
        } else if (!p.debugDetail.empty()) {
            std::cout << "    validation messages: " << p.debugDetail;
        }
        if (!p.extra.empty()) {
            std::cout << "    notes: " << p.extra << "\n";
        }
        if (p.apiError) {
            std::cout << "    API failure: " << p.apiErrorDetail << "\n";
        }
        std::cout << "    measured_on_host=true\n";
        std::cout << std::flush;
    }
    return anyMeasured ? 0 : 1;
}

// Re-run this executable with extra arguments and wait for it. Returns the
// child exit code, or -1 when it could not be started.
int spawnChild(const std::wstring& extraArguments) {
    wchar_t modulePath[MAX_PATH] = {0};
    if (GetModuleFileNameW(nullptr, modulePath, MAX_PATH) == 0) return -1;
    std::wstring commandLine = L"\"";
    commandLine += modulePath;
    commandLine += L"\" --phase probes ";
    commandLine += extraArguments;

    STARTUPINFOW startInfo = {};
    startInfo.cb = sizeof(startInfo);
    PROCESS_INFORMATION processInfo = {};
    std::vector<wchar_t> mutableCommand(commandLine.begin(), commandLine.end());
    mutableCommand.push_back(L'\0');
    if (!CreateProcessW(nullptr, mutableCommand.data(), nullptr, nullptr, TRUE,
                        0, nullptr, nullptr, &startInfo, &processInfo)) {
        return -1;
    }
    WaitForSingleObject(processInfo.hProcess, INFINITE);
    DWORD code = 0;
    GetExitCodeProcess(processInfo.hProcess, &code);
    CloseHandle(processInfo.hThread);
    CloseHandle(processInfo.hProcess);
    return static_cast<int>(code);
}

std::string exitCodeText(int code) {
    char buffer[48];
    std::snprintf(buffer, sizeof(buffer), "%d (0x%08X)", code,
                  static_cast<unsigned>(code));
    return std::string(buffer);
}

// Runs the four probe children. Returns the number that did not finish
// cleanly, so the caller can report it honestly.
int runProbeChildren() {
    struct Child {
        const char* label;
        const wchar_t* arguments;
    };
    const Child children[] = {
        {"path A with the debug layer", L"--probe a --debug-layer"},
        {"path A without the debug layer", L"--probe a"},
        {"path B raw descriptor bytes", L"--probe b"},
        {"path C root CBV", L"--probe c"},
    };

    int failed = 0;
    for (const auto& child : children) {
        printBanner(std::string("child: ") + child.label);
        std::cout << std::flush;
        const int code = spawnChild(child.arguments);
        if (code < 0) {
            std::cout << "  child could not be started\n";
            ++failed;
        } else if (code != 0) {
            std::cout << "  child ended with exit code " << exitCodeText(code)
                      << ": no result for this path (the process died inside "
                         "the call under test, which is itself the symptom)\n";
            ++failed;
        } else {
            std::cout << "  child completed, result above\n";
        }
        std::cout << std::flush;
    }
    return failed;
}

#endif  // DESCRIPTOR_POC_HAVE_D3D12

}  // namespace

int main(int argc, char** argv) {
    uint32_t slots = 4096;
    uint32_t passes = 8;
    bool runProbes = true;
    bool debugLayer = false;
    std::string phase = "all";
    std::string onlyProbe;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--no-probes") {
            runProbes = false;
        } else if (arg == "--debug-layer") {
            debugLayer = true;
        } else if (arg == "--probe" && i + 1 < argc) {
            onlyProbe = argv[++i];
        } else if (arg == "--slots" && i + 1 < argc) {
            slots = static_cast<uint32_t>(std::stoul(argv[++i]));
        } else if (arg == "--passes" && i + 1 < argc) {
            passes = static_cast<uint32_t>(std::stoul(argv[++i]));
        } else if (arg == "--phase" && i + 1 < argc) {
            phase = argv[++i];
        }
    }

#ifdef DESCRIPTOR_POC_HAVE_D3D12
    if (phase == "probes") {
        printHeader();
        return runProbePhase(onlyProbe, debugLayer);
    }
#endif

    printHeader();
    ModelOutcome model = runDeviceFreeModel();

#ifdef DESCRIPTOR_POC_HAVE_D3D12
    MeasurementOutcome measured = runMeasurementPhase(slots, passes);

    int failedChildren = 0;
    if (runProbes) {
        failedChildren = runProbeChildren();
    } else {
        std::cout << "\n  CBV probes skipped (--no-probes)\n";
    }

    printBanner("Verdict");
    std::cout << "  three strategies: "
              << (model.strategiesImplemented ? "gain" : "no gain") << "\n";
    std::cout << "  handle resolution: "
              << (model.resolutionWorks ? "gain" : "no gain") << "\n";
    std::cout << "  CBV failure on 3 paths (model): "
              << (model.allThreePaths ? "gain" : "no gain") << "\n";
    std::cout << "  host device: "
              << (measured.hostReady ? "created" : "NOT created") << "\n";
    std::cout << "  measured_on_host: " << (measured.measured ? "true" : "false")
              << "\n";
    std::cout << "  CBV probe children that did not finish cleanly: "
              << failedChildren << " of 4\n";

    if (!measured.measured) return measured.exitCode;
    return failedChildren == 0 ? 0 : 2;
#else
    printBanner("Verdict");
    std::cout << "  three strategies: "
              << (model.strategiesImplemented ? "gain" : "no gain") << "\n";
    std::cout << "  handle resolution: "
              << (model.resolutionWorks ? "gain" : "no gain") << "\n";
    std::cout << "  CBV failure on 3 paths (model): "
              << (model.allThreePaths ? "gain" : "no gain") << "\n";
    std::cout << "  host device: not built on this platform\n";
    std::cout << "  measured_on_host: false\n";
    std::cout << "  not covered on this platform: the D3D12 device path (host\n"
                 "  device, per-bind cost, the three CBV probes). It needs\n"
                 "  Windows and a hardware D3D12 adapter; there is no WARP\n"
                 "  fallback. Only the device-free model above ran here.\n";
    return 0;
#endif
}
