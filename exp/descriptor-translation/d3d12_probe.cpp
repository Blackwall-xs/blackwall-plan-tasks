// Windows only, for the reason written in d3d12_host.h. It also needs
// <d3dcompiler.h> and <intrin.h>. On any other platform this is an empty
// translation unit: the Linux CI job still compiles it, and main.cpp does not
// call into it.
#if defined(_WIN32)

#include "d3d12_probe.h"

#include <d3dcompiler.h>

#include <intrin.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace descriptor_poc {

namespace {

// Value the shader copies from the constant buffer into the UAV. It is a
// synthetic marker: if the readback matches, the pipeline really executed.
const uint32_t kMarkerBits = 0x3F800000u;  // 1.0f
// A second marker in a second buffer. It is what makes the raw-write question
// answerable: if a raw descriptor swap is honoured, the readback changes from
// the first marker to this one.
const uint32_t kMarker2Bits = 0x40000000u;  // 2.0f
const uint64_t kConstantBufferSize = 64ull * 1024ull;
const uint32_t kUavSize = 16;

// A synthetic, deliberately unmapped GPU virtual address. It has the shape of
// a title-side address and belongs to no resource this device knows. Not taken
// from any title binary; the value is a placeholder.
const uint64_t kSyntheticTitleVa = 0x0000000F00001000ull;

// 16 raw bytes standing in for a console descriptor written by hand: an
// address field followed by a length field. Synthetic, written as bytes on
// purpose, because that is what the title does.
struct RawConsoleDescriptor {
    uint64_t address;
    uint64_t length;
};

const char* kComputeShaderSource = R"hlsl(
cbuffer Scene : register(b0) { float4 gValue; };
RWByteAddressBuffer gOut : register(u0);
[numthreads(1, 1, 1)]
void main() { gOut.Store(0, asuint(gValue.x)); }
)hlsl";

struct Outcome {
    bool apiOk = true;
    std::string apiError;
    bool timedOut = false;
    HRESULT removedReason = S_OK;
    uint32_t readback = 0;
    bool readbackOk = false;
};

std::string hresultText(HRESULT hr) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "0x%08X", static_cast<unsigned>(hr));
    return std::string(buf);
}

// Set V3_TRACE=1 to see every step of a probe. Off by default so the report
// output stays readable.
bool traceOn() {
    static const bool on = std::getenv("V3_TRACE") != nullptr;
    return on;
}

void trace(const std::string& message) {
    if (!traceOn()) return;
    std::fprintf(stderr, "[trace] %s\n", message.c_str());
    std::fflush(stderr);
}

// The validation message the path under test raises is printed from inside the
// debug layer's callback, before this process does anything else with it. That
// matters because the runtime can terminate the process while handling the very
// message it just raised, and then nothing stored in the info queue is ever
// read back.
volatile uint32_t g_liveMessageCount = 0;

void WINAPI validationMessageCallback(D3D12_MESSAGE_CATEGORY /*category*/,
                                      D3D12_MESSAGE_SEVERITY severity,
                                      D3D12_MESSAGE_ID id,
                                      LPCSTR description, void* /*context*/) {
    g_liveMessageCount = g_liveMessageCount + 1;
    std::printf("    live validation message [id %u severity %d]: %s\n",
                static_cast<unsigned>(id), static_cast<int>(severity),
                description ? description : "");
    std::fflush(stdout);
}

// Stop the debug layer from breaking on the message we are about to provoke.
// Without this the runtime terminates the process at the call instead of
// reporting the problem.
void silenceBreakOnSeverity(ID3D12Device* device) {
    ComPtr<ID3D12InfoQueue> queue;
    if (FAILED(device->QueryInterface(IID_PPV_ARGS(&queue)))) return;
    queue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_CORRUPTION, FALSE);
    queue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_ERROR, FALSE);
    queue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_WARNING, FALSE);
    queue->SetMuteDebugOutput(FALSE);
}

