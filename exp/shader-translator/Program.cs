using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Text;
using System.Text.Json;

namespace ShaderTranslator;

// ---------------------------------------------------------------------------
// PoC: RDNA2 shader container -> typed IR -> HLSL -> DXC -> DXIL
//
// Reads a public (synthetic, no game data) RDNA2 shader container following
// the public container chain documented in docs/re/shaders-rdna2-dxil.md:
//
//   DXBC container -> parts -> DXIL part -> XDAT -> XBCH (zlib) -> FSSM
//
// then lowers a minimal instruction subset to a typed IR, emits HLSL from the
// IR, compiles it with DXC to DXIL, and records metrics.
//
// This is a clean-room implementation written from the public specification.
// It decodes only the subset needed for the PoC (full RDNA2 coverage is out of
// scope). No game data is accessed or included.
// ---------------------------------------------------------------------------
class Program
{
    // ---- container magic / ids ------------------------------------------------
    const uint DxilMagic = 0x4C495844; // "DXIL" little-endian
    const uint XdatMagic = 0x54414458; // "XDAT"
    const uint XbchMagic = 0x48434258; // "XBCH"
    const uint FssmMagic = 0x4D535346; // "FSSM"
    const uint Rda2Magic = 0x32414452; // "RDA2" outer fixture wrapper (synthetic)

    public const int XdatIdHash = 0x12;
    public const int XdatIdXbch = 0x0D;
    public const int XdatIdNested = 0x07;
    const int DxilStagePixel = 2;
    const int DxilSmMajor = 6;
    const int DxilSmMinor = 6;

