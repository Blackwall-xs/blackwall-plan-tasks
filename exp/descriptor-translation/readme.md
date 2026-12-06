# V3 - Descriptor translation proof of concept

Proof of concept of the three descriptor translation strategies from E4:
(1) real heap plus mirror, (2) shadow memory + bind-time translation,
(3) VA identity. Each strategy is implemented side by side, with handle
resolution for heaps, hand-built tables and unmapped addresses, a run of the
CBV `INVALID_CALL` on all three paths on a real GPU, and metrics for the
per-bind cost of bind-time translation and the CBV failure symptom.

## What this change proves

That the three descriptor translation strategies can be implemented side by
side, that handle resolution covers the three documented cases (known heap,
hand-built title table, unmapped/stale diagnostic), and that the CBV problem is
reproducible or not, path by path, on a real device:

- the per-bind cost of bind-time translation is measured on a hardware D3D12
  device (`measured_on_host=true`), with the descriptor increment queried from
  the driver;
- the CBV paths from E4 section 6.3 were executed on the host GPU and their
  observed symptom recorded, each one after a control that proves the pipeline
  works with a valid descriptor.

The three paths do **not** behave the way E4 predicted. Path B in particular
does not fault; see the host-run section.

## Host run (measured)

Measured on 2026-12-06 on this machine. Nothing here is modelled.

| Item | Value |
|---|---|
| Adapter | AMD Radeon RX 6750 XT, vendor 0x1002 device 0x73DF |
| Dedicated video memory | 12243 MB |
| Driver | 32.0.21045.29003 |
| Adapter class | Discrete (UMA no, cache-coherent UMA no) |
| Descriptor increment CBV/SRV/UAV | 32 B (queried, not hardcoded) |
| Descriptor increment sampler | 16 B |
| Descriptor increment RTV | 32 B |
| Descriptor increment DSV | 224 B |

### Per-bind cost of bind-time translation

4096 descriptors per pass, 8 timed passes, 32768 binds per strategy, QPC timing
around command-list recording on the hardware device. Command lists are
recorded and never executed, so this is the CPU cost a bind pays on the render
thread.

| Strategy | ns/bind (median of 3 runs) | Range over 3 runs |
|---|---|---|
| 1, real heap + mirror (`CopyDescriptorsSimple` + bind) | 16.0 | 14.7 - 16.7 |
| 2, shadow + bind-time (`CreateConstantBufferView` + bind) | 16.1 | 15.6 - 18.4 |
| 3, VA identity (bind only, lower bound) | 8.4 | 8.3 - 8.9 |

Reproduce with `--slots N --passes N`. The numbers are sensitive to machine
load: one run taken while the probe children were compiling showed 23 / 47 / 15
ns, so treat a single run as approximate and compare medians.

Bind-time translation costs about 8 ns per bind over the bind itself on this
driver. At 60 Hz with a 16.6 ms frame that is 0.05 percent of the frame for
4096 binds.

### CBV failure symptom on the three paths

Each path ran in its own child process after a control dispatch on the same
pipeline. Control = a valid descriptor, dispatched, read back as the marker
`0x3F800000`. All three controls passed, so the fixtures are sound and the
symptoms below are the paths, not the harness.

| Path | Control | Observed symptom |
|---|---|---|
| A. `CreateConstantBufferView` with a title address, debug layer on | valid CBV accepted with no message | validation message **id 649, severity 1**: "ID3D12Device::CreateConstantBufferView: pDesc->BufferLocation 0x0000000f00001000 does not belong to any existing Resource or Heap", and the process is **terminated at the call** (exit code 2173 / 0x87D) even with break-on-severity disabled |
| A. same call, debug layer off | same | call returns void, no message, no API error, device stays alive (`GetDeviceRemovedReason` = S_OK). The failure is completely silent |
| B. 16 raw descriptor bytes in a shader-visible heap | valid descriptor executed and read back | **no fault**. The dispatch executed and the shader read `0x00000000`; no API error, no device removal (`S_OK`). A raw-write check (swap the descriptor to a second buffer holding `0x40000000`) still read `0x3F800000`, so **raw CPU writes into this shader-visible heap are not visible to the GPU** on this driver, and the raw-bytes path produces silent zeros instead of the predicted fault |
| C. root CBV with a title address | valid descriptor executed and read back | **device removed**: `DXGI_ERROR_DEVICE_HUNG` (0x887A0006); no API call on the way in reports anything |

What E4 predicted for B was a page fault, device removal or hang. On this AMD
driver the observed symptom is silent wrong data: no fault, no device removal,
no message, and the raw descriptor never becomes effective. Why the raw write
does not reach the GPU (driver-side copy of the heap, or memory visibility) was
not established here; two independent checks agree that it does not.

## What it does not prove

- Strategy 3 (VA identity) end-to-end: it depends on E5 (address-space
  mapping), which is not part of this PoC. Only its lower-bound bind cost is
  measured.
- Observing title writes to descriptor memory for strategy 1 (E4 open
  question 5): the title writes descriptor memory directly, so the mirror
  refresh mechanism is not implemented here.
- The mechanism behind path B's silence, and whether an NVIDIA or integrated
  adapter behaves as E4 predicted. The code is portable and reports what it
  sees; the symptom table above is one driver's answer.
- Real title descriptor contents. Every descriptor, address and size is
  synthetic.