bool compileComputeShader(ComPtr<ID3DBlob>& blob, std::string& error) {
    ComPtr<ID3DBlob> errors;
    UINT flags = D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3;
    HRESULT hr = D3DCompile(kComputeShaderSource, std::strlen(kComputeShaderSource),
                            "synthetic.hlsl", nullptr, nullptr, "main", "cs_5_0",
                            flags, 0, &blob, &errors);
    if (FAILED(hr)) {
        error = "D3DCompile failed with " + hresultText(hr);
        if (errors) {
            error += ": ";
            error.append(static_cast<const char*>(errors->GetBufferPointer()),
                         errors->GetBufferSize());
        }
        return false;
    }
    return true;
}

bool buildRootSignature(ID3D12Device* device, bool descriptorTable,
                        ComPtr<ID3D12RootSignature>& out, std::string& error) {
    // Parameter 0 is the CBV under test: either a descriptor table (paths A
    // and B) or a root descriptor (path C). Parameter 1 is the UAV the shader
    // writes to, always a root descriptor.
    D3D12_DESCRIPTOR_RANGE cbvRange = {};
    cbvRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_CBV;
    cbvRange.NumDescriptors = 1;
    cbvRange.BaseShaderRegister = 0;
    cbvRange.RegisterSpace = 0;
    cbvRange.OffsetInDescriptorsFromTableStart = 0;

    D3D12_ROOT_PARAMETER params[2] = {};
    if (descriptorTable) {
        params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        params[0].DescriptorTable.NumDescriptorRanges = 1;
        params[0].DescriptorTable.pDescriptorRanges = &cbvRange;
    } else {
        params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
        params[0].Descriptor.ShaderRegister = 0;
        params[0].Descriptor.RegisterSpace = 0;
    }
    params[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_UAV;
    params[1].Descriptor.ShaderRegister = 0;
    params[1].Descriptor.RegisterSpace = 0;
    params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    D3D12_ROOT_SIGNATURE_DESC desc = {};
    desc.NumParameters = 2;
    desc.pParameters = params;
    desc.NumStaticSamplers = 0;
    desc.pStaticSamplers = nullptr;
    desc.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

    ComPtr<ID3DBlob> signature;
    ComPtr<ID3DBlob> signatureError;
    HRESULT hr = D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1,
                                            &signature, &signatureError);
    if (FAILED(hr)) {
        error = "D3D12SerializeRootSignature failed with " + hresultText(hr);
        return false;
    }
    hr = device->CreateRootSignature(0, signature->GetBufferPointer(),
                                     signature->GetBufferSize(), IID_PPV_ARGS(&out));
    if (FAILED(hr)) {
        error = "CreateRootSignature failed with " + hresultText(hr);
        return false;
    }
    return true;
}

// Everything one probe needs: a device, a valid constant buffer, the UAV the
// shader writes, a readback buffer and a one-slot shader-visible heap.
struct Fixture {
    HostDevice host;
    ComPtr<ID3D12RootSignature> rootSignature;
    ComPtr<ID3D12PipelineState> pipeline;
    ComPtr<ID3D12Resource> constantBuffer;
    ComPtr<ID3D12Resource> constantBuffer2;
    ComPtr<ID3D12Resource> uav;
    ComPtr<ID3D12Resource> readback;
    ComPtr<ID3D12DescriptorHeap> heap;
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> list;
    uint64_t constantBufferVa = 0;
    uint64_t constantBuffer2Va = 0;
    uint64_t uavVa = 0;
    uint32_t increment = 0;
    bool descriptorTable = true;

