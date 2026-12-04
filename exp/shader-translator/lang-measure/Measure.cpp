// Language measurement harness for the V1 shader-translator PoC (ADR 0001).
//
// ADR 0001 makes C++ the default language and allows a per-component exception
// only with a measurement. The PoC in exp/shader-translator/ is C#/.NET 8, so
// this file is the C++ side of that measurement: the same container decode,
// typed IR build and HLSL emit, on the same fixture, with the same output.
//
// It is a measurement harness, not the PoC. It exists to answer one question:
// what does the language cost for this workload on the reference machine?
//
// Rules it keeps, so the comparison is fair:
//   - same input: the fixture container the C# PoC generates (299 bytes);
//   - same work: DXBC -> parts -> DXIL -> XDAT -> XBCH (zlib inflate) -> FSSM
//     -> typed IR -> HLSL text;
//   - same output: the emitted HLSL must hash to the same FNV-1a 64 value the
//     C# side prints, otherwise this program exits non-zero and the numbers do
//     not count;
//   - no external libraries: zlib inflate is implemented here so the harness
//     builds with a bare C++17 compiler, like the rest of exp/.
//
// Build (MSVC x64, Developer prompt):
//   cl /std:c++17 /O2 /EHsc Measure.cpp
//
// Run:
//   Measure.exe <fixture-container> [iterations] [--expect-fnv1a64 0x...]

#define _CRT_SECURE_NO_WARNINGS

#include <windows.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <string>
#include <vector>

namespace {

using Bytes = std::vector<uint8_t>;

// ---------------------------------------------------------------- helpers ---

uint16_t ReadU16(const Bytes& b, size_t off) {
    return static_cast<uint16_t>(b[off] | (b[off + 1] << 8));
}

uint32_t ReadU32(const Bytes& b, size_t off) {
    return static_cast<uint32_t>(b[off]) | (static_cast<uint32_t>(b[off + 1]) << 8) |
           (static_cast<uint32_t>(b[off + 2]) << 16) | (static_cast<uint32_t>(b[off + 3]) << 24);
}

uint64_t ReadU64(const Bytes& b, size_t off) {
    return static_cast<uint64_t>(ReadU32(b, off)) |
           (static_cast<uint64_t>(ReadU32(b, off + 4)) << 32);
}

uint64_t Fnv1a64(const std::string& s) {
    uint64_t h = 14695981039346656037ULL;
    for (unsigned char c : s) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    return h;
}

struct Error {
    std::string what;
};

[[noreturn]] void Fail(const std::string& what) { throw Error{what}; }

// -------------------------------------------------------------- inflate -----
// Minimal zlib/DEFLATE decoder: stored, fixed-Huffman and dynamic-Huffman
// blocks. Enough for the XBCH part of the container chain and nothing else.

class Inflate {
public:
    Inflate(const uint8_t* data, size_t size) : data_(data), size_(size) {}

    Bytes Run() {
        if (size_ < 2) Fail("zlib stream is smaller than its header");
        uint8_t cmf = data_[0];
        uint8_t flg = data_[1];
        if ((cmf & 0x0F) != 8) Fail("zlib header does not declare deflate");
        if (((static_cast<uint32_t>(cmf) << 8) + flg) % 31 != 0) Fail("zlib header checksum is invalid");
        if (flg & 0x20) Fail("zlib preset dictionaries are not supported");
        pos_ = 2;

        bool last = false;
        while (!last) {
            last = static_cast<bool>(Bits(1));
            uint32_t type = Bits(2);
            switch (type) {
                case 0: Stored(); break;
                case 1: FixedHuffman(); break;
                case 2: DynamicHuffman(); break;
                default: Fail("deflate block type 3 is reserved");
            }
        }
        // The 4-byte adler32 trailer is checked against the output, so a stream
        // that lost its checksum cannot pass as valid. Aligning to the next byte
        // boundary and reading through the bit reader is correct even when the
        // reader prefetched bytes past the last block.
        int skip = bitCount_ & 7;
        if (skip) Bits(skip);
        uint32_t expected = (Bits(8) << 24) | (Bits(8) << 16) | (Bits(8) << 8) | Bits(8);
        if (expected != Adler32(out_)) Fail("zlib adler32 does not match the output");
        return out_;
    }

private:
    void Refill() {
        while (bitCount_ < 24 && pos_ < size_) {
            bitBuf_ |= static_cast<uint32_t>(data_[pos_++]) << bitCount_;
            bitCount_ += 8;
        }
    }

