# Language measurement for the V1 shader translator (ADR 0001)

ADR 0001 makes C++ the default language and allows a per-component exception
only with a measurement. The V1 PoC in `exp/shader-translator/` is written in
C#/.NET 8, so this folder holds that measurement.

Two harnesses, both C++17, both built from this folder:

| File | What it measures |
|---|---|
| `Measure.cpp` | The PoC's decode + IR + emit path, reimplemented, on the PoC's own fixture. Its HLSL output must hash to the same value the C# side prints, or it exits non-zero and the numbers do not count. |
| `DxcInProc.cpp` | DXC called in process through `dxcapi.h` / `dxcompiler.lib`, which is what a C++ component can do and the C# PoC cannot. |

The C# side is the PoC itself: `ShaderTranslator.exe --bench <iterations>`
runs the same decode + IR + emit loop and prints the same hash.

## Build and run

C++ compute harness, from a Developer prompt:

```
cl /std:c++17 /O2 /EHsc Measure.cpp
Measure.exe <fixture-container.rda2> 20000 --expect-fnv1a64 0xD8EB3B9940D4026E
```

In-process DXC harness, with the Windows SDK `bin\<version>\x64` folder (which
holds `dxcompiler.dll` and `dxil.dll`) on `PATH`:

```
cl /std:c++17 /O2 /EHsc DxcInProc.cpp ^
   /I "%WindowsSdkDir%Include\%WindowsSDKVersion%um" ^
   /link "%WindowsSdkDir%Lib\%WindowsSDKVersion%um\x64\dxcompiler.lib"
DxcInProc.exe <shader.hlsl> 50
```

C# side, from `exp/shader-translator/`:

```
dotnet run -c Release -- --gen-fixture
dotnet run -c Release -- --bench 20000
```

## Results

Measured 2026-12-04 on the reference host (Windows x64, AMD Radeon RX 6750 XT,
.NET SDK 8, MSVC 19.4x, Windows SDK 10.0.26100.0).

### Decode + IR + emit, 20,000 iterations, three runs each

| | C# (.NET 8) | C++17 |
|---|---|---|
| min | 0.00200 ms | 0.00230 ms |
| median | 0.00250 - 0.00260 ms | 0.00250 ms |
| mean | 0.00280 ms | 0.00258 - 0.00272 ms |
| emitted HLSL | 349 bytes, FNV-1a 64 `0xD8EB3B9940D4026E` | identical |

The compute path is a wash: both land within a few hundred nanoseconds per
shader, and the ordering flips between runs. At this size the language does not
decide the cost. The identical hash is the point of the harness - the two
implementations do the same work on the same input and produce the same bytes.

### Process start to the benchmark loop

| | C# (.NET 8) | C++17 |
|---|---|---|
| process start to `main` | 62.8 - 66.9 ms | 19.7 - 32.1 ms |

Both numbers include process creation on this machine, which is not free here
(a native `cmd /c exit` costs about 20 ms under the local anti-malware scan) and
both move with machine load. The difference is 30 to 47 ms, about 43 ms in the
typical run, and it is the .NET runtime loading before the first line of the
program runs. It is paid once per process, which matters for a CLI tool and does
not matter for a long-lived process.

### The DXC step, which is where the PoC spends its time

| | per compile |
|---|---|
| C# PoC, `dxc.exe` child process (`DxcMs` in `metrics.json`, 3 runs) | 42.7 - 50.1 ms |
| C++, in process, warm (median of 50 compiles) | 3.60 - 3.65 ms |
| C++, in process, cold (instances created, `dxcompiler.dll` loaded) | 5.74 - 6.05 ms |

The object both routes produce is byte-identical: 3656 bytes, FNV-1a 64
`0xD9B3D51D1A2F8168`. So the 39 to 46 ms difference is the process boundary and
a fresh `dxcompiler.dll` load per shader, not a different compiler.

### Build from clean

| | time |
|---|---|
| `dotnet build -c Release` (empty `bin/`, `obj/`) | 1,753 ms |
| `cl /O2`, one 500-line translation unit | about 157 ms (the Visual Studio environment call costs another 4.3 s per shell) |

## What the measurement supports

The PoC stays in C#, and the stage 3 translator is C++, with these numbers as
the reason:

- The compute path costs the same in both languages, so C# bought nothing there
  and loses nothing by being replaced later.
- A C++ component calls DXC in process: 3.6 ms per shader instead of 42 to 50 ms
  through a child process. Batch translation of a shader corpus is bounded by
  that barrier, not by the decoder.
- C++ starts about 43 ms sooner per process, and avoids a managed/native bridge
  into a core repository that ADR 0001 decided is C++.

Keeping this PoC as it is rather than porting it: the PoC is a stage 2 record of
the container chain, it passes the gates, and a port would produce the same
bytes. The port happens with the stage 3 component, on the real corpus, where
the measurement above says the gain actually is.

## Limits of the evidence

- One host, one GPU, one driver, one synthetic 299-byte fixture and one shader.
  A real corpus shifts the decode/IR/emit share against the DXC share.
- The C++ harness is an independent implementation of the same steps. Equality
  of output is verified by hash of the emitted HLSL, not by line review of two
  implementations against each other.
- The C++ harness does not do the D3D12 device check; that stays with the PoC.
- Timings are wall clock on a desktop machine, not CPU time, so they include
  scheduler and page-fault noise. The numbers above are the spread over three
  runs, not a confidence interval.