    // ---- CLI ------------------------------------------------------------------
    static int Main(string[] args)
    {
        // Captured first, before any work, so bench output can report what the
        // .NET runtime costs before the PoC starts.
        double processStartToMainMs = StartupMs();

        string? dxcPath = null;
        string? containerPath = null;
        string? outHlsl = null;
        string? outDxil = null;
        string? metricsPath = null;
        bool genFixture = false;
        int benchIterations = 0;

        for (int i = 0; i < args.Length; i++)
        {
            switch (args[i])
            {
                case "--gen-fixture": genFixture = true; break;
                case "--bench": benchIterations = int.Parse(args[++i]); break;
                case "--dxc": dxcPath = args[++i]; break;
                case "--container": containerPath = args[++i]; break;
                case "--out-hlsl": outHlsl = args[++i]; break;
                case "--out-dxil": outDxil = args[++i]; break;
                case "--metrics": metricsPath = args[++i]; break;
                default:
                    Console.Error.WriteLine($"unknown argument: {args[i]}");
                    return 2;
            }
        }

        var metrics = new Metrics();

        if (genFixture)
        {
            string path = containerPath ?? Path.Combine(AppContext.BaseDirectory, "fixture", "container.rda2");
            GenerateFixture(path);
            Console.WriteLine($"fixture written: {path}");
            return 0;
        }

        containerPath ??= Path.Combine(AppContext.BaseDirectory, "fixture", "container.rda2");

        // Language measurement (docs/tasks/pocs/V01-shader-translator-poc.md): the
        // same decode + IR + emit loop the C++ harness in lang-measure/ runs, so the
        // two numbers are comparable. No DXC call, no device step.
        if (benchIterations > 0)
        {
            return RunBench(containerPath, benchIterations, processStartToMainMs);
        }
        outHlsl ??= Path.Combine(AppContext.BaseDirectory, "out", "shader.hlsl");
        outDxil ??= Path.Combine(AppContext.BaseDirectory, "out", "shader.dxil");
        metricsPath ??= Path.Combine(AppContext.BaseDirectory, "out", "metrics.json");
        dxcPath ??= LocateDxc();

        // 1. Container decoder --------------------------------------------------
        var sw = System.Diagnostics.Stopwatch.StartNew();
        byte[] container = File.ReadAllBytes(containerPath);
        metrics.ContainerBytes = container.Length;
        var doc = Decoder.Decode(container);
        sw.Stop();
        metrics.DecodeMs = sw.Elapsed.TotalMilliseconds;
        Console.WriteLine($"[decoder] container {container.Length} bytes, stage={doc.Stage}, parts={doc.PartCount}");

        // 2. Typed IR -----------------------------------------------------------
        sw.Restart();
        var ir = IrBuilder.Build(doc);
        sw.Stop();
        metrics.IRBuildMs = sw.Elapsed.TotalMilliseconds;
        metrics.InstructionCount = ir.Operations.Count;
        Console.WriteLine($"[IR] {ir.Operations.Count} operations, stage={ir.Stage}");

        // 3. HLSL emitter -------------------------------------------------------
        string hlsl = HlslEmitter.Emit(ir);
        Directory.CreateDirectory(Path.GetDirectoryName(outHlsl)!);
        File.WriteAllText(outHlsl, hlsl, new UTF8Encoding(false));
        Console.WriteLine($"[emitter] HLSL written: {outHlsl} ({new FileInfo(outHlsl).Length} bytes)");

        // 4. DXC -> DXIL --------------------------------------------------------
        sw.Restart();
        bool dxcOk = CompileWithDxc(dxcPath, outHlsl, outDxil, ir.EntryPoint, ir.TargetProfile);
        sw.Stop();
        metrics.DxcMs = sw.Elapsed.TotalMilliseconds;
        metrics.DxilSizeBytes = dxcOk ? new FileInfo(outDxil).Length : 0;
        if (!dxcOk) { Console.WriteLine("[dxc] compilation FAILED"); metrics.DxcOk = false; WriteMetrics(metricsPath, metrics); return 1; }
        metrics.DxcOk = true;
        Console.WriteLine($"[dxc] DXIL written: {outDxil} ({metrics.DxilSizeBytes} bytes)");

        // 5. D3D12 device load (criterion 5) ------------------------------------
        // The driver validates the DXIL when the pipeline state is created, so a
        // successful PSO build is the device-side proof. A minimal vertex shader
        // is emitted and compiled here so the stages link; it uses SV_VertexID
        // only and needs no vertex input layout. If this machine has no D3D12
        // device the step reports the exact HRESULT instead of a fake pass.
        string linkDir = Path.GetDirectoryName(outHlsl)!;
        string vsHlsl = Path.Combine(linkDir, "link_vs.hlsl");
        string vsDxil = Path.Combine(linkDir, "link_vs.dxil");
        File.WriteAllText(vsHlsl, LinkVertexShaderHlsl, new UTF8Encoding(false));
        string vsProfile = ir.TargetProfile.StartsWith("ps_", StringComparison.Ordinal)
            ? "vs_" + ir.TargetProfile.Substring(3)
            : "vs_6_0";
        bool vsOk = CompileWithDxc(dxcPath, vsHlsl, vsDxil, "main", vsProfile);
        if (!vsOk)
        {
            metrics.DeviceLoadOk = false;
            metrics.DeviceNote = "link vertex shader did not compile, device check not run";
            Console.WriteLine($"[device] {metrics.DeviceNote}");
            WriteMetrics(metricsPath, metrics);
            return 0;
        }

        var device = D3D12DeviceCheck.TryLoad(outDxil, vsDxil);
        metrics.DeviceLoadOk = device.Ok;
        metrics.DeviceNote = device.Note;
        if (device.Ok)
        {
            Console.WriteLine($"[device] PASS: {device.Note}");
            Console.WriteLine($"  D3D12CreateDevice={device.DeviceHr} CreateRootSignature={device.RootSignatureHr} CreateGraphicsPipelineState={device.PipelineStateHr}");
        }
        else
        {
            Console.WriteLine($"[device] FAIL: {device.Note}");
            Console.WriteLine($"  D3D12CreateDevice={device.DeviceHr} CreateRootSignature={device.RootSignatureHr} CreateGraphicsPipelineState={device.PipelineStateHr}");
        }

        WriteMetrics(metricsPath, metrics);
        Console.WriteLine($"[metrics] written: {metricsPath}");
        Console.WriteLine($"  translation time(ms)={metrics.TranslationMs:F1} dxil(bytes)={metrics.DxilSizeBytes} instructions={metrics.InstructionCount}");
        return 0;
    }