    bool build(bool useDescriptorTable, std::string& error) {
        descriptorTable = useDescriptorTable;
        trace("fixture: createHostDevice");
        if (!createHostDevice(host, error)) return false;
        ID3D12Device* device = host.device.Get();
        trace("fixture: device on " + host.info.description);

        ComPtr<ID3DBlob> shader;
        if (!compileComputeShader(shader, error)) return false;
        trace("fixture: shader compiled");
        if (!buildRootSignature(device, useDescriptorTable, rootSignature, error)) {
            return false;
        }
        trace("fixture: root signature");

        D3D12_COMPUTE_PIPELINE_STATE_DESC pso = {};
        pso.pRootSignature = rootSignature.Get();
        pso.CS.pShaderBytecode = shader->GetBufferPointer();
        pso.CS.BytecodeLength = shader->GetBufferSize();
        HRESULT hr = device->CreateComputePipelineState(&pso, IID_PPV_ARGS(&pipeline));
        if (FAILED(hr)) {
            error = "CreateComputePipelineState failed with " + hresultText(hr);
            return false;
        }

        D3D12_HEAP_PROPERTIES upload = {};
        upload.Type = D3D12_HEAP_TYPE_UPLOAD;
        D3D12_RESOURCE_DESC cbDesc = {};
        cbDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        cbDesc.Width = kConstantBufferSize;
        cbDesc.Height = 1;
        cbDesc.DepthOrArraySize = 1;
        cbDesc.MipLevels = 1;
        cbDesc.SampleDesc.Count = 1;
        cbDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        hr = device->CreateCommittedResource(
            &upload, D3D12_HEAP_FLAG_NONE, &cbDesc,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
            IID_PPV_ARGS(&constantBuffer));
        if (FAILED(hr)) {
            error = "CreateCommittedResource (constant buffer) failed with " +
                    hresultText(hr);
            return false;
        }
        void* mapped = nullptr;
        D3D12_RANGE noRead = {0, 0};
        if (FAILED(constantBuffer->Map(0, &noRead, &mapped)) || !mapped) {
            error = "Map on the constant buffer failed";
            return false;
        }
        std::memset(mapped, 0, static_cast<size_t>(kConstantBufferSize));
        // float4 gValue at offset 0: x is the marker, y/z/w are zero.
        std::memcpy(mapped, &kMarkerBits, sizeof(kMarkerBits));
        constantBuffer->Unmap(0, nullptr);
        constantBufferVa = constantBuffer->GetGPUVirtualAddress();

        // Second buffer with a different marker, for the raw-write check.
        hr = device->CreateCommittedResource(
            &upload, D3D12_HEAP_FLAG_NONE, &cbDesc,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
            IID_PPV_ARGS(&constantBuffer2));
        if (FAILED(hr)) {
            error = "CreateCommittedResource (second constant buffer) failed with " +
                    hresultText(hr);
            return false;
        }
        mapped = nullptr;
        if (FAILED(constantBuffer2->Map(0, &noRead, &mapped)) || !mapped) {
            error = "Map on the second constant buffer failed";
            return false;
        }
        std::memset(mapped, 0, static_cast<size_t>(kConstantBufferSize));
        std::memcpy(mapped, &kMarker2Bits, sizeof(kMarker2Bits));
        constantBuffer2->Unmap(0, nullptr);
        constantBuffer2Va = constantBuffer2->GetGPUVirtualAddress();

        D3D12_HEAP_PROPERTIES local = {};
        local.Type = D3D12_HEAP_TYPE_DEFAULT;
        D3D12_RESOURCE_DESC uavDesc = cbDesc;
        uavDesc.Width = kUavSize;
        uavDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
        hr = device->CreateCommittedResource(
            &local, D3D12_HEAP_FLAG_NONE, &uavDesc, D3D12_RESOURCE_STATE_COMMON,
            nullptr, IID_PPV_ARGS(&uav));
        if (FAILED(hr)) {
            error = "CreateCommittedResource (UAV) failed with " + hresultText(hr);
            return false;
        }
        uavVa = uav->GetGPUVirtualAddress();

        D3D12_HEAP_PROPERTIES readHeap = {};
        readHeap.Type = D3D12_HEAP_TYPE_READBACK;
        D3D12_RESOURCE_DESC readDesc = cbDesc;
        readDesc.Width = kUavSize;
        hr = device->CreateCommittedResource(
            &readHeap, D3D12_HEAP_FLAG_NONE, &readDesc,
            D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&readback));
        if (FAILED(hr)) {
            error = "CreateCommittedResource (readback) failed with " + hresultText(hr);
            return false;
        }

