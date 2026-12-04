// In-process DXC measurement for the V1 shader-translator PoC (ADR 0001).
//
// The C# PoC has no supported way to call DXC in process, so it spawns
// dxc.exe for every compile and pays process creation plus a fresh
// dxcompiler.dll load each time. DXC ships as a C++ COM component
// (dxcapi.h / dxcompiler.lib in the Windows SDK), so a C++ component can hold
// one compiler instance and reuse it.
//
// This harness measures that difference and nothing else: it compiles the
// HLSL the PoC emits, using the same target profile and entry point, first
// once (cold, which includes loading dxcompiler.dll) and then repeatedly.
//
// Build (MSVC x64, Developer prompt, Windows SDK 10.0.26100.0 installed):
//   cl /std:c++17 /O2 /EHsc DxcInProc.cpp /I "%WindowsSdkDir%Include\%WindowsSDKVersion%um" ^
//      /link "%WindowsSdkDir%Lib\%WindowsSDKVersion%um\x64\dxcompiler.lib"
//
// Run (dxcompiler.dll and dxil.dll must be reachable, i.e. the SDK bin\x64
// folder is on PATH):
//   DxcInProc.exe <shader.hlsl> [iterations]

#define _CRT_SECURE_NO_WARNINGS

#include <windows.h>

#include <dxcapi.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

struct Error {
    std::string what;
};

[[noreturn]] void Fail(const std::string& what) { throw Error{what}; }

std::string ReadFile(const char* path) {
    std::FILE* f = std::fopen(path, "rb");
    if (f == nullptr) Fail(std::string("cannot open ") + path);
    std::fseek(f, 0, SEEK_END);
    long size = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    std::string data(static_cast<size_t>(size), '\0');
    if (size > 0 && std::fread(&data[0], 1, data.size(), f) != data.size()) {
        std::fclose(f);
        Fail("short read");
    }
    std::fclose(f);
    return data;
}

// One compile against an existing compiler instance. Returns the object size
// in bytes, or 0 when the compile failed.
size_t CompileOnce(IDxcCompiler3* compiler, const std::string& hlsl, const wchar_t* profile,
                   std::string& errorText, uint64_t& objectHash) {
    DxcBuffer source{};
    source.Ptr = hlsl.data();
    source.Size = hlsl.size();
    source.Encoding = DXC_CP_ACP;

    const wchar_t* args[] = {L"-T", profile, L"-E", L"main", L"-Zpr"};

    IDxcResult* result = nullptr;
    HRESULT hr = compiler->Compile(&source, args, _countof(args), nullptr, IID_PPV_ARGS(&result));
    if (FAILED(hr) || result == nullptr) {
        errorText = "IDxcCompiler3::Compile failed with HRESULT " + std::to_string(hr);
        return 0;
    }
    HRESULT status = S_OK;
    result->GetStatus(&status);
    if (FAILED(status)) {
        IDxcBlobUtf8* errors = nullptr;
        if (SUCCEEDED(result->GetOutput(DXC_OUT_ERRORS, IID_PPV_ARGS(&errors), nullptr)) &&
            errors != nullptr) {
            errorText.assign(errors->GetStringPointer(), errors->GetStringLength());
        }
        result->Release();
        return 0;
    }
    IDxcBlob* object = nullptr;
    size_t size = 0;
    if (SUCCEEDED(result->GetOutput(DXC_OUT_OBJECT, IID_PPV_ARGS(&object), nullptr)) &&
        object != nullptr) {
        size = object->GetBufferSize();
        // Same hash the PoC's DXIL file can be checked against, so the in-process
        // object is provably the same bytes dxc.exe wrote.
        const unsigned char* bytes = static_cast<const unsigned char*>(object->GetBufferPointer());
        uint64_t hash = 14695981039346656037ULL;
        for (size_t i = 0; i < size; ++i) {
            hash ^= bytes[i];
            hash *= 1099511628211ULL;
        }
        objectHash = hash;
        object->Release();
    }
    result->Release();
    return size;
}

double MsSince(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

}  // namespace

int main(int argc, char** argv) {
    const char* hlslPath = argc > 1 ? argv[1] : "shader.hlsl";
    int iterations = argc > 2 ? std::atoi(argv[2]) : 50;
    if (iterations <= 0) iterations = 1;

    try {
        std::string hlsl = ReadFile(hlslPath);
        std::string errorText;

        // Cold path: process start to first successful compile, which is what the
        // dxc.exe route pays on every single shader.
        auto processStart = std::chrono::steady_clock::now();
        FILETIME created, exited, kernel, user, now;
        GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user);
        GetSystemTimePreciseAsFileTime(&now);
        ULARGE_INTEGER a, b;
        a.LowPart = now.dwLowDateTime;
        a.HighPart = now.dwHighDateTime;
        b.LowPart = created.dwLowDateTime;
        b.HighPart = created.dwHighDateTime;
        double startToHere = static_cast<double>(a.QuadPart - b.QuadPart) / 10000.0;

        auto coldStart = std::chrono::steady_clock::now();
        IDxcUtils* utils = nullptr;
        IDxcCompiler3* compiler = nullptr;
        HRESULT hr = DxcCreateInstance(CLSID_DxcUtils, IID_PPV_ARGS(&utils));
        if (FAILED(hr)) Fail("DxcCreateInstance(CLSID_DxcUtils) failed; is dxcompiler.dll on PATH?");
        hr = DxcCreateInstance(CLSID_DxcCompiler, IID_PPV_ARGS(&compiler));
        if (FAILED(hr)) Fail("DxcCreateInstance(CLSID_DxcCompiler) failed");

        uint64_t objectHash = 0;
        size_t size = CompileOnce(compiler, hlsl, L"ps_6_0", errorText, objectHash);
        double coldMs = MsSince(coldStart);
        if (size == 0) Fail("cold compile failed: " + errorText);

        std::vector<double> samples(static_cast<size_t>(iterations));
        for (int i = 0; i < iterations; ++i) {
            auto start = std::chrono::steady_clock::now();
            size_t s = CompileOnce(compiler, hlsl, L"ps_6_0", errorText, objectHash);
            samples[static_cast<size_t>(i)] = MsSince(start);
            if (s == 0) Fail("warm compile failed: " + errorText);
        }
        std::sort(samples.begin(), samples.end());
        double sum = 0;
        for (double s : samples) sum += s;

        std::printf("[dxc-inproc] object-bytes=%zu object-fnv1a64=0x%016llX\n", size,
                    static_cast<unsigned long long>(objectHash));
        std::printf("[dxc-inproc] process-start-to-main=%.2f ms\n", startToHere);
        std::printf(
            "[dxc-inproc] cold compile (create instances + load dxcompiler.dll) = %.2f ms\n", coldMs);
        std::printf("[dxc-inproc] warm compile iterations=%d min=%.2f median=%.2f mean=%.2f ms\n",
                    iterations, samples.front(), samples[samples.size() / 2], sum / iterations);
        (void)processStart;

        compiler->Release();
        utils->Release();
        return 0;
    } catch (const Error& e) {
        std::printf("[dxc-inproc] FAIL: %s\n", e.what.c_str());
        return 2;
    }
}