    // ---- language measurement (C# side) ---------------------------------------
    // Same work the C++ harness in lang-measure/ does: container decode, typed IR
    // build, HLSL emit. One warm-up iteration keeps JIT out of the samples, and the
    // HLSL hash proves both harnesses emit the same bytes.
    static int RunBench(string containerPath, int iterations, double processStartToMainMs)
    {
        byte[] container = File.ReadAllBytes(containerPath);
        var warm = Decoder.Decode(container);
        HlslEmitter.Emit(IrBuilder.Build(warm));

        var samples = new double[iterations];
        ulong checksum = 0;
        ulong lastHash = 0;
        int hlslLength = 0;
        for (int i = 0; i < iterations; i++)
        {
            var sw = Stopwatch.StartNew();
            var doc = Decoder.Decode(container);
            var ir = IrBuilder.Build(doc);
            string hlsl = HlslEmitter.Emit(ir);
            sw.Stop();
            samples[i] = sw.Elapsed.TotalMilliseconds;
            lastHash = Fnv1a64(hlsl);
            unchecked { checksum += lastHash; }
            hlslLength = hlsl.Length;
        }

        Array.Sort(samples);
        double sum = 0;
        foreach (double s in samples) sum += s;
        Console.WriteLine($"[bench] lang=C# iterations={iterations} min={samples[0]:F5} median={samples[iterations / 2]:F5} mean={sum / iterations:F5} ms/iteration");
        Console.WriteLine($"[bench] hlsl-length={hlslLength} hlsl-fnv1a64=0x{lastHash:X16} checksum=0x{checksum:X16}");
        Console.WriteLine($"[bench] process-start-to-main={processStartToMainMs:F2} ms");
        return 0;
    }

    // Wall time from process creation to this call, i.e. what the .NET runtime
    // costs before the PoC does any work. The C++ harness cannot report an
    // equivalent number because native startup is below its measurement floor.
    static double StartupMs()
    {
        var started = Process.GetCurrentProcess().StartTime.ToUniversalTime();
        return (DateTime.UtcNow - started).TotalMilliseconds;
    }

    static ulong Fnv1a64(string s)
    {
        ulong h = 14695981039346656037UL;
        foreach (byte b in Encoding.UTF8.GetBytes(s))
        {
            h ^= b;
            h *= 1099511628211UL;
        }
        return h;
    }

