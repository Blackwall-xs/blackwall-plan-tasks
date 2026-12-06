// Windows only, for the reason written in d3d12_host.h. On any other platform
// this is an empty translation unit: the Linux CI job still compiles it, and
// main.cpp does not call into it.
#if defined(_WIN32)

#include "d3d12_bind.h"

#include <algorithm>
#include <cstdio>

namespace descriptor_poc {

namespace {

// QueryPerformanceCounter is the host's highest resolution clock and costs a
// few nanoseconds, so it does not distort a loop of thousands of binds.
struct QpcTimer {
    LARGE_INTEGER frequency = {};
    LARGE_INTEGER start = {};

    QpcTimer() { QueryPerformanceFrequency(&frequency); }
    void begin() { QueryPerformanceCounter(&start); }
    double elapsedNs() const {
        LARGE_INTEGER now = {};
        QueryPerformanceCounter(&now);
        const double ticks = static_cast<double>(now.QuadPart - start.QuadPart);
        return ticks * 1.0e9 / static_cast<double>(frequency.QuadPart);
    }
};

D3D12_CPU_DESCRIPTOR_HANDLE AddCpu(D3D12_CPU_DESCRIPTOR_HANDLE base, UINT index,
                                   UINT increment) {
    base.ptr += static_cast<SIZE_T>(index) * increment;
    return base;
}

D3D12_GPU_DESCRIPTOR_HANDLE AddGpu(D3D12_GPU_DESCRIPTOR_HANDLE base, UINT index,
                                   UINT increment) {
    base.ptr += static_cast<UINT64>(index) * increment;
    return base;
}

}  // namespace

HostBindCost measureHostBindCost(HostDevice& host, uint32_t slots,
                                 uint32_t passes) {
    HostBindCost cost;
    cost.slots = slots;
    cost.passes = passes;

    ID3D12Device* device = host.device.Get();
    if (!device || !host.queue) {
        cost.note = "no device or queue";
        return cost;
    }
    if (slots == 0 || passes == 0) {
        cost.note = "slots and passes must be non-zero";
        return cost;
    }

    // Increments are always queried from the device. They differ per vendor
    // and per heap type, so any constant here would be a bug.
    cost.incrementCbvSrvUav =
        device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    cost.incrementSampler =
        device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER);
    cost.incrementRtv =
        device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    cost.incrementDsv =
        device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);
    if (cost.incrementCbvSrvUav == 0) {
        cost.note = "device reported a zero CBV/SRV/UAV descriptor increment";
        return cost;
    }

    // --- destination: one shader-visible heap the runner binds tables from ---
    D3D12_DESCRIPTOR_HEAP_DESC dstDesc = {};
    dstDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    dstDesc.NumDescriptors = slots;
    dstDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    ComPtr<ID3D12DescriptorHeap> dstHeap;
    HRESULT hr = device->CreateDescriptorHeap(&dstDesc, IID_PPV_ARGS(&dstHeap));
    if (FAILED(hr)) {
        cost.note = "CreateDescriptorHeap (shader visible) failed";
        return cost;
    }

    // --- source: a second heap holding already-built descriptors ---
    // Strategy 1 mirrors these into the visible heap; strategy 2 never reads
    // them and rebuilds from the shadow copy instead.
    D3D12_DESCRIPTOR_HEAP_DESC srcDesc = dstDesc;
    srcDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    ComPtr<ID3D12DescriptorHeap> srcHeap;
    hr = device->CreateDescriptorHeap(&srcDesc, IID_PPV_ARGS(&srcHeap));
    if (FAILED(hr)) {
        cost.note = "CreateDescriptorHeap (mirror source) failed";
        return cost;
    }

    // --- constant buffer the descriptors point at (synthetic contents) ---
    const UINT64 cbSize = 64u * 1024u;
    D3D12_HEAP_PROPERTIES uploadHeapProps = {};
    uploadHeapProps.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC cbDesc = {};
    cbDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    cbDesc.Width = cbSize;
    cbDesc.Height = 1;
    cbDesc.DepthOrArraySize = 1;
    cbDesc.MipLevels = 1;
    cbDesc.SampleDesc.Count = 1;
    cbDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    ComPtr<ID3D12Resource> cbResource;
    hr = device->CreateCommittedResource(
        &uploadHeapProps, D3D12_HEAP_FLAG_NONE, &cbDesc,
        D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&cbResource));
    if (FAILED(hr)) {
        cost.note = "CreateCommittedResource (constant buffer) failed";
        return cost;
    }
    void* mapped = nullptr;
    D3D12_RANGE readRange = {0, 0};
    if (SUCCEEDED(cbResource->Map(0, &readRange, &mapped)) && mapped) {
        std::fill_n(static_cast<unsigned char*>(mapped), 4096, 0x5A);
        cbResource->Unmap(0, nullptr);
    }
    const D3D12_GPU_VIRTUAL_ADDRESS cbVa = cbResource->GetGPUVirtualAddress();
    if (cbVa == 0) {
        cost.note = "constant buffer has no GPU virtual address";
        return cost;
    }

    // --- build the mirror source descriptors once ---
    const UINT increment = cost.incrementCbvSrvUav;
    const D3D12_CPU_DESCRIPTOR_HANDLE srcCpu =
        srcHeap->GetCPUDescriptorHandleForHeapStart();
    const D3D12_CPU_DESCRIPTOR_HANDLE dstCpu =
        dstHeap->GetCPUDescriptorHandleForHeapStart();
    const D3D12_GPU_DESCRIPTOR_HANDLE dstGpu =
        dstHeap->GetGPUDescriptorHandleForHeapStart();
    for (UINT i = 0; i < slots; ++i) {
        D3D12_CONSTANT_BUFFER_VIEW_DESC cbv = {};
        cbv.BufferLocation =
            cbVa + static_cast<UINT64>(i % 256u) * 256ull;  // synthetic layout
        cbv.SizeInBytes = 256;
        device->CreateConstantBufferView(&cbv, AddCpu(srcCpu, i, increment));
    }

    // --- root signature: one shader-visible CBV table at b0 ---
    D3D12_DESCRIPTOR_RANGE range = {};
    range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_CBV;
    range.NumDescriptors = 1;
    range.BaseShaderRegister = 0;
    range.RegisterSpace = 0;
    range.OffsetInDescriptorsFromTableStart = 0;

    D3D12_ROOT_PARAMETER param = {};
    param.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    param.DescriptorTable.NumDescriptorRanges = 1;
    param.DescriptorTable.pDescriptorRanges = &range;
    param.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    D3D12_ROOT_SIGNATURE_DESC rsDesc = {};
    rsDesc.NumParameters = 1;
    rsDesc.pParameters = &param;
    rsDesc.NumStaticSamplers = 0;
    rsDesc.pStaticSamplers = nullptr;
    rsDesc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

    ComPtr<ID3DBlob> signature;
    ComPtr<ID3DBlob> signatureError;
    hr = D3D12SerializeRootSignature(&rsDesc, D3D_ROOT_SIGNATURE_VERSION_1,
                                    &signature, &signatureError);
    if (FAILED(hr)) {
        cost.note = "D3D12SerializeRootSignature failed";
        return cost;
    }
    ComPtr<ID3D12RootSignature> rootSignature;
    hr = device->CreateRootSignature(0, signature->GetBufferPointer(),
                                     signature->GetBufferSize(),
                                     IID_PPV_ARGS(&rootSignature));
    if (FAILED(hr)) {
        cost.note = "CreateRootSignature failed";
        return cost;
    }

    ComPtr<ID3D12CommandAllocator> allocator;
    hr = device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,
                                        IID_PPV_ARGS(&allocator));
    if (FAILED(hr)) {
        cost.note = "CreateCommandAllocator failed";
        return cost;
    }
    ComPtr<ID3D12GraphicsCommandList> list;
    hr = device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT,
                                   allocator.Get(), nullptr, IID_PPV_ARGS(&list));
    if (FAILED(hr)) {
        cost.note = "CreateCommandList failed";
        return cost;
    }
    list->Close();

    // Record one pass. The lists are never executed: this measures the CPU
    // cost of translation plus the bind call, which is exactly what a
    // bind-time translator pays on the render thread.
    auto recordPass = [&](int strategy) -> bool {
        allocator->Reset();
        if (FAILED(list->Reset(allocator.Get(), nullptr))) return false;
        ID3D12DescriptorHeap* heaps[] = {dstHeap.Get()};
        list->SetDescriptorHeaps(1, heaps);
        list->SetGraphicsRootSignature(rootSignature.Get());
        for (UINT i = 0; i < slots; ++i) {
            const D3D12_CPU_DESCRIPTOR_HANDLE dstSlot = AddCpu(dstCpu, i, increment);
            switch (strategy) {
                case 1:  // real heap plus mirror: copy the built descriptor
                    device->CopyDescriptorsSimple(
                        1, dstSlot, AddCpu(srcCpu, i, increment),
                        D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
                    break;
                case 2: {  // shadow memory + bind-time translation
                    D3D12_CONSTANT_BUFFER_VIEW_DESC cbv = {};
                    cbv.BufferLocation =
                        cbVa + static_cast<UINT64>(i % 256u) * 256ull;
                    cbv.SizeInBytes = 256;
                    device->CreateConstantBufferView(&cbv, dstSlot);
                    break;
                }
                default:  // strategy 3: VA identity, nothing to build
                    break;
            }
            list->SetGraphicsRootDescriptorTable(0, AddGpu(dstGpu, i, increment));
        }
        return SUCCEEDED(list->Close());
    };

    // Warmup: first-touch costs (allocator growth, descriptor write combine)
    // are not part of the steady-state bind cost.
    for (int w = 0; w < 2; ++w) {
        if (!recordPass(1) || !recordPass(2) || !recordPass(3)) {
            cost.note = "command list recording failed during warmup";
            return cost;
        }
    }

    auto timeStrategy = [&](int strategy, double& outNsPerBind) -> bool {
        QpcTimer timer;
        timer.begin();
        for (uint32_t p = 0; p < passes; ++p) {
            if (!recordPass(strategy)) return false;
        }
        const double total = timer.elapsedNs();
        outNsPerBind = total / static_cast<double>(slots) /
                       static_cast<double>(passes);
        return true;
    };

    if (!timeStrategy(1, cost.nsPerBindMirror) ||
        !timeStrategy(2, cost.nsPerBindShadow) ||
        !timeStrategy(3, cost.nsPerBindIdentity)) {
        cost.note = "command list recording failed while timing";
        return cost;
    }
    cost.nsPerBindBindOnly = cost.nsPerBindIdentity;
    cost.measuredOnHost = true;
    cost.note = "QPC timing around command-list recording, device from the "
                "hardware adapter; lists are recorded, not executed";
    return cost;
}

}  // namespace descriptor_poc

#endif  // defined(_WIN32)