        D3D12_DESCRIPTOR_HEAP_DESC heapDesc = {};
        heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        heapDesc.NumDescriptors = 1;
        heapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        hr = device->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&heap));
        if (FAILED(hr)) {
            error = "CreateDescriptorHeap failed with " + hresultText(hr);
            return false;
        }
        increment = device->GetDescriptorHandleIncrementSize(
            D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

        hr = device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,
                                            IID_PPV_ARGS(&allocator));
        if (FAILED(hr)) {
            error = "CreateCommandAllocator failed with " + hresultText(hr);
            return false;
        }
        hr = device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT,
                                       allocator.Get(), nullptr, IID_PPV_ARGS(&list));
        if (FAILED(hr)) {
            error = "CreateCommandList failed with " + hresultText(hr);
            return false;
        }
        list->Close();
        trace("fixture: ready");
        return true;
    }

    void* heapCpuPointer() const {
        return reinterpret_cast<void*>(heap->GetCPUDescriptorHandleForHeapStart().ptr);
    }

    // A second shader-visible heap, created for the raw-bytes path: its memory
    // is never touched by CreateConstantBufferView, so what the GPU reads there
    // is exactly the bytes the title-shaped code wrote.
    ComPtr<ID3D12DescriptorHeap> rawHeap;

    bool createRawHeap(std::string& error) {
        D3D12_DESCRIPTOR_HEAP_DESC heapDesc = {};
        heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        heapDesc.NumDescriptors = 1;
        heapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        HRESULT hr = host.device->CreateDescriptorHeap(&heapDesc,
                                                       IID_PPV_ARGS(&rawHeap));
        if (FAILED(hr)) {
            error = "CreateDescriptorHeap (raw bytes) failed with " +
                    hresultText(hr);
            return false;
        }
        return true;
    }

    void* rawHeapCpuPointer() const {
        return reinterpret_cast<void*>(
            rawHeap->GetCPUDescriptorHandleForHeapStart().ptr);
    }

    void writeValidCbv(uint64_t va, uint32_t size) {
        D3D12_CONSTANT_BUFFER_VIEW_DESC cbv = {};
        cbv.BufferLocation = va;
        cbv.SizeInBytes = size;
        host.device->CreateConstantBufferView(&cbv,
                                              heap->GetCPUDescriptorHandleForHeapStart());
    }

    // Record and execute one dispatch, then read the UAV back. cbvVa is used
    // only when the root signature binds a root CBV; otherwise the descriptor
    // heap slot 0 is bound as the table, from heapToBind when given.
    Outcome run(uint64_t cbvVa, uint32_t timeoutMs,
                ID3D12DescriptorHeap* heapToBind = nullptr) {
        Outcome out;
        ID3D12Device* device = host.device.Get();
        ID3D12DescriptorHeap* descriptorHeapToBind =
            heapToBind ? heapToBind : heap.Get();
        trace("run: reset");
        if (FAILED(allocator->Reset())) {
            out.apiOk = false;
            out.apiError = "allocator Reset failed";
            return out;
        }
        if (FAILED(list->Reset(allocator.Get(), pipeline.Get()))) {
            out.apiOk = false;
            out.apiError = "command list Reset failed";
            return out;
        }

        ID3D12DescriptorHeap* heaps[] = {descriptorHeapToBind};
        list->SetDescriptorHeaps(1, heaps);
        list->SetComputeRootSignature(rootSignature.Get());
        list->SetPipelineState(pipeline.Get());

        D3D12_RESOURCE_BARRIER toUav = {};
        toUav.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        toUav.Transition.pResource = uav.Get();
        toUav.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        toUav.Transition.StateBefore = D3D12_RESOURCE_STATE_COMMON;
        toUav.Transition.StateAfter = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
        list->ResourceBarrier(1, &toUav);

        if (descriptorTable) {
            list->SetComputeRootDescriptorTable(
                0, descriptorHeapToBind->GetGPUDescriptorHandleForHeapStart());
        } else {
            list->SetComputeRootConstantBufferView(0, cbvVa);
        }
        list->SetComputeRootUnorderedAccessView(1, uavVa);
        list->Dispatch(1, 1, 1);

        D3D12_RESOURCE_BARRIER toCopy = toUav;
        toCopy.Transition.StateBefore = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
        toCopy.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
        list->ResourceBarrier(1, &toCopy);
        list->CopyBufferRegion(readback.Get(), 0, uav.Get(), 0, kUavSize);

        HRESULT hr = list->Close();
        if (FAILED(hr)) {
            out.apiOk = false;
            out.apiError = "command list Close failed with " + hresultText(hr);
            return out;
        }

        ID3D12CommandList* lists[] = {list.Get()};
        trace("run: execute");
        host.queue->ExecuteCommandLists(1, lists);

        ComPtr<ID3D12Fence> fence;
        hr = device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence));
        if (FAILED(hr)) {
            out.apiOk = false;
            out.apiError = "CreateFence failed with " + hresultText(hr);
            return out;
        }
        HANDLE event = CreateEventExW(nullptr, nullptr, 0, EVENT_ALL_ACCESS);
        if (!event) {
            out.apiOk = false;
            out.apiError = "CreateEventEx failed";
            return out;
        }
        if (FAILED(host.queue->Signal(fence.Get(), 1))) {
            out.apiOk = false;
            out.apiError = "queue Signal failed";
            CloseHandle(event);
            return out;
        }
        if (fence->GetCompletedValue() < 1) {
            if (FAILED(fence->SetEventOnCompletion(1, event))) {
                out.apiOk = false;
                out.apiError = "SetEventOnCompletion failed";
                CloseHandle(event);
                return out;
            }
            DWORD waited = WaitForSingleObject(event, timeoutMs);
            if (waited == WAIT_TIMEOUT) out.timedOut = true;
        }
        CloseHandle(event);
        trace("run: fence retired, asking for the removal reason");
        out.removedReason = device->GetDeviceRemovedReason();
        trace("run: removal reason " + hresultText(out.removedReason));

        if (!out.timedOut && out.removedReason == S_OK) {
            void* mappedRead = nullptr;
            D3D12_RANGE readRange = {0, kUavSize};
            if (SUCCEEDED(readback->Map(0, &readRange, &mappedRead)) && mappedRead) {
                std::memcpy(&out.readback, mappedRead, sizeof(uint32_t));
                out.readbackOk = true;
                D3D12_RANGE written = {0, 0};
                readback->Unmap(0, &written);
            }
        }
        return out;
    }
};