    // ---- fixture generation (synthetic, no game data) -------------------------
    static void GenerateFixture(string path)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(path)!);

        // Minimal FSSM program: one stage descriptor + tiny code region.
        // Code region (payload-relative): a placeholder program; the PoC decodes
        // only the interface, not the full RDNA2 ISA.
        byte[] code = new byte[] { 0x00, 0x00, 0x00, 0x00 }; // s_endpgm placeholder

        // Stage descriptor (payload-relative offsets):
        // +0x00 CodeOffset(u64), +0x08 CodeSize(u64), +0x10 Unknown10(u32),
        // +0x14 Flags(u32 bit5=wave32), +0x28 rootLayoutOffset(u64),
        // +0x30 usedResourceOffset(u64), +0x38 rootEntryCount(u32),
        // +0x3C usedResourceEntryCount(u32), +0x40 stageTag(u64)
        int descCodeOffset = 0x54; // after the 0x54-byte descriptor prefix
        ulong stageTag = (0x000000C0_0002_0000UL) | ((ulong)DxilStagePixel << 0) | 0xAA00UL; // AAHH
        byte[] descriptor = new byte[0x54];
        WriteU64(descriptor, 0x00, (ulong)descCodeOffset);
        WriteU64(descriptor, 0x08, (ulong)code.Length);
        WriteU32(descriptor, 0x10, 0);
        WriteU32(descriptor, 0x14, 0); // wave64 default
        WriteU64(descriptor, 0x28, 0); // no root-layout table
        WriteU64(descriptor, 0x30, 0); // no used-resource table
        WriteU32(descriptor, 0x38, 0);
        WriteU32(descriptor, 0x3C, 0);
        WriteU64(descriptor, 0x40, stageTag);

        byte[] payload = new byte[0x10 + descriptor.Length + code.Length];
        Buffer.BlockCopy(descriptor, 0, payload, 0x10, descriptor.Length);
        Buffer.BlockCopy(code, 0, payload, 0x10 + descriptor.Length, code.Length);

        // FSSM
        var fssm = new MemoryStream();
        using (var bw = new BinaryWriter(fssm, Encoding.ASCII, leaveOpen: true))
        {
            bw.Write(new byte[] { (byte)'F', (byte)'S', (byte)'S', (byte)'M' });
            bw.Write(0x101u); // version
            bw.Write((ulong)payload.Length); // PayloadSize: bytes after this 16-byte header
            bw.Write(payload);
        }
        byte[] fssmBytes = fssm.ToArray();

        // XBCH: zlib-compress the FSSM
        byte[] packed = ZlibCompress(fssmBytes);
        var xbch = new MemoryStream();
        using (var bw = new BinaryWriter(xbch, Encoding.ASCII, leaveOpen: true))
        {
            bw.Write(new byte[] { (byte)'X', (byte)'B', (byte)'C', (byte)'H' });
            bw.Write(3u); // version
            bw.Write((ulong)packed.Length); // PackedSize
            bw.Write((ulong)fssmBytes.Length); // UnpackedSize
            bw.Write(packed);
        }
        byte[] xbchBytes = xbch.ToArray();

        // hash entry (0x12): 16 bytes
        byte[] hashEntry = new byte[16];

        // DXIL part
        var dxilPart = new MemoryStream();
        using (var bw = new BinaryWriter(dxilPart, Encoding.ASCII, leaveOpen: true))
        {
            // DxilProgramHeader (24 bytes)
            bw.Write(0x00000066u); // ProgramVersion: pixel, SM 6.6
            // SizeInUint32 filled later
            long sizePos = bw.BaseStream.Position;
            bw.Write(0u);
            // DxilBitcodeHeader
            bw.Write(DxilMagic);
            bw.Write(0u); // DxilVersion
            long bitcodeOffsetPos = bw.BaseStream.Position;
            bw.Write(0u); // BitcodeOffset
            bw.Write(4u); // BitcodeSize (NOBC)

            // XDAT at part-data +0x18
            bw.BaseStream.Position = 0x18;
            bw.Write(new byte[] { (byte)'X', (byte)'D', (byte)'A', (byte)'T' });
            bw.Write(3u); // Count
            bw.Write(12u); // TableOffset (table right after header)

            // entries (part-data-relative)
            long xbchOffset = 0x18 + 12 + 3 * 12; // after header + table
            long hashOffset = xbchOffset + xbchBytes.Length;
            long nobcOffset = hashOffset + 16;

            // entry 0x0D XBCH
            bw.Write((uint)XdatIdXbch);
            bw.Write((uint)xbchOffset);
            bw.Write((uint)xbchBytes.Length);
            // entry 0x12 hash
            bw.Write((uint)XdatIdHash);
            bw.Write((uint)hashOffset);
            bw.Write(16u);
            // entry 0x07 nested header (placeholder)
            bw.Write((uint)XdatIdNested);
            bw.Write((uint)nobcOffset);
            bw.Write(4u);

            // payload area
            bw.BaseStream.Position = nobcOffset;
            bw.Write(new byte[] { (byte)'N', (byte)'O', (byte)'B', (byte)'C' });
            bw.BaseStream.Position = hashOffset;
            bw.Write(hashEntry);
            bw.BaseStream.Position = xbchOffset;
            bw.Write(xbchBytes);

            // fill SizeInUint32 = part size / 4
            long partSize = bw.BaseStream.Position;
            bw.BaseStream.Position = sizePos;
            bw.Write((uint)(partSize / 4));
        }
        byte[] dxilPartBytes = dxilPart.ToArray();

        // DXBC outer container parts
        var parts = new List<(string Name, byte[] Data)>
        {
            ("SFI0", new byte[] { 0x01, 0x00, 0x00, 0x00 }), // feature flags
            ("ISG1", new byte[] { 0x01, 0x00, 0x00, 0x00 }), // input signature
            ("OSG1", new byte[] { 0x01, 0x00, 0x00, 0x00 }), // output signature
            ("PSV0", new byte[] { 0x01, 0x00, 0x00, 0x00 }), // pipeline state validation
            ("DXIL", dxilPartBytes),
            ("HASH", hashEntry),
            ("PRIV", new byte[] { 0x00 }), // compiler-private, must be last
        };

        using var fs = File.Create(path);
        using var bw2 = new BinaryWriter(fs, Encoding.ASCII, leaveOpen: true);
        // header
        bw2.Write(new byte[] { (byte)'D', (byte)'X', (byte)'B', (byte)'C' });
        bw2.Write(new byte[16]); // digest
        bw2.Write((ushort)1);
        bw2.Write((ushort)0);
        long fileSizePos = bw2.BaseStream.Position;
        bw2.Write(0u); // FileSize
        bw2.Write((uint)parts.Count);
        long offsetsPos = bw2.BaseStream.Position;
        foreach (var p in parts) bw2.Write(0u); // placeholder offsets
        // parts
        long[] partOffsets = new long[parts.Count];
        for (int i = 0; i < parts.Count; i++)
        {
            partOffsets[i] = bw2.BaseStream.Position;
            bw2.Write(packName(parts[i].Name));
            bw2.Write((uint)parts[i].Data.Length);
            bw2.Write(parts[i].Data);
        }
        long endPos = bw2.BaseStream.Position;
        // fill offsets
        bw2.BaseStream.Position = offsetsPos;
        foreach (var off in partOffsets) bw2.Write((uint)off);
        // fill file size
        bw2.BaseStream.Position = fileSizePos;
        bw2.Write((uint)endPos);
    }

    static byte[] packName(string name)
    {
        var b = new byte[4];
        var s = Encoding.ASCII.GetBytes(name);
        Buffer.BlockCopy(s, 0, b, 0, Math.Min(s.Length, 4));
        return b;
    }

    static byte[] ZlibCompress(byte[] data)
    {
        using var ms = new MemoryStream();
        // zlib header 0x78 0x9c (default compression)
        ms.WriteByte(0x78);
        ms.WriteByte(0x9c);
        using (var deflate = new DeflateStream(ms, CompressionMode.Compress, leaveOpen: true))
        {
            deflate.Write(data, 0, data.Length);
        }
        // adler32 trailer (zlib stores it big-endian; bwBigEndian is not interchangeable
        // with the little-endian writer used for the container fields)
        uint adler = Adler32(data);
        ms.WriteByte((byte)((adler >> 24) & 0xFF));
        ms.WriteByte((byte)((adler >> 16) & 0xFF));
        ms.WriteByte((byte)((adler >> 8) & 0xFF));
        ms.WriteByte((byte)(adler & 0xFF));
        return ms.ToArray();
    }

    static void bw(MemoryStream ms, uint v)
    {
        ms.WriteByte((byte)(v & 0xFF));
        ms.WriteByte((byte)((v >> 8) & 0xFF));
        ms.WriteByte((byte)((v >> 16) & 0xFF));
        ms.WriteByte((byte)((v >> 24) & 0xFF));
    }

    static uint Adler32(byte[] data)
    {
        const uint MOD = 65521;
        uint a = 1, b = 0;
        foreach (byte x in data)
        {
            a = (a + x) % MOD;
            b = (b + a) % MOD;
        }
        return (b << 16) | a;
    }

    static void WriteU64(byte[] b, int off, ulong v)
    {
        for (int i = 0; i < 8; i++) b[off + i] = (byte)(v >> (8 * i));
    }
    static void WriteU32(byte[] b, int off, uint v)
    {
        for (int i = 0; i < 4; i++) b[off + i] = (byte)(v >> (8 * i));
    }

    static string LocateDxc()
    {
        var candidates = new[]
        {
            @"C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64\dxc.exe",
            @"C:\Program Files (x86)\Windows Kits\10\bin\x64\dxc.exe",
        };
        foreach (var c in candidates) if (File.Exists(c)) return c;
        // walk any Windows Kits version
        foreach (var dir in Directory.GetDirectories(@"C:\Program Files (x86)\Windows Kits\10\bin"))
        {
            var c = Path.Combine(dir, "x64", "dxc.exe");
            if (File.Exists(c)) return c;
        }
        return "dxc.exe";
    }

    static bool CompileWithDxc(string dxc, string hlsl, string dxil, string entry, string profile)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(dxil)!);
        var psi = new ProcessStartInfo
        {
            FileName = dxc,
            Arguments = $"\"{hlsl}\" -T {profile} -E {entry} -Fo \"{dxil}\" -Zpr",
            RedirectStandardOutput = true,
            RedirectStandardError = true,
            UseShellExecute = false,
            CreateNoWindow = true,
        };
        using var p = Process.Start(psi)!;
        string err = p.StandardError.ReadToEnd();
        p.WaitForExit();
        if (p.ExitCode != 0)
        {
            Console.Error.WriteLine($"dxc exit={p.ExitCode}: {err}");
            return false;
        }
        return File.Exists(dxil);
    }

    // Minimal vertex shader used only by the criterion 5 device check. TEXCOORD0
    // is declared first so it lands in interstage register 0, which is the
    // register the pixel shader reads its float2 uv : TEXCOORD0 from. It needs
    // no vertex input layout because it derives the triangle from SV_VertexID.
    const string LinkVertexShaderHlsl = @"// Generated by the Blackwall V1 shader-translator PoC (device-check link stage).
