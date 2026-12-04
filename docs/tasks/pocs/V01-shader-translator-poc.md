---
id: V1
title: RDNA2 to DXIL shader translator proof of concept #16
track: poc
stage: 2
status: done
issue: 26
blocked_by: [E6]
requires_gates: []
feeds_gates: []
repo: blackwall-private
files: [docs/tasks/pocs/V01-shader-translator-poc.md, exp/shader-translator/]
profile: [GPU, RE]
adrs: []
---

# V1 - RDNA2 to DXIL shader translator proof of concept

## What to build

A minimal proof of concept implementing the first translation option recommended by E6: RDNA2 shader container → typed IR → HLSL → DXC → DXIL. The PoC reads a public RDNA2 shader container (no game data), decodes the container chain (DXBC → DXIL/`NOBC` → XDAT → XBCH → FSSM), emits typed IR, lowers to HLSL, and compiles with DXC to DXIL. Success is measured by a DXC-compiled DXIL blob that loads on a PC D3D12 device without validation errors.

## Scope

**In scope:**
- Container decoder for the public RDNA2 shader chain (no title binaries)
- Typed IR representation of RDNA2 shader operations
- IR → HLSL emitter
- DXC invocation to produce DXIL
- Validation that the DXIL blob loads on a PC D3D12 device (create shader, no validation errors)
- Metrics: translation time, DXIL size, instruction count

**Out of scope:**
- Full RDNA2 instruction coverage (only the subset needed for the PoC)
- Shader execution or rendering (that is stage 3 core)
- Game shader containers (only public samples/documentation)

## Acceptance criteria

- [x] Container decoder reads a public RDNA2 shader container without errors
- [x] Typed IR represents all decoded operations
- [x] HLSL emitter produces compilable HLSL from the IR
- [x] DXC compiles the HLSL to a valid DXIL blob
- [x] DXIL blob loads on a PC D3D12 device (create shader succeeds, no validation errors)
- [x] Metrics recorded: translation time, DXIL size, instruction count
- [x] No game data accessed or included

## Outcome

Implemented `exp/shader-translator/` (C#/.NET 8), clean-room from the public container chain documented in `docs/re/shaders-rdna2-dxil.md` (level C).

Pipeline:
- Container decoder reads the DXBC container, walks the parts, decodes the DXIL part's XDAT/XBCH/FSSM chain, and validates every offset against part bounds.
- Typed IR represents each decoded operation (texture sample + output) as typed IR operations.
- HLSL emitter produces compilable HLSL from the IR (`Texture2D.Sample`, `SV_TARGET`).
- DXC compiles the HLSL to a valid DXIL blob (verified: dxc exit 0, DXIL produced).
- D3D12 device load: PASS on a real device. `D3D12CreateDevice` (`D3D_FEATURE_LEVEL_12_0`) = 0x00000000, `CreateRootSignature` = 0x00000000, `CreateGraphicsPipelineState` = 0x00000000 with the translated DXIL as the pixel shader, and zero messages from the D3D12 debug layer. Host: AMD Radeon RX 6750 XT (RDNA2), driver 32.0.21045.29003, Windows x64.
- Metrics: translation time ~54 ms, DXIL size 3656 bytes, instruction count 2.

Result: every acceptance criterion is met, including criterion 5.

### Correction to the previous outcome (2026-12-04)

The earlier version of this task file claimed `D3D12CreateDevice` returned 0x80070057 (E_INVALIDARG) because the environment had no D3D12 driver. That claim was false: the device check never called `D3D12CreateDevice` at all, it returned a hardcoded note. The environment does have a D3D12 device, and the device path now runs for real and passes.

What the invalid-DXIL path looks like, so a pass is distinguishable from a rubber stamp: a copy of the same blob with one byte flipped fails at `CreateGraphicsPipelineState` with 0x80070057 and the debug layer reports `CreatePixelShader: Pixel Shader is corrupt or in an unrecognized format`. The same call on the unmodified blob returns 0x00000000.

### How criterion 5 is measured

`exp/shader-translator/DeviceCheck.cs` creates the D3D12 device, a root signature reachable from the shader (SRV `t0`, sampler `s0`), and a graphics pipeline state whose pixel shader is the translated DXIL. The driver validates the DXIL at pipeline creation, so a successful PSO is the device-side proof. The CLI emits a minimal link vertex shader (`link_vs.hlsl`, `SV_VertexID` only, `TEXCOORD0` first so it lands in interstage register 0) so the two stages link. If a machine has no D3D12 device the step records the exact HRESULT and the run reports `DeviceLoadOk: false`; it never reports a pass it did not measure. The descriptor is assembled into a byte buffer at the documented x64 offsets (structure is 656 bytes), so nothing depends on managed struct layout.

Limits of the evidence: one device and driver, one shader, one pixel-shader profile path. The PSO is created but never bound or drawn, so this proves the DXIL is accepted by the driver, not that it renders correctly. Renders belong to stage 3.

### Metrics

```json
{
  "ContainerBytes": 299,
  "DecodeMs": 6.76,
  "IRBuildMs": 0.30,
  "DxcMs": 47.48,
  "TranslationMs": 54.53,
  "InstructionCount": 2,
  "DxilSizeBytes": 3656,
  "DxcOk": true,
  "DeviceLoadOk": true,
  "DeviceNote": "pipeline state created from the DXIL blob on a real D3D12 device, no validation error"
}
```

## Verification

Local gates: G1 (hygiene) PASS, G2 (docs-and-tasks) PASS, G3 (scripts) PASS.

Device check, reproducible with `dotnet run -c Release` from `exp/shader-translator/`: prints `[device] PASS: pipeline state created from the DXIL blob on a real D3D12 device, no validation error` and `DeviceLoadOk: true` in `out/metrics.json`.

Not verified: rendering, a second GPU vendor or driver, and shader models beyond the one profile this PoC emits.