std::string drainInfoQueue(ID3D12Device* device, bool& foundInvalidResource,
                           std::string& detail) {
    foundInvalidResource = false;
    detail.clear();
    ComPtr<ID3D12InfoQueue> queue;
    if (FAILED(device->QueryInterface(IID_PPV_ARGS(&queue)))) {
        return "info queue unavailable (debug layer not loaded)";
    }
    const UINT64 count = queue->GetNumStoredMessages();
    for (UINT64 i = 0; i < count; ++i) {
        SIZE_T length = 0;
        if (FAILED(queue->GetMessage(i, nullptr, &length))) continue;
        std::vector<char> buffer(length, 0);
        auto* message = reinterpret_cast<D3D12_MESSAGE*>(buffer.data());
        if (FAILED(queue->GetMessage(i, message, &length))) continue;
        std::string text = message->pDescription ? message->pDescription : "";
        if (text.size() > 240) text.resize(240);
        char head[64];
        std::snprintf(head, sizeof(head), "[id %u] ", message->ID);
        if (detail.size() < 900) detail += head + text + "\n";
        if (message->ID == 649 ||
            text.find("INVALID_RESOURCE") != std::string::npos) {
            foundInvalidResource = true;
        }
    }
    queue->ClearStoredMessages();
    return std::string();
}

}  // namespace