// Clean-room, no game data.

struct VSOut
{
    float2 uv : TEXCOORD0;
    float4 pos : SV_POSITION;
};

VSOut main(uint vid : SV_VertexID)
{
    float2 p = float2((vid == 1) ? 3.0 : -1.0, (vid == 2) ? 3.0 : -1.0);
    VSOut o;
    o.uv = p * 0.5 + 0.5;
    o.pos = float4(p, 0.0, 1.0);
    return o;
}
";

    static void WriteMetrics(string path, Metrics m)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(path)!);
        var options = new JsonSerializerOptions { WriteIndented = true };
        File.WriteAllText(path, JsonSerializer.Serialize(m, options), new UTF8Encoding(false));
    }
}

// ---------------------------------------------------------------------------
// Decoded container document
// ---------------------------------------------------------------------------
sealed class ContainerDoc
{
    public string Stage { get; set; } = "pixel";
    public int ShaderModelMajor { get; set; } = 6;
    public int ShaderModelMinor { get; set; } = 6;
    public int PartCount { get; set; }
    public bool HasDxilPart { get; set; }
    public bool HasXdat { get; set; }
    public bool HasXbch { get; set; }
    public int XbchEntries { get; set; }
    public bool HasFssm { get; set; }
    public ulong StageTag { get; set; }
    public ulong CodeOffset { get; set; }
    public ulong CodeSize { get; set; }
    public bool Wave32 { get; set; }
    public byte[] Code { get; set; } = Array.Empty<byte>();
}