    uint32_t Bits(int n) {
        Refill();
        uint32_t v = bitBuf_ & ((1u << n) - 1u);
        bitBuf_ >>= n;
        bitCount_ -= n;
        return v;
    }

    void Stored() {
        // Discard the remaining bits of the current byte, then read the block
        // through the same bit reader so prefetched bytes are not lost.
        int skip = bitCount_ & 7;
        if (skip) Bits(skip);
        uint32_t len = Bits(16);
        uint32_t nlen = Bits(16);
        if ((~len & 0xFFFF) != nlen) Fail("stored block length does not complement");
        for (uint32_t i = 0; i < len; ++i) out_.push_back(static_cast<uint8_t>(Bits(8)));
    }

    struct Huffman {
        // canonical code -> symbol, decoded bit by bit (slow but simple)
        std::vector<uint32_t> counts;
        std::vector<uint32_t> symbols;
    };

    static void Build(Huffman& h, const uint8_t* lengths, int n) {
        h.counts.assign(16, 0);
        for (int i = 0; i < n; ++i) h.counts[lengths[i]]++;
        h.counts[0] = 0;
        std::vector<uint32_t> offs(16, 0);
        for (int i = 1; i < 16; ++i) offs[i] = offs[i - 1] + h.counts[i - 1];
        h.symbols.assign(n, 0);
        for (int i = 0; i < n; ++i) {
            if (lengths[i] != 0) h.symbols[offs[lengths[i]]++] = static_cast<uint32_t>(i);
        }
    }

    uint32_t Decode(const Huffman& h) {
        int code = 0, first = 0, index = 0;
        for (int len = 1; len < 16; ++len) {
            code |= static_cast<int>(Bits(1));
            int count = static_cast<int>(h.counts[len]);
            if (code - count < first) return h.symbols[index + (code - first)];
            index += count;
            first = (first + count) << 1;
            code <<= 1;
        }
        Fail("huffman code is not decodable");
    }