CbvProbeResult probePathCreateConstantBufferView() {
    CbvProbeResult result;
    result.path = "A: CreateConstantBufferView with a title address";
    result.detail =
        "CreateConstantBufferView with BufferLocation = synthetic unmapped VA";

    HostDevice host;
    std::string error;
    trace("probe A: start");
    if (!createHostDevice(host, error)) {
        result.measuredOnHost = false;
        result.symptom = "not run: " + error;
        return result;
    }

    silenceBreakOnSeverity(host.device.Get());
    ComPtr<ID3D12InfoQueue1> queue1;
    DWORD callbackCookie = 0;
    bool liveCallback = false;
    if (SUCCEEDED(host.device.As(&queue1))) {
        liveCallback = SUCCEEDED(queue1->RegisterMessageCallback(
            &validationMessageCallback, D3D12_MESSAGE_CALLBACK_FLAG_NONE,
            nullptr, &callbackCookie));
    }
    trace(liveCallback ? "probe A: live validation callback registered"
                       : "probe A: no live callback, info queue only");

    // A CPU-only heap is enough: this path never executes anything.
    D3D12_DESCRIPTOR_HEAP_DESC heapDesc = {};
    heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    heapDesc.NumDescriptors = 2;
    heapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    ComPtr<ID3D12DescriptorHeap> heap;
    HRESULT hr = host.device->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&heap));
    if (FAILED(hr)) {
        result.measuredOnHost = false;
        result.symptom = "not run: CreateDescriptorHeap failed with " + hresultText(hr);
        return result;
    }

    // Control: a resource-backed CBV. Its address is aligned and belongs to a
    // real resource, so the runtime accepts it without a message.
    D3D12_HEAP_PROPERTIES upload = {};
    upload.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC cbDesc = {};
    cbDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    cbDesc.Width = 4096;
    cbDesc.Height = 1;
    cbDesc.DepthOrArraySize = 1;
    cbDesc.MipLevels = 1;
    cbDesc.SampleDesc.Count = 1;
    cbDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    ComPtr<ID3D12Resource> real;
    hr = host.device->CreateCommittedResource(
        &upload, D3D12_HEAP_FLAG_NONE, &cbDesc, D3D12_RESOURCE_STATE_GENERIC_READ,
        nullptr, IID_PPV_ARGS(&real));
    if (FAILED(hr)) {
        result.measuredOnHost = false;
        result.symptom = "not run: CreateCommittedResource failed with " + hresultText(hr);
        return result;
    }

    bool found = false;
    std::string detail;
    drainInfoQueue(host.device.Get(), found, detail);

    D3D12_CONSTANT_BUFFER_VIEW_DESC good = {};
    good.BufferLocation = real->GetGPUVirtualAddress();
    good.SizeInBytes = 256;
    D3D12_CPU_DESCRIPTOR_HANDLE first = heap->GetCPUDescriptorHandleForHeapStart();
    trace("probe A: control CBV");
    host.device->CreateConstantBufferView(&good, first);
    bool controlFound = false;
    std::string controlDetail;
    drainInfoQueue(host.device.Get(), controlFound, controlDetail);
    result.controlOk = !controlFound;
    result.controlDetail = controlFound
                               ? "control (valid CBV) produced messages: " + controlDetail
                               : "control (valid CBV at a real resource address) accepted "
                                 "with no validation message";

    // The path under test: the call returns void. Only the runtime's own
    // message storage can reveal the failure.
    D3D12_CPU_DESCRIPTOR_HANDLE second = first;
    second.ptr += host.device->GetDescriptorHandleIncrementSize(
        D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    D3D12_CONSTANT_BUFFER_VIEW_DESC bad = {};
    bad.BufferLocation = kSyntheticTitleVa;
    bad.SizeInBytes = 256;
    trace("probe A: bad CBV, the call under test");
    host.device->CreateConstantBufferView(&bad, second);
    trace("probe A: bad CBV returned");

    bool foundBad = false;
    std::string badDetail;
    drainInfoQueue(host.device.Get(), foundBad, badDetail);
    if (g_liveMessageCount > 0) foundBad = true;
    if (badDetail.empty() || badDetail == "no messages stored") {
        char live[128];
        std::snprintf(live, sizeof(live),
                      "%u message(s) delivered to the live callback; info queue "
                      "held none",
                      static_cast<unsigned>(g_liveMessageCount));
        badDetail = live;
    }
    if (liveCallback) {
        queue1->UnregisterMessageCallback(callbackCookie);
    }
    result.debugMessageSeen = foundBad;
    result.debugDetail = badDetail;
    if (!result.debugDetail.empty() &&
        result.debugDetail.back() != '\n') {
        result.debugDetail.push_back('\n');
    }

    const HRESULT removed = host.device->GetDeviceRemovedReason();
    result.removedReason = deviceRemovedReasonText(removed);
    result.faulted = removed != S_OK;
    if (foundBad) {
        result.symptom =
            "validation message CREATE_CONSTANT_BUFFER_VIEW_INVALID_RESOURCE "
            "(#649) raised; the call itself returned void and the device stayed "
            "alive, so a runner without validation sees nothing";
    } else {
        result.symptom =
            "no validation message and no API error: the call returned void, "
            "the device stayed alive, and nothing in the API reports the bad "
            "address at creation time";
    }
    return result;
}

