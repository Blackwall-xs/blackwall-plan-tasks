// Device-side DXIL validation for the Blackwall V1 shader-translator PoC.
//
// Loads the produced DXIL blob on a real PC D3D12 device and asks the driver to
// build a pipeline state from it (D3D12 validates the DXIL at PSO creation).
// Everything here is raw vtable interop so the PoC keeps zero package
// dependencies; the D3D12_GRAPHICS_PIPELINE_STATE_DESC is assembled into a byte
// buffer at the documented x64 field offsets instead of being marshalled, which
// avoids layout drift between managed structs and the C header.
//
// No game data is read or written. If the machine has no D3D12 driver the call
// fails and the exact HRESULT is reported, never a fabricated success.

using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;

namespace ShaderTranslator;

/// <summary>Result of one device-side load attempt.</summary>
public sealed class DeviceLoadResult
{
    public bool Ok { get; init; }
    public string Note { get; init; } = "";
    public string DeviceHr { get; init; } = "";
    public string RootSignatureHr { get; init; } = "";
    public string PipelineStateHr { get; init; } = "";
}

public static class D3D12DeviceCheck
{
    // x64 field offsets of D3D12_GRAPHICS_PIPELINE_STATE_DESC, taken from the
    // C header (offsetof) with the Windows SDK 10.0.26100 and MSVC x64: the
    // structure is 656 bytes.
    private const int OffRootSignature = 0;
    private const int OffVsPtr = 8, OffVsLen = 16;
    private const int OffPsPtr = 24, OffPsLen = 32;
    private const int OffBlendState = 120;
    private const int OffSampleMask = 448;
    private const int OffRasterizer = 452;
    private const int OffDepthStencil = 496;
    private const int OffInputLayout = 552;
    private const int OffIbStripCut = 568;
    private const int OffTopologyType = 572;
    private const int OffNumRenderTargets = 576;
    private const int OffRtvFormats = 580;
    private const int OffDsvFormat = 612;
    private const int OffSampleDesc = 616;
    private const int OffNodeMask = 624;
    private const int OffCachedPso = 632;
    private const int OffFlags = 648;
    private const int PsoDescSize = 656;

    private static Guid IID_ID3D12Device = new Guid("189819f1-1db6-4b57-be54-1821339b85f7");
    private static Guid IID_ID3D12RootSignature = new Guid("c54a6b66-72df-4ee8-8be5-a946a1429214");
    private static Guid IID_ID3D12PipelineState = new Guid("765a30f3-f624-4c6f-a828-ace948622445");

    [StructLayout(LayoutKind.Sequential)]
    private struct DescRange
    {
        public int RangeType;
        public uint NumDescriptors;
        public uint BaseShaderRegister;
        public uint RegisterSpace;
        public uint OffsetInDescriptorsFromTableStart;
    }

    [StructLayout(LayoutKind.Explicit, Size = 32)]
    private struct RootParameter
    {
        [FieldOffset(0)] public int ParameterType;
        [FieldOffset(8)] public uint NumDescriptorRanges;
        [FieldOffset(16)] public IntPtr DescriptorRanges;
        [FieldOffset(24)] public int ShaderVisibility;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct RootSignatureDesc
    {
        public uint NumParameters;
        public IntPtr Parameters;
        public uint NumStaticSamplers;
        public IntPtr StaticSamplers;
        public int Flags;
    }

    [DllImport("d3d12.dll", ExactSpelling = true)]
    private static extern int D3D12CreateDevice(IntPtr adapter, int minimumFeatureLevel, ref Guid riid, out IntPtr device);

    [DllImport("d3d12.dll", ExactSpelling = true)]
    private static extern int D3D12SerializeRootSignature(ref RootSignatureDesc desc, int version, out IntPtr blob, out IntPtr errorBlob);

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    private delegate int CreateRootSignatureFn(IntPtr self, uint nodeMask, IntPtr blob, UIntPtr blobLength, ref Guid riid, out IntPtr rootSignature);

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    private delegate int CreateGraphicsPipelineStateFn(IntPtr self, IntPtr desc, ref Guid riid, out IntPtr pipelineState);

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    private delegate IntPtr GetBufferPointerFn(IntPtr self);

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    private delegate UIntPtr GetBufferSizeFn(IntPtr self);

    private const int D3D_FEATURE_LEVEL_12_0 = 0xC000;
    private const int D3D_ROOT_SIGNATURE_VERSION_1 = 1;