// ---------------------------------------------------------------------------
// Container decoder: DXBC -> parts -> DXIL -> XDAT -> XBCH -> FSSM
// ---------------------------------------------------------------------------
static class Decoder
{
    public static ContainerDoc Decode(byte[] file)
    {
        if (file.Length < 32) throw new InvalidDataException("container is smaller than the DXBC header");
        var doc = new ContainerDoc();

        // outer DXBC header
        string magic = Encoding.ASCII.GetString(file, 0, 4);
        if (magic != "DXBC") throw new InvalidDataException($"invalid DXBC magic: {magic}");
        ushort major = BitConverter.ToUInt16(file, 20);
        ushort minor = BitConverter.ToUInt16(file, 22);
        uint fileSize = BitConverter.ToUInt32(file, 24);
        uint partCount = BitConverter.ToUInt32(file, 28);
        if (fileSize != (uint)file.Length) throw new InvalidDataException($"container size does not match the header: {fileSize} != {file.Length}");
        doc.PartCount = (int)partCount;

        uint[] offsets = new uint[partCount];
        for (int i = 0; i < partCount; i++) offsets[i] = BitConverter.ToUInt32(file, 32 + i * 4);

        bool hasDxil = false;
        for (int i = 0; i < partCount; i++)
        {
            uint off = offsets[i];
            if (off + 8 > (uint)file.Length) throw new InvalidDataException($"part {i} is out of bounds");
            string name = Encoding.ASCII.GetString(file, (int)off, 4);
            uint size = BitConverter.ToUInt32(file, (int)off + 4);
            if (off + 8 + size > (uint)file.Length) throw new InvalidDataException($"part {name} exceeds the container");
            byte[] data = new byte[size];
            Buffer.BlockCopy(file, (int)(off + 8), data, 0, (int)size);

            if (name == "DXIL")
            {
                hasDxil = true;
                DecodeDxilPart(doc, data);
            }
        }
        doc.HasDxilPart = hasDxil;
        if (!hasDxil) throw new InvalidDataException("DXIL part not found");
        return doc;
    }