namespace {

CbvProbeResult probeWithDispatch(bool descriptorTable, const std::string& path,
                                 const std::string& detail) {
    CbvProbeResult result;
    result.path = path;
    result.detail = detail;

    Fixture fixture;
    std::string error;
    if (!fixture.build(descriptorTable, error)) {
        result.measuredOnHost = false;
        result.symptom = "not run: " + error;
        return result;
    }

    // Control: a valid descriptor must execute and copy the marker back.
    fixture.writeValidCbv(fixture.constantBufferVa, 256);
    Outcome control = fixture.run(fixture.constantBufferVa, 20000);
    const bool markerOk = control.readbackOk && control.readback == kMarkerBits;
    result.controlOk = control.apiOk && !control.timedOut &&
                       control.removedReason == S_OK && markerOk;
    {
        char text[256];
        std::snprintf(text, sizeof(text),
                      "readback 0x%08X (expected 0x%08X), removed reason %s%s",
                      control.readback, kMarkerBits,
                      deviceRemovedReasonText(control.removedReason).c_str(),
                      control.timedOut ? ", fence timed out" : "");
        result.controlDetail = text;
    }
    if (!result.controlOk) {
        // Without a working control the fault result would prove nothing.
        result.symptom = "control failed; the fault probe was not run";
        return result;
    }

    // The path under test.
    ID3D12DescriptorHeap* faultHeap = nullptr;
    if (descriptorTable) {
        // Path B: write raw synthetic console descriptor bytes straight into a
        // shader-visible heap the API never wrote, bypassing
        // CreateConstantBufferView entirely.
        if (!fixture.createRawHeap(error)) {
            result.symptom = "fault probe not run: " + error;
            return result;
        }
        RawConsoleDescriptor raw = {kSyntheticTitleVa, 256};
        std::memcpy(fixture.rawHeapCpuPointer(), &raw, sizeof(raw));
        // Descriptor heap memory is write-combined. Without the store fence the
        // GPU can read the previous contents, which is exactly the kind of
        // silent staleness this path is meant to expose.
        _mm_sfence();
        faultHeap = fixture.rawHeap.Get();
    }
    Outcome fault = fixture.run(kSyntheticTitleVa, 20000, faultHeap);
    result.faulted = fault.timedOut || fault.removedReason != S_OK;
    result.timedOut = fault.timedOut;
    result.removedReason = deviceRemovedReasonText(fault.removedReason);
    if (!fault.apiOk) {
        result.apiError = true;
        result.apiErrorDetail = fault.apiError;
    }

    // The raw write is verified before it is judged: if the bytes did not land
    // in the heap, a "no fault" result would mean nothing.
    std::string landing;
    if (descriptorTable) {
        RawConsoleDescriptor verify = {};
        std::memcpy(&verify, fixture.rawHeapCpuPointer(), sizeof(verify));
        const bool landed = verify.address == kSyntheticTitleVa &&
                            verify.length == 256;
        landing = landed ? "; raw descriptor bytes verified in the heap"
                         : "; raw descriptor bytes NOT found in the heap";
    }

    char readbackText[96] = "";
    if (fault.readbackOk) {
        std::snprintf(readbackText, sizeof(readbackText),
                      "; UAV after the bad bind read 0x%08X", fault.readback);
    }
    if (fault.timedOut) {
        result.symptom =
            "GPU never signalled the fence (hang), device removed reason " +
            result.removedReason + landing;
    } else if (fault.removedReason != S_OK) {
        result.symptom = "device removed: " + result.removedReason +
                         ", no API call on the way in reported anything" + landing;
    } else {
        result.symptom =
            "no fault observed: the dispatch completed with the bad address" +
            std::string(readbackText) + landing +
            " (this driver did not remove the device)";
    }

    // Follow-up that answers how far the raw write got: replace the descriptor
    // in the heap slot the API already wrote with raw bytes pointing at the
    // second constant buffer. If the readback changes to the second marker the
    // driver honours raw heap writes; if it does not change, the driver kept its
    // own copy of the descriptor.
    if (descriptorTable && !result.faulted) {
        RawConsoleDescriptor swap = {fixture.constantBuffer2Va, 256};
        std::memcpy(fixture.heapCpuPointer(), &swap, sizeof(swap));
        _mm_sfence();
        Outcome follow = fixture.run(fixture.constantBuffer2Va, 20000);
        if (follow.readbackOk) {
            char buffer[320];
            const bool visible = follow.readback == kMarker2Bits;
            std::snprintf(
                buffer, sizeof(buffer),
                "raw-write check: a raw descriptor swap to the second constant "
                "buffer read back 0x%08X (first marker 0x%08X, second marker "
                "0x%08X), so raw CPU writes into this shader-visible heap are "
                "%s to the GPU",
                follow.readback, kMarkerBits, kMarker2Bits,
                visible ? "visible" : "NOT visible");
            result.extra = buffer;
        }
    }
    return result;
}

}  // namespace

CbvProbeResult probePathRawDescriptorBytes() {
    return probeWithDispatch(
        /*descriptorTable=*/true,
        "B: raw console descriptor bytes in a shader-visible heap",
        "16 synthetic descriptor bytes memcpy'd into a shader-visible heap, "
        "then a compute dispatch that reads the CBV");
}

CbvProbeResult probePathRootCbv() {
    return probeWithDispatch(
        /*descriptorTable=*/false,
        "C: root CBV with a title address",
        "SetComputeRootConstantBufferView with a synthetic unmapped VA, then a "
        "compute dispatch that reads the CBV");
}

std::vector<CbvProbeResult> probeCbvPathsOnHost() {
    std::vector<CbvProbeResult> out;
    out.push_back(probePathCreateConstantBufferView());
    out.push_back(probePathRawDescriptorBytes());
    out.push_back(probePathRootCbv());
    return out;
}

}  // namespace descriptor_poc

#endif  // defined(_WIN32)