    /// <summary>
    /// Builds a graphics PSO whose pixel shader is <paramref name="dxilPath"/>.
    /// The vertex shader must already exist and must link to the pixel shader.
    /// </summary>
    public static DeviceLoadResult TryLoad(string dxilPath, string vsDxilPath)
    {
        IntPtr device = IntPtr.Zero, rootSig = IntPtr.Zero, pso = IntPtr.Zero;
        IntPtr descMem = IntPtr.Zero, vsMem = IntPtr.Zero, psMem = IntPtr.Zero;
        var result = new DeviceLoadResult { Ok = false, Note = "" };
        string devHr = "", rsHr = "", psoHr = "";

        try
        {
            if (!File.Exists(dxilPath))
                return new DeviceLoadResult { Ok = false, Note = "pixel shader DXIL missing" };
            if (!File.Exists(vsDxilPath))
                return new DeviceLoadResult { Ok = false, Note = "vertex shader DXIL missing" };

            byte[] ps = File.ReadAllBytes(dxilPath);
            byte[] vs = File.ReadAllBytes(vsDxilPath);

            // A DXBC/DXIL container starts with the DXBC magic.
            if (ps.Length < 4 || Encoding.ASCII.GetString(ps, 0, 4) != "DXBC")
                return new DeviceLoadResult { Ok = false, Note = "pixel shader blob is not a DXBC/DXIL container" };

            int hr = D3D12CreateDevice(IntPtr.Zero, D3D_FEATURE_LEVEL_12_0, ref IID_ID3D12Device, out device);
            devHr = Hr(hr);
            if (hr < 0 || device == IntPtr.Zero)
                return new DeviceLoadResult { Ok = false, DeviceHr = devHr, Note = $"no D3D12 device on this machine (D3D12CreateDevice {devHr})" };

            // Root signature the shader can reach: SRV t0 and sampler s0 tables.
            var ranges = new DescRange[2];
            ranges[0] = new DescRange { RangeType = 0, NumDescriptors = 1 };  // D3D12_DESCRIPTOR_RANGE_TYPE_SRV
            ranges[1] = new DescRange { RangeType = 3, NumDescriptors = 1 };  // ..._SAMPLER
            IntPtr rangeMem = Marshal.AllocHGlobal(Marshal.SizeOf<DescRange>() * 2);
            for (int i = 0; i < 2; i++)
                Marshal.StructureToPtr(ranges[i], rangeMem + i * Marshal.SizeOf<DescRange>(), false);

            IntPtr paramMem = Marshal.AllocHGlobal(Marshal.SizeOf<RootParameter>() * 2);
            for (int i = 0; i < 2; i++)
            {
                var p = new RootParameter
                {
                    ParameterType = 0, // D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE
                    NumDescriptorRanges = 1,
                    DescriptorRanges = rangeMem + i * Marshal.SizeOf<DescRange>(),
                    ShaderVisibility = 0, // D3D12_SHADER_VISIBILITY_ALL
                };
                Marshal.StructureToPtr(p, paramMem + i * Marshal.SizeOf<RootParameter>(), false);
            }

            var rsDesc = new RootSignatureDesc
            {
                NumParameters = 2,
                Parameters = paramMem,
                NumStaticSamplers = 0,
                StaticSamplers = IntPtr.Zero,
                Flags = 1, // D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT
            };

            hr = D3D12SerializeRootSignature(ref rsDesc, D3D_ROOT_SIGNATURE_VERSION_1, out IntPtr sigBlob, out IntPtr sigErr);
            if (hr < 0 || sigBlob == IntPtr.Zero)
            {
                string msg = sigErr != IntPtr.Zero ? ReadBlobText(sigErr) : "";
                return new DeviceLoadResult { Ok = false, DeviceHr = devHr, Note = $"D3D12SerializeRootSignature {Hr(hr)} {msg}".Trim() };
            }

            IntPtr sigPtr = GetBlobPointer(sigBlob);
            UIntPtr sigLen = GetBlobSize(sigBlob);

            var createRootSignature = (CreateRootSignatureFn)Marshal.GetDelegateForFunctionPointer(
                MethodSlot(device, 16), typeof(CreateRootSignatureFn));
            hr = createRootSignature(device, 0, sigPtr, sigLen, ref IID_ID3D12RootSignature, out rootSig);
            rsHr = Hr(hr);
            if (hr < 0 || rootSig == IntPtr.Zero)
                return new DeviceLoadResult { Ok = false, DeviceHr = devHr, RootSignatureHr = rsHr, Note = $"CreateRootSignature {rsHr}" };

            vsMem = Marshal.AllocHGlobal(vs.Length);
            Marshal.Copy(vs, 0, vsMem, vs.Length);
            psMem = Marshal.AllocHGlobal(ps.Length);
            Marshal.Copy(ps, 0, psMem, ps.Length);

            descMem = Marshal.AllocHGlobal(PsoDescSize);
            for (int i = 0; i < PsoDescSize; i++) Marshal.WriteByte(descMem, i, 0);

            Marshal.WriteIntPtr(descMem, OffRootSignature, rootSig);
            Marshal.WriteIntPtr(descMem, OffVsPtr, vsMem);
            Marshal.WriteIntPtr(descMem, OffVsLen, (IntPtr)vs.Length);
            Marshal.WriteIntPtr(descMem, OffPsPtr, psMem);
            Marshal.WriteIntPtr(descMem, OffPsLen, (IntPtr)ps.Length);

            // BlendState: everything off, full write mask on every render target.
            // Each D3D12_RENDER_TARGET_BLEND_DESC is 40 bytes; the write mask is at +36.
            for (int i = 0; i < 8; i++)
                Marshal.WriteByte(descMem, OffBlendState + 8 + i * 40 + 36, 0x0F);

            Marshal.WriteInt32(descMem, OffSampleMask, unchecked((int)0xFFFFFFFF));

            // RasterizerState: SOLID fill, no culling, depth clip on.
            Marshal.WriteInt32(descMem, OffRasterizer + 0, 3);  // D3D12_FILL_MODE_SOLID
            Marshal.WriteInt32(descMem, OffRasterizer + 4, 1);  // D3D12_CULL_MODE_NONE
            Marshal.WriteInt32(descMem, OffRasterizer + 24, 1); // DepthClipEnable

            // DepthStencilState: depth and stencil disabled (all zero).
            _ = OffDepthStencil;

            Marshal.WriteInt32(descMem, OffInputLayout + 8, 0);   // no vertex input layout: the VS uses SV_VertexID
            Marshal.WriteInt32(descMem, OffIbStripCut, 0);        // DISABLED
            Marshal.WriteInt32(descMem, OffTopologyType, 3);      // D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE
            Marshal.WriteInt32(descMem, OffNumRenderTargets, 1);
            Marshal.WriteInt32(descMem, OffRtvFormats, 28);       // DXGI_FORMAT_R8G8B8A8_UNORM
            Marshal.WriteInt32(descMem, OffDsvFormat, 0);         // DXGI_FORMAT_UNKNOWN
            Marshal.WriteInt32(descMem, OffSampleDesc + 0, 1);    // SampleDesc.Count
            Marshal.WriteInt32(descMem, OffSampleDesc + 4, 0);    // SampleDesc.Quality
            Marshal.WriteInt32(descMem, OffNodeMask, 0);
            Marshal.WriteInt32(descMem, OffCachedPso, 0);
            Marshal.WriteInt32(descMem, OffFlags, 0);             // D3D12_PIPELINE_STATE_FLAG_NONE

            var createPso = (CreateGraphicsPipelineStateFn)Marshal.GetDelegateForFunctionPointer(
                MethodSlot(device, 10), typeof(CreateGraphicsPipelineStateFn));
            hr = createPso(device, descMem, ref IID_ID3D12PipelineState, out pso);
            psoHr = Hr(hr);

            if (hr >= 0 && pso != IntPtr.Zero)
                return new DeviceLoadResult
                {
                    Ok = true,
                    DeviceHr = devHr,
                    RootSignatureHr = rsHr,
                    PipelineStateHr = psoHr,
                    Note = "pipeline state created from the DXIL blob on a real D3D12 device, no validation error",
                };

            return new DeviceLoadResult
            {
                Ok = false,
                DeviceHr = devHr,
                RootSignatureHr = rsHr,
                PipelineStateHr = psoHr,
                Note = $"device rejected the DXIL at CreateGraphicsPipelineState ({psoHr})",
            };
        }
        catch (DllNotFoundException)
        {
            return new DeviceLoadResult { Ok = false, Note = "d3d12.dll not available on this machine" };
        }
        catch (Exception ex)
        {
            return new DeviceLoadResult { Ok = false, DeviceHr = devHr, RootSignatureHr = rsHr, PipelineStateHr = psoHr, Note = "device check threw: " + ex.Message };
        }
        finally
        {
            if (pso != IntPtr.Zero) Marshal.Release(pso);
            if (rootSig != IntPtr.Zero) Marshal.Release(rootSig);
            if (device != IntPtr.Zero) Marshal.Release(device);
            if (descMem != IntPtr.Zero) Marshal.FreeHGlobal(descMem);
            if (vsMem != IntPtr.Zero) Marshal.FreeHGlobal(vsMem);
            if (psMem != IntPtr.Zero) Marshal.FreeHGlobal(psMem);
        }
    }

    private static IntPtr MethodSlot(IntPtr obj, int index)
        => Marshal.ReadIntPtr(Marshal.ReadIntPtr(obj), index * IntPtr.Size);

    private static IntPtr GetBlobPointer(IntPtr blob)
    {
        var fn = (GetBufferPointerFn)Marshal.GetDelegateForFunctionPointer(MethodSlot(blob, 3), typeof(GetBufferPointerFn));
        return fn(blob);
    }

    private static UIntPtr GetBlobSize(IntPtr blob)
    {
        var fn = (GetBufferSizeFn)Marshal.GetDelegateForFunctionPointer(MethodSlot(blob, 4), typeof(GetBufferSizeFn));
        return fn(blob);
    }

    private static string ReadBlobText(IntPtr blob)
    {
        IntPtr p = GetBlobPointer(blob);
        if (p == IntPtr.Zero) return "";
        return Marshal.PtrToStringAnsi(p) ?? "";
    }

    private static string Hr(int hr) => "0x" + hr.ToString("X8");
}