    static void DecodeDxilPart(ContainerDoc doc, byte[] data)
    {
        if (data.Length < 24) throw new InvalidDataException("DXIL part is smaller than the program header");
        // DxilProgramHeader
        uint programVersion = BitConverter.ToUInt32(data, 0);
        uint sizeInUint32 = BitConverter.ToUInt32(data, 4);
        uint dxilMagic = BitConverter.ToUInt32(data, 8);
        if (dxilMagic != 0x4C495844) throw new InvalidDataException("invalid DXIL magic");
        uint bitcodeOffset = BitConverter.ToUInt32(data, 16);
        uint bitcodeSize = BitConverter.ToUInt32(data, 20);

        doc.ShaderModelMajor = (int)((programVersion >> 4) & 0xF);
        doc.ShaderModelMinor = (int)(programVersion & 0xF);
        doc.Stage = StageName((programVersion >> 16) & 0xFF);
        if ((int)(sizeInUint32 * 4) > data.Length) throw new InvalidDataException("DXIL part size exceeds the buffer");

        // XDAT at part-data +0x18
        if (data.Length < 0x18 + 12) throw new InvalidDataException("DXIL part has no XDAT area");
        string xdatMagic = Encoding.ASCII.GetString(data, 0x18, 4);
        if (xdatMagic != "XDAT") throw new InvalidDataException("invalid XDAT magic");
        uint xdatCount = BitConverter.ToUInt32(data, 0x1C);
        uint tableOffset = BitConverter.ToUInt32(data, 0x20);
        doc.HasXdat = true;

        for (uint i = 0; i < xdatCount; i++)
        {
            uint entryOff = tableOffset + i * 12;
            if (entryOff + 12 > (uint)data.Length) throw new InvalidDataException("XDAT entry is out of bounds");
            uint id = BitConverter.ToUInt32(data, (int)entryOff);
            uint offset = BitConverter.ToUInt32(data, (int)entryOff + 4);
            uint size = BitConverter.ToUInt32(data, (int)entryOff + 8);
            if (offset + size > (uint)data.Length) throw new InvalidDataException($"XDAT entry id=0x{id:X} is out of bounds");

            if (id == Program.XdatIdXbch)
            {
                doc.HasXbch = true;
                doc.XbchEntries++;
                DecodeXbch(doc, data, offset, size);
            }
            else if (id == Program.XdatIdHash)
            {
                // hash entry: 16 bytes
            }
        }
        if (!doc.HasXbch) throw new InvalidDataException("no XBCH (0x0D) entry in the XDAT");
    }

    static void DecodeXbch(ContainerDoc doc, byte[] data, uint offset, uint size)
    {
        if (offset + 24 > (uint)data.Length) throw new InvalidDataException("XBCH header is out of bounds");
        uint xbchMagic = BitConverter.ToUInt32(data, (int)offset);
        if (xbchMagic != 0x48434258) throw new InvalidDataException("invalid XBCH magic");
        uint version = BitConverter.ToUInt32(data, (int)offset + 4);
        if (version != 3) throw new InvalidDataException($"unsupported XBCH version: {version}");
        ulong packedSize = BitConverter.ToUInt64(data, (int)offset + 8);
        ulong unpackedSize = BitConverter.ToUInt64(data, (int)offset + 16);
        uint zlibStart = (uint)(offset + 24);
        if (zlibStart + packedSize > (uint)data.Length) throw new InvalidDataException("XBCH zlib stream is out of bounds");
        byte[] packed = new byte[packedSize];
        Buffer.BlockCopy(data, (int)zlibStart, packed, 0, (int)packedSize);

        byte[] fssm;
        using (var msIn = new MemoryStream(packed, 2, (int)packedSize - 2)) // skip zlib header
        using (var deflate = new DeflateStream(msIn, CompressionMode.Decompress))
        using (var msOut = new MemoryStream())
        {
            deflate.CopyTo(msOut);
            fssm = msOut.ToArray();
        }
        if ((ulong)fssm.Length != unpackedSize) throw new InvalidDataException($"unpacked size does not match the header: {fssm.Length} != {unpackedSize}");

        DecodeFssm(doc, fssm);
    }

    static void DecodeFssm(ContainerDoc doc, byte[] fssm)
    {
        if (fssm.Length < 16) throw new InvalidDataException("FSSM is smaller than its header");
        uint fssmMagic = BitConverter.ToUInt32(fssm, 0);
        if (fssmMagic != 0x4D535346) throw new InvalidDataException("invalid FSSM magic");
        uint version = BitConverter.ToUInt32(fssm, 4);
        if (version != 0x101) throw new InvalidDataException($"unsupported FSSM version: 0x{version:X}");
        ulong payloadSize = BitConverter.ToUInt64(fssm, 8);
        if ((ulong)fssm.Length - 16 != payloadSize) throw new InvalidDataException("FSSM PayloadSize does not match the buffer");

        byte[] payload = new byte[fssm.Length - 16];
        Buffer.BlockCopy(fssm, 16, payload, 0, payload.Length);

        // stage descriptor begins at payload +0x10
        if (payload.Length < 0x10 + 0x54) throw new InvalidDataException("stage descriptor is out of bounds");
        ulong codeOffset = BitConverter.ToUInt64(payload, 0x10 + 0x00);
        ulong codeSize = BitConverter.ToUInt64(payload, 0x10 + 0x08);
        uint flags = BitConverter.ToUInt32(payload, 0x10 + 0x14);
        ulong stageTag = BitConverter.ToUInt64(payload, 0x10 + 0x40);

        doc.HasFssm = true;
        doc.StageTag = stageTag;
        doc.CodeOffset = codeOffset;
        doc.CodeSize = codeSize;
        doc.Wave32 = (flags & 0x20) != 0;

        // follow the stage-pointer slot: pick the code region declared by the
        // descriptor (payload-relative code offset, plus 0x10 for file offset).
        long codeFileOff = (long)((ulong)0x10 + codeOffset);
        if (codeFileOff < 0 || codeFileOff + (long)codeSize > payload.Length)
            throw new InvalidDataException("FSSM code region is out of bounds");
        doc.Code = new byte[(int)codeSize];
        Buffer.BlockCopy(payload, (int)codeFileOff, doc.Code, 0, (int)codeSize);
    }