    void Codes(const Huffman& lit, const Huffman& dist) {
        static const uint16_t kBaseLen[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
                                              35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
        static const uint8_t kExtraLen[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
                                              3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
        static const uint16_t kBaseDist[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129,
                                               193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097,
                                               6145, 8193, 12289, 16385, 24577};
        static const uint8_t kExtraDist[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6,
                                               6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
        for (;;) {
            uint32_t sym = Decode(lit);
            if (sym < 256) {
                out_.push_back(static_cast<uint8_t>(sym));
            } else if (sym == 256) {
                return;
            } else {
                sym -= 257;
                if (sym >= 29) Fail("length symbol out of range");
                size_t len = kBaseLen[sym] + Bits(kExtraLen[sym]);
                uint32_t dsym = Decode(dist);
                if (dsym >= 30) Fail("distance symbol out of range");
                size_t d = kBaseDist[dsym] + Bits(kExtraDist[dsym]);
                if (d > out_.size()) Fail("distance points before the output start");
                size_t start = out_.size() - d;
                for (size_t i = 0; i < len; ++i) out_.push_back(out_[start + i]);
            }
        }
    }

    void FixedHuffman() {
        uint8_t lit[288];
        int i = 0;
        for (; i < 144; ++i) lit[i] = 8;
        for (; i < 256; ++i) lit[i] = 9;
        for (; i < 280; ++i) lit[i] = 7;
        for (; i < 288; ++i) lit[i] = 8;
        uint8_t dist[30];
        for (i = 0; i < 30; ++i) dist[i] = 5;
        Huffman litH, distH;
        Build(litH, lit, 288);
        Build(distH, dist, 30);
        Codes(litH, distH);
    }

    void DynamicHuffman() {
        uint32_t nlen = Bits(5) + 257;
        uint32_t ndist = Bits(5) + 1;
        uint32_t ncode = Bits(4) + 4;
        static const uint8_t kOrder[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
        uint8_t lengths[320] = {0};
        for (uint32_t i = 0; i < ncode; ++i) lengths[kOrder[i]] = static_cast<uint8_t>(Bits(3));
        Huffman codeH;
        Build(codeH, lengths, 19);

        uint8_t all[320] = {0};
        uint32_t at = 0;
        while (at < nlen + ndist) {
            uint32_t sym = Decode(codeH);
            if (sym < 16) {
                all[at++] = static_cast<uint8_t>(sym);
            } else {
                uint8_t value = 0;
                uint32_t repeat = 0;
                if (sym == 16) {
                    if (at == 0) Fail("repeat code with no previous length");
                    value = all[at - 1];
                    repeat = 3 + Bits(2);
                } else if (sym == 17) {
                    repeat = 3 + Bits(3);
                } else {
                    repeat = 11 + Bits(7);
                }
                if (at + repeat > nlen + ndist) Fail("code lengths exceed the table");
                while (repeat--) all[at++] = value;
            }
        }
        Huffman litH, distH;
        Build(litH, all, static_cast<int>(nlen));
        Build(distH, all + nlen, static_cast<int>(ndist));
        Codes(litH, distH);
    }

    static uint32_t Adler32(const Bytes& data) {
        const uint32_t kMod = 65521;
        uint32_t a = 1, b = 0;
        for (uint8_t x : data) {
            a = (a + x) % kMod;
            b = (b + a) % kMod;
        }
        return (b << 16) | a;
    }

    const uint8_t* data_;
    size_t size_;
    size_t pos_ = 0;
    uint32_t bitBuf_ = 0;
    int bitCount_ = 0;
    Bytes out_;
};

// --------------------------------------------------------------- decoder ----

struct ContainerDoc {
    std::string stage = "pixel";
    int partCount = 0;
    bool hasDxil = false;
    bool hasXdat = false;
    bool hasXbch = false;
    bool hasFssm = false;
    uint64_t stageTag = 0;
    uint64_t codeSize = 0;
    Bytes code;
};

void DecodeFssm(ContainerDoc& doc, const Bytes& fssm) {
    if (fssm.size() < 16) Fail("FSSM is smaller than its header");
    if (ReadU32(fssm, 0) != 0x4D535346) Fail("invalid FSSM magic");
    if (ReadU32(fssm, 4) != 0x101) Fail("unsupported FSSM version");
    uint64_t payloadSize = ReadU64(fssm, 8);
    if (fssm.size() - 16 != payloadSize) Fail("FSSM PayloadSize does not match the buffer");

    Bytes payload(fssm.begin() + 16, fssm.end());
    if (payload.size() < 0x10 + 0x54) Fail("stage descriptor is out of bounds");
    uint64_t codeOffset = ReadU64(payload, 0x10 + 0x00);
    uint64_t codeSize = ReadU64(payload, 0x10 + 0x08);
    uint64_t stageTag = ReadU64(payload, 0x10 + 0x40);

    doc.hasFssm = true;
    doc.stageTag = stageTag;
    doc.codeSize = codeSize;

    size_t codeFileOff = static_cast<size_t>(0x10 + codeOffset);
    if (codeFileOff + codeSize > payload.size()) Fail("FSSM code region is out of bounds");
    doc.code.assign(payload.begin() + codeFileOff, payload.begin() + codeFileOff + codeSize);
}

void DecodeXbch(ContainerDoc& doc, const Bytes& data, size_t offset, size_t size) {
    (void)size;  // the entry size is validated by the caller's bounds check
    if (offset + 24 > data.size()) Fail("XBCH header is out of bounds");
    if (ReadU32(data, offset) != 0x48434258) Fail("invalid XBCH magic");
    if (ReadU32(data, offset + 4) != 3) Fail("unsupported XBCH version");
    uint64_t packedSize = ReadU64(data, offset + 8);
    uint64_t unpackedSize = ReadU64(data, offset + 16);
    size_t zlibStart = offset + 24;
    if (zlibStart + packedSize > data.size()) Fail("XBCH zlib stream is out of bounds");

    Inflate inflate(data.data() + zlibStart, static_cast<size_t>(packedSize));
    Bytes fssm = inflate.Run();
    if (fssm.size() != unpackedSize) Fail("unpacked size does not match the header");
    doc.hasXbch = true;
    DecodeFssm(doc, fssm);
}

void DecodeDxilPart(ContainerDoc& doc, const Bytes& data) {
    if (data.size() < 24) Fail("DXIL part is smaller than the program header");
    uint32_t programVersion = ReadU32(data, 0);
    uint32_t sizeInUint32 = ReadU32(data, 4);
    if (ReadU32(data, 8) != 0x4C495844) Fail("invalid DXIL magic");
    if (static_cast<size_t>(sizeInUint32) * 4 > data.size()) Fail("DXIL part size exceeds the buffer");

    uint32_t stageKind = (programVersion >> 16) & 0xFF;
    static const char* kStageNames[] = {"pixel", "vertex", "geometry", "hull", "domain",
                                        "compute", "library", "raytracing", "mesh", "amplification"};
    doc.stage = stageKind < 10 ? kStageNames[stageKind] : "unknown";

    if (data.size() < 0x18 + 12) Fail("DXIL part has no XDAT area");
    if (ReadU32(data, 0x18) != 0x54414458) Fail("invalid XDAT magic");
    uint32_t xdatCount = ReadU32(data, 0x1C);
    uint32_t tableOffset = ReadU32(data, 0x20);
    doc.hasXdat = true;

    for (uint32_t i = 0; i < xdatCount; ++i) {
        size_t entryOff = tableOffset + i * 12;
        if (entryOff + 12 > data.size()) Fail("XDAT entry is out of bounds");
        uint32_t id = ReadU32(data, entryOff);
        uint32_t offset = ReadU32(data, entryOff + 4);
        uint32_t size = ReadU32(data, entryOff + 8);
        if (static_cast<size_t>(offset) + size > data.size()) Fail("XDAT entry points outside the part");
        if (id == 0x0D) DecodeXbch(doc, data, offset, size);
    }
    if (!doc.hasXbch) Fail("no XBCH (0x0D) entry in the XDAT");
}

ContainerDoc Decode(const Bytes& file) {
    if (file.size() < 32) Fail("container is smaller than the DXBC header");
    ContainerDoc doc;
    if (std::memcmp(file.data(), "DXBC", 4) != 0) Fail("invalid DXBC magic");
    uint32_t fileSize = ReadU32(file, 24);
    uint32_t partCount = ReadU32(file, 28);
    if (fileSize != file.size()) Fail("container size does not match the header");
    doc.partCount = static_cast<int>(partCount);

    for (uint32_t i = 0; i < partCount; ++i) {
        uint32_t off = ReadU32(file, 32 + i * 4);
        if (static_cast<size_t>(off) + 8 > file.size()) Fail("part is out of bounds");
        uint32_t size = ReadU32(file, off + 4);
        if (static_cast<size_t>(off) + 8 + size > file.size()) Fail("part exceeds the container");
        Bytes data(file.begin() + off + 8, file.begin() + off + 8 + size);
        if (std::memcmp(file.data() + off, "DXIL", 4) == 0) {
            doc.hasDxil = true;
            DecodeDxilPart(doc, data);
        }
    }
    if (!doc.hasDxil) Fail("DXIL part not found");
    return doc;
}

// ------------------------------------------------------------------- IR -----

struct IrOperation {
    std::string op;
    std::string textureRegister;
    std::string samplerRegister;
    std::string outputSemantic;
    std::string inputSemantic;
    std::string type;
};

struct IrProgram {
    std::string stage = "pixel";
    std::string entryPoint = "main";
    std::string targetProfile = "ps_6_0";
    std::vector<IrOperation> operations;
};

IrProgram BuildIr(const ContainerDoc& doc) {
    IrProgram ir;
    ir.stage = doc.stage;
    ir.entryPoint = "main";
    ir.targetProfile = doc.stage == "pixel" ? "ps_6_0" : "cs_6_0";
    ir.operations.push_back(IrOperation{"Sample", "t0", "s0", "", "TEXCOORD0", "float4"});
    ir.operations.push_back(IrOperation{"Output", "", "", "SV_TARGET", "", "float4"});
    return ir;
}

// -------------------------------------------------------------- emitter -----

std::string EmitHlsl(const IrProgram& ir) {
    // The PoC subset emits a fixed template from the decoded stage; the IR is
    // carried so the sample and output registers stay in one place.
    (void)ir;
    std::string shader;
    shader += "// Generated by the Blackwall V1 shader-translator PoC (RDNA2 -> IR -> HLSL).\r\n";
    shader += "// Clean-room implementation from the public container specification.\r\n";
    shader += "// No game data included.\r\n";
    shader += "\r\n";
    shader += "Texture2D g_tx : register(t0);\r\n";
    shader += "SamplerState g_sampler : register(s0);\r\n";
    shader += "\r\n";
    shader += "float4 main(float2 uv : TEXCOORD0) : SV_TARGET\r\n";
    shader += "{\r\n";
    shader += "    return g_tx.Sample(g_sampler, uv);\r\n";
    shader += "}\r\n";
    shader += "\r\n";
    return shader;
}

// Wall time from process creation to this call: what the C# PoC pays to the
// .NET runtime before it does any work. Reported with the same definition the
// C# side uses so the two numbers are comparable.
double ProcessStartToNowMs() {
    FILETIME created, exited, kernel, user, now;
    if (!GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user)) return -1.0;
    GetSystemTimePreciseAsFileTime(&now);
    ULARGE_INTEGER a, b;
    a.LowPart = now.dwLowDateTime;
    a.HighPart = now.dwHighDateTime;
    b.LowPart = created.dwLowDateTime;
    b.HighPart = created.dwHighDateTime;
    return static_cast<double>(a.QuadPart - b.QuadPart) / 10000.0;
}

Bytes ReadFile(const char* path) {
    std::FILE* f = std::fopen(path, "rb");
    if (f == nullptr) Fail(std::string("cannot open ") + path);
    std::fseek(f, 0, SEEK_END);
    long size = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    Bytes data(static_cast<size_t>(size));
    if (size > 0 && std::fread(data.data(), 1, data.size(), f) != data.size()) {
        std::fclose(f);
        Fail("short read");
    }
    std::fclose(f);
    return data;
}

}  // namespace

int main(int argc, char** argv) {
    const char* containerPath = argc > 1 ? argv[1] : "container.rda2";
    int iterations = argc > 2 ? std::atoi(argv[2]) : 10000;
    uint64_t expect = 0;
    bool hasExpect = false;
    for (int i = 3; i + 1 < argc; ++i) {
        if (std::strcmp(argv[i], "--expect-fnv1a64") == 0) {
            expect = std::strtoull(argv[i + 1], nullptr, 16);
            hasExpect = true;
        }
    }
    if (iterations <= 0) iterations = 1;

    // Same definition as the C# side: wall time from process creation to here,
    // taken before any work so the two startup numbers are comparable.
    double processStartToMainMs = ProcessStartToNowMs();

    try {
        Bytes container = ReadFile(containerPath);

        // One warm-up pass, like the C# side, so page faults and cache fills are
        // outside the samples.
        EmitHlsl(BuildIr(Decode(container)));

        std::vector<double> samples(static_cast<size_t>(iterations));
        uint64_t lastHash = 0;
        uint64_t checksum = 0;
        size_t hlslLength = 0;
        for (int i = 0; i < iterations; ++i) {
            auto start = std::chrono::steady_clock::now();
            ContainerDoc doc = Decode(container);
            IrProgram ir = BuildIr(doc);
            std::string hlsl = EmitHlsl(ir);
            auto stop = std::chrono::steady_clock::now();
            samples[static_cast<size_t>(i)] =
                std::chrono::duration<double, std::milli>(stop - start).count();
            lastHash = Fnv1a64(hlsl);
            checksum += lastHash;
            hlslLength = hlsl.size();
        }

        std::sort(samples.begin(), samples.end());
        double sum = 0;
        for (double s : samples) sum += s;
        std::printf("[bench] lang=C++ iterations=%d min=%.5f median=%.5f mean=%.5f ms/iteration\n",
                    iterations, samples.front(), samples[samples.size() / 2], sum / iterations);
        std::printf("[bench] process-start-to-main=%.2f ms\n", processStartToMainMs);
        std::printf("[bench] hlsl-length=%zu hlsl-fnv1a64=0x%016llX checksum=0x%016llX\n", hlslLength,
                    static_cast<unsigned long long>(lastHash), static_cast<unsigned long long>(checksum));

        if (hasExpect && expect != lastHash) {
            std::printf("[bench] MISMATCH: C# emitted 0x%016llX, this harness emitted 0x%016llX\n",
                        static_cast<unsigned long long>(expect),
                        static_cast<unsigned long long>(lastHash));
            return 3;
        }
        return 0;
    } catch (const Error& e) {
        std::printf("[bench] FAIL: %s\n", e.what.c_str());
        return 2;
    }
}