## Device selection (portability)

No vendor ID, no vendor capability and no adapter index appears in the
selection logic. Vendor and device IDs are printed for the report only.

- Adapters are enumerated with DXGI in the order DXGI prefers.
- Adapters flagged `DXGI_ADAPTER_FLAG_SOFTWARE` are rejected. There is no WARP
  fallback: if no hardware adapter accepts `D3D12CreateDevice`, the run reports
  that and stops, because a software device would replace the measurement.
- The first non-software adapter that accepts `D3D12CreateDevice` at feature
  level 11_0 is used.
- The adapter class is a capability query: `D3D12_FEATURE_DATA_ARCHITECTURE`,
  `UMA` or `CacheCoherentUMA` means integrated, otherwise discrete. That is the
  input the E5 heap-selection rule needs.
- Descriptor increments, resource addresses and alignment come from the device
  at run time.

The same source therefore selects a discrete NVIDIA card as Discrete, an
integrated adapter as Integrated, and never hardcodes a conclusion.

## Build

Windows, MSVC and the Windows SDK. No build system file lives in this folder;
the binary and its PDB are not committed (G1 forbids both), so build out of
tree:

```
call "D:\Programas\VSBuildTools\VC\Auxiliary\Build\vcvars64.bat"
cd exp\descriptor-translation
mkdir "%TEMP%\v3-poc"
cl /nologo /std:c++17 /EHsc /O2 /W4 *.cpp d3d12.lib dxgi.lib d3dcompiler.lib ^
   /Fo:"%TEMP%\v3-poc\\" /Fe:"%TEMP%\v3-poc\descriptor-translation.exe"
```

Building into `%TEMP%` keeps the checkout clean; nothing in this folder is a
build artifact.

The core file `main.cpp` keeps the device-free model, so the model half still
compiles on any C++17 platform; the `d3d12_*.cpp` files are Windows only.

Toolchain locations on this machine, for the next worker: `vcvars64.bat` at
`D:\Programas\VSBuildTools\VC\Auxiliary\Build\vcvars64.bat`, `cmake.exe` at
`D:\Programas\VSBuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe`,
`ninja.exe` beside it under `...\Common\CMake\Ninja\`, and the Windows SDK
10.0.26100.0 under `C:\Program Files (x86)\Windows Kits\10\`.

## Run

```
descriptor-translation.exe                     full run: model, host metrics, four probe children
descriptor-translation.exe --no-probes         model and host metrics only
descriptor-translation.exe --slots 4096 --passes 8
descriptor-translation.exe --phase probes --probe a --debug-layer
descriptor-translation.exe --phase probes --probe b
```

Each CBV probe runs in its own process because a probe deliberately removes the
device, and because the D3D12 debug layer has to be enabled before the first
device exists in a process. Path A with the debug layer **terminates that
process** at the call; the parent reports the exit code. Set `V3_TRACE=1` to
see each step of a probe on stderr.

The probes are expected to disturb the GPU. On this host path C removes the
device with `DXGI_ERROR_DEVICE_HUNG`; the desktop recovers, the process that
caused it does not reuse the device.

## Files

| File | Purpose |
|---|---|
| `types.h` / `types.cpp` | Synthetic descriptor, handle, heap, resource types; increment query placeholder |
| `strategies.h` / `strategies.cpp` | The three translation strategies side by side |
| `handles.h` / `handles.cpp` | Handle resolution: heap, hand-built table, unmapped/stale diagnostic |
| `cbv.h` / `cbv.cpp` | CBV validation and `INVALID_CALL` model on the three paths |
| `metrics.h` / `metrics.cpp` | Per-bind bind-time cost model; expected CBV symptom per GPU class |
| `d3d12_host.h` / `d3d12_host.cpp` | Host device: adapter enumeration, capability class, debug layer, queue idle |
| `d3d12_bind.h` / `d3d12_bind.cpp` | Per-bind cost of all three strategies on the real device |
| `d3d12_probe.h` / `d3d12_probe.cpp` | The three CBV paths executed on the host, each with a control |
| `main.cpp` | Runner: model, host metrics, probe children |
| `readme.md` | This file |

## Data discipline

All descriptor, resource, handle and VA values are synthetic placeholders.
No descriptor size, no offset, no address and no field value is taken from any
title binary, per AGENTS.md section 4 and the E4 study hygiene note. The title
address used by the probes (`0x0000000F00001000`) is a synthetic unmapped
value. No game data is accessed or included.

## Acceptance criteria

- [x] All three translation strategies implemented
- [x] Handle resolution works for heaps, hand-built tables, unmapped addresses
- [x] CBV failure executed on all three paths (title address, raw bytes, root CBV) on the host GPU
- [x] Metrics recorded: per-bind cost of bind-time translation (host, ns/bind), CBV failure symptom per host GPU (host)
- [x] `measured_on_host=true`, on a hardware adapter, no WARP
- [x] No game data accessed or included

## Local gates

`pwsh tools/check-gates.ps1` output is recorded in the pull request for this
branch.

## Related

- E4 study: `../../docs/re/descriptors-heaps.md` (descriptor layout, the three
  strategies, handle resolution, the CBV `INVALID_CALL` problem)
- Task file: `../../docs/tasks/pocs/V03-descriptor-translation-poc.md`