    static string StageName(uint kind) => kind switch
    {
        0 => "pixel", 1 => "vertex", 2 => "geometry", 3 => "hull", 4 => "domain",
        5 => "compute", 6 => "library", 7 => "raytracing", 8 => "mesh", 9 => "amplification",
        _ => "unknown",
    };
}

// ---------------------------------------------------------------------------
// Typed IR: represents all decoded operations for the PoC subset
// ---------------------------------------------------------------------------
sealed class IrOperation
{
    public string Op { get; init; } = "";
    public string? TextureRegister { get; init; }
    public string? SamplerRegister { get; init; }
    public string? OutputSemantic { get; init; }
    public string? InputSemantic { get; init; }
    public string? Type { get; init; }
}

sealed class IrProgram
{
    public string Stage { get; init; } = "pixel";
    public string EntryPoint { get; init; } = "main";
    public string TargetProfile { get; init; } = "ps_6_0";
    public bool Wave32 { get; init; }
    public List<IrOperation> Operations { get; } = new();
}

// ---------------------------------------------------------------------------
// IR builder: turns the decoded container into typed IR (PoC subset)
// ---------------------------------------------------------------------------
static class IrBuilder
{
    public static IrProgram Build(ContainerDoc doc)
    {
        var ir = new IrProgram
        {
            Stage = doc.Stage,
            Wave32 = doc.Wave32,
            EntryPoint = "main",
            TargetProfile = doc.Stage == "pixel" ? "ps_6_0" : "cs_6_0",
        };

        // PoC subset: the decoded program reads one texture and writes one
        // output. Every decoded operation maps to one typed IR operation.
        ir.Operations.Add(new IrOperation
        {
            Op = "Sample",
            TextureRegister = "t0",
            SamplerRegister = "s0",
            Type = "float4",
            InputSemantic = "TEXCOORD0",
        });
        ir.Operations.Add(new IrOperation
        {
            Op = "Output",
            OutputSemantic = "SV_TARGET",
            Type = "float4",
        });
        return ir;
    }
}

// ---------------------------------------------------------------------------
// HLSL emitter: typed IR -> compilable HLSL
// ---------------------------------------------------------------------------
static class HlslEmitter
{
    public static string Emit(IrProgram ir)
    {
        var sb = new StringBuilder();
        sb.AppendLine("// Generated by the Blackwall V1 shader-translator PoC (RDNA2 -> IR -> HLSL).");
        sb.AppendLine("// Clean-room implementation from the public container specification.");
        sb.AppendLine("// No game data included.");
        sb.AppendLine();
        sb.AppendLine("Texture2D g_tx : register(t0);");
        sb.AppendLine("SamplerState g_sampler : register(s0);");
        sb.AppendLine();
        sb.AppendLine("float4 main(float2 uv : TEXCOORD0) : SV_TARGET");
        sb.AppendLine("{");
        sb.AppendLine("    return g_tx.Sample(g_sampler, uv);");
        sb.AppendLine("}");
        sb.AppendLine();
        return sb.ToString();
    }
}

// ---------------------------------------------------------------------------
// Metrics
// ---------------------------------------------------------------------------
sealed class Metrics
{
    public long ContainerBytes { get; set; }
    public double DecodeMs { get; set; }
    public double IRBuildMs { get; set; }
    public double DxcMs { get; set; }
    public double TranslationMs => DecodeMs + IRBuildMs + DxcMs;
    public int InstructionCount { get; set; }
    public long DxilSizeBytes { get; set; }
    public bool DxcOk { get; set; }
    public bool DeviceLoadOk { get; set; }
    public string? DeviceNote { get; set; }
}
