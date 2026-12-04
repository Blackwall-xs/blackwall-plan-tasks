# E7 - Reading a working compatibility build: `jaxe-amd v2026.12.03.1`

Finding for issue #41, executed against the protocol in
[`docs/reference-analysis-jaxe-amd.md`](../reference-analysis-jaxe-amd.md) and the
scope in [`docs/tasks/studies/E07-third-party-reference-analysis.md`](../tasks/studies/E07-third-party-reference-analysis.md).

**Evidence level: B overall.** Level A for the archive, its inventory and
everything read out of the PE headers, the export tables and the launcher
script. Level B for the mechanism of each subsystem, which is inferred from
imports, symbols and diagnostic strings rather than from a run or from source.
Nothing in this file was measured on a running build, so plan rows 3.8 and the
whole measurement sheet are still open.

Red lines applied (plan section 3.9): no title was opened, no title data, import
table, offset, string or capture appears here, no third-party code is
reproduced, and no third-party tuning value is recorded as a requirement. Only
hashes, PE metadata, public API names and observed behaviour are recorded.

---

## 1. The archive

| Field | Value |
|---|---|
| File | `jaxe-amd-v2026.12.03.1.zip` |
| Size | 61,295,057 bytes |
| SHA-256 | `7ad9a0b3289ef9cb31a3d2046e329272b3ee6708798a467f1fa1651d41d5afa1` |
| Entries | 12 files, no directories |
| Uncompressed | 105,547,087 bytes (100.7 MiB) |
| Version | `v2026.12.03.1` (`version.txt`) |

| File | Bytes | SHA-256 |
|---|---|---|
| `D3D12/D3D12Core.dll` | 4,874,024 | `70a6d47d335b4a15180544c01a35b84474522a369dc582d85fe057313a3aeaa0` |
| `fidelityfx/AMD-FidelityFX-SDK-LICENSE.md` | 65,770 | `32357259b965d6a8001e9e508ba60eda6034027c5923a7d226ffbaff813c2bfb` |
| `fidelityfx/amd_fidelityfx_framegeneration_dx12.dll` | 29,679,376 | `e6843252f58b0341a0d80f6a20bc0d840643ee95bc48c22cac08745344577bb6` |
| `fidelityfx/amd_fidelityfx_loader_dx12.dll` | 39,184 | `e2191d3c0828be45eb8affd4e3ec0378f2293adc345b772a7170edcf3b021ecb` |
| `fidelityfx/amd_fidelityfx_upscaler_dx12.dll` | 57,664,272 | `aad4fccccb29084a655f9a4f9f613bd22c8c03fb4a0f8840148cc6543b4ccace` |
| `jaxe Launcher.cmd` | 227 | `3ece54b5e9c069e027d60c3365bc35c2c67bb4ba4faf24cf84081b7271583cd5` |
| `jaxe.exe` | 13,144,576 | `ebf23e382d7639075fbf3592fea24cc688b02620ae8e71db28f06bed93fc0345` |
| `jaxe.ps1` | 43,327 | `c39c5587e562f146595f0ada124ffe84eb2d2c51ea37d29ad034022dc6e21720` |
| `LICENSE` | 35,149 | `3972dc9744f6499f0f9b2dbf76696f2ae7ad8af9b23dde66d6af86c9dfb36986` |
| `README.md` | 124 | `c47c66da5052cc427a327482d1e12603c94dc56c5bb73ff817ebba938ecdbddd` |
| `THIRD-PARTY.md` | 1,045 | `5a24917648b58e4735b1e0f4e2bbd4d1c46eaff964ec7636b312f99987dcc093` |
| `version.txt` | 13 | `5900d82c13e5cd8d2e700caa25d5533f1befae6321d00368287240fec0a3c10b` |

**The archive holds no game data.** It is a runtime, a launcher and their
licence texts, and nothing else. That settles the premise the earlier draft of
this task carried, and it means the archive can be hashed, inventoried and
described here without a second red-line gate. It still does not get committed:
the org keeps hashes, and the archive itself stays on the owner's disk.

Layout:

```
jaxe-amd-v2026.12.03.1/
  D3D12/D3D12Core.dll          Microsoft Agility SDK runtime
  fidelityfx/                  AMD FidelityFX loader, upscaler, frame generation
  jaxe Launcher.cmd            double-click entry point
  jaxe.exe                     the compatibility layer itself (Rust)
  jaxe.ps1                     the launcher (PowerShell, 603 lines)
  LICENSE  README.md  THIRD-PARTY.md  version.txt
```

There is nothing to extract twice and nothing to diff against a "vendor build":
the 52 MB delta the plan mentions is the FidelityFX upscaler and frame
generation pair.

---

## 2. Checklist coverage

| Plan row | Answered | Level |
|---|---|---|
| 3.1 Project shape, build system, language | yes, in full | A |
| 3.2 Loader and launcher | yes | A for the process model, B for the injection site |
| 3.3 D3D12.X to PC D3D12 | yes, in full, including the Agility SDK question | A |
| 3.4 RDNA2 to DXIL and the shader pipeline | yes, structurally | A for the caches and the two-phase flow, B for the translation shape |
| 3.5 XMem and address identity | yes | A for the API set, B for the residency policy |
| 3.6 Descriptors and heaps | yes | B |
| 3.7 Command queues and presentation | partly: design read, no numbers | B |
| 3.8 Performance and memory, measured | **no** - needs a run | open |
| 3.9 Red lines | reviewed, one licence carve-out added (section 11) | A |

Seven of nine rows answered, one of them without any measurement. Section 13
lists exactly what a run by the owner would add.

---

## 3. Plan row 3.1 - project shape, build system, language

- **Language: Rust.** The binary carries `rustc` source paths from commit
  `48a229ceaefd4985c50990b14116b6d856af0985`, one `RUST_MIN_STACK` read, the
  standard Rust panic and backtrace machinery, and a Rust `clap`-style
  command-line surface.
- **Workspace layout, from the panic paths the binary keeps:**
  `apps/jaxe/src/shader/scan.rs`, `crates/jaxe-core`,
  `crates/jaxe-gpu/src/{descriptor.rs,descriptor/host.rs,draw.rs,upload.rs,feedback.rs,lightprobe.rs,pipeline/{known.rs,known/writer.rs,library.rs,host.rs,make.rs},host/{card_steps.rs,alloc_cap.rs}}`.
  A diagnosed build root of `C:\jaxe-amd\` is baked into those strings, along
  with a `docs/asset-policy.md` reference. The project is a workspace of a
  front-end plus a core crate plus a GPU crate, and the GPU crate itself is
  split by subsystem exactly along the lines our own E2 to E6 studies are.
- **Named threads** carry names such as `jaxe-lista`, `jaxe-heap-sync`,
  `jaxe-under`, `jaxe-wide`, `jaxe-pipeline-watch`. The thread names alone show
  they separated list translation, heap synchronisation, submission and pipeline
  watching into independent loops.
- **Build artefacts:** a CodeView entry naming `jaxe.pdb`, plus PE debug records
  of type 12 and 13 (a feature marker and a PDB hash record).
- **No resource directory at all**: no embedded manifest, no version resource,
  no icon. The version is a side file. DPI awareness is set at runtime.
- **Sections:** `.text` 8.9 MiB (entropy 6.36), `.data` 6.7 MiB virtual with
  1.4 MiB of raw bytes (entropy 0.09), `.pdata`, `.reloc`. It is a plain,
  unpacked Rust binary. There is no packer, no protector and no anti-debug
  beyond an `IsDebuggerPresent` import.
- **Command-line surface, from the usage strings:** `run`, `execute`, `shaders`,
  `warm`, `translate`, `validate`, `disasm`, `shader-info`, `census`, `inspect`,
  `lib`, `imports`, `exports`, `paths`, plus flags for `strict`, `jobs`,
  `limit`, `again`, `used`, `import`, `verbose`, `output`. Two facts matter
  to us: the runtime is also its own analyst tool, and `shaders`/`warm` are
  first-class verbs rather than background work.
- **Licence: GPL-3.0**, and `README.md` states the full source is the matching
  tag in their repository. That repository is gone (section 11), so the source
  offer their own release makes cannot currently be met. It does not affect our
  right to read this binary as a reference, but it does mean we must not plan
  on obtaining their source.
- **Upstream status re-checked this session:** the project account and
  repository named inside their own launcher both return HTTP 404 from the
  GitHub API as of 2026-12-04T22:22Z. Plan section 1's level A row is confirmed
  and the URL the earlier draft was missing is now recoverable from their own
  files rather than from memory.

---

## 4. Plan row 3.2 - loader and launcher, and who owns the process

**The launcher.** `jaxe.ps1` is a settings-and-diagnostics front-end, not a
trampoline. What it does, in order: enumerate the adapter through WMI and read
the real VRAM size from the display driver's registry key; classify the adapter
into a GPU generation; derive a settings tier from VRAM, system RAM and thread
count; write every setting into the child's environment; optionally run the
precompile pass; then start `jaxe.exe` with the title's path and a profile name.
It writes three artefacts per run: `logs\run-<stamp>.log`, `logs\frames-<stamp>.csv`
and `logs\settings-<stamp>.txt`. It also has a shader-cache reset that moves the
cache aside instead of deleting it, and its update check calls the GitHub
releases API, which now 404s.

Two things here are worth copying at the level of idea and nothing else:

- **The settings snapshot.** Every run drops a text file with the full hardware
  line, the derived profile, and every knob in force. Our M1 harness writes no
  such thing, and the plan's section 2 measurement frame is exactly a settings
  snapshot plus numbers.
- **A cache reset that is a move, not a delete.** A/B-ing a cold against a warm
  run then costs one rename.

**The process model.** `jaxe.exe` is a GUI-subsystem x64 host executable, and it
is not a proxy DLL. It exports two symbols and both are Agility SDK constants
(section 5). Nothing in the archive is named `d3d12.dll` or `dxgi.dll`, so no
import-order hijack is in play either.

What the import table shows about how it takes the title:

| Import | What it implies |
|---|---|
| `CreateProcessW` | the title runs as a child process, not as a mapped image in the host |
| `ReadProcessMemory`, `WriteProcessMemory`, `NtWriteVirtualMemory`, `NtQueryVirtualMemory`, `VirtualQueryEx` | the host reads and writes the child's address space directly |
| `CreateToolhelp32Snapshot`, `Thread32First`, `Thread32Next`, `OpenThread` | the host enumerates and reaches into the child's threads |
| `SetThreadSelectedCpuSets`, `SetProcessDefaultCpuSets`, `SetPriorityClass`, `SetThreadPriority` | it pins the child's threads to the fast cores and sets its own priority |
| `PowerSetRequest`, `PowerCreateRequest` | it opts the process out of power throttling while playing |
| `AddVectoredExceptionHandler`, `SetUnhandledExceptionFilter`, `RtlLookupFunctionEntry`, `RtlVirtualUnwind`, `RtlCaptureStackBackTrace` | it brings its own exception handling and unwinder into the child |
| `CreateFileMappingW`, `MapViewOfFile`, `NtCreateNamedPipeFile`, `CreateHardLinkW` | named section and object hand-off between host and child |
| `timeBeginPeriod`, `xinput1_4`, `GetAsyncKeyState`, `DeviceIoControl` | a fixed timer resolution, the gamepad, the keyboard, and a driver control path |

The diagnostic strings agree with that reading: `suspending the title`,
`title suspended`, `title did not finish suspending in time`, and a window
property named for the memory allocation hooks, next to a `xmem allocation
hooks` string. The build therefore starts the title, holds it suspended, patches
its memory, marks it, and then lets it run while the host stays the process that
owns the D3D12 device.

**Level: A for the import set and the strings, B for the injection site.** The
exact patch site is not visible from imports, and it does not need to be: the
answer our N2 needed is a single bit, and it is the same bit we chose. A working
build owns the process, from outside it, without an export-compatible proxy.

---

## 5. Plan row 3.3 - D3D12.X to PC D3D12, and the Agility SDK answer (level A)

**The direct D3D12 surface is three functions.** `jaxe.exe` imports from
`d3d12.dll` exactly `D3D12CreateDevice`, `D3D12GetDebugInterface` and
`D3D12SerializeVersionedRootSignature`; from `dxgi.dll` only
`CreateDXGIFactory2`; from `d3dcompiler_47.dll` only `D3DCompile`. Everything
else in the D3D12 API is reached through the device and queue vtables the host
built itself. That is the same shape our E2 role map, V4 thunk table and N2
process model assume, seen from the other side.

`D3D12GetDebugInterface` being imported matters on its own: the reference build
can turn the D3D12 debug layer on from inside, which is why its own errors read
like debug-layer text.

**The bundled runtime question - closed.** The plan's section 4 flagged "N3 does
not say whether we ship the Agility SDK or use the system runtime" as a gap and
called it cheap to close. It is now closed at level A, from the binary:

| Observation | Value |
|---|---|
| `jaxe.exe` export | `D3D12SDKVersion`, data = 620 |
| `jaxe.exe` export | `D3D12SDKPath`, a pointer to the UTF-8 string `.\D3D12\` |
| `D3D12\D3D12Core.dll` | FileVersion 1.620.2.0, exports `D3D12GetInterface` and `D3D12SDKVersion` |

620 and 1.620.2.0 agree, the folder name matches the exported path, and the
pointer-shaped `D3D12SDKPath` is the documented spelling rather than a mistake.
Microsoft's specification declares the two exports as constant data and shows
`D3D12SDKPath` as an `LPCSTR`/`const char*`, so an export that points at the
string is the intended form; Microsoft's own sample declares
`extern "C" __declspec(dllexport) const char* D3D12SDKPath = u8".\\D3D12\\"`.
Source: <https://github.com/microsoft/DirectX-Specs/blob/master/d3d/D3D12Redistributable.md>.

Two consequences for us:

1. **N3 gets a decision, not a question.** We ship the Agility SDK runtime in a
   `D3D12` folder next to our host executable, export both constants, and the
   inbox `d3d12.dll` loads ours. This is a working build's own answer, and it is
   the pattern the rest of the industry uses.
2. **The foot-gun is worth a startup check.** In Rust the natural spelling of
   these exports produces a pointer, which is correct here, but a mistake in
   either direction fails silently: the loader quietly falls back to the system
   runtime and the only symptom is a missing feature much later. Their binary
   even carries a diagnostic string for exactly that case, naming the system
   runtime instead of the folder beside the executable. Our N3 should log which
   `D3D12Core.dll` was loaded and its version, on every start.

The same three lines answer plan row 3.3's other request. Their export list
contains no console entry point at all, because their interposition is a process
patch and not an export surface. So the "gap list from their export list"
produces zero rows against `docs/re/d3d12-device-vtable.md` - and that is the
finding: a working build does not need to publish a D3D12-shaped export table.
Our V4 proxy keeps it for a different reason (we do not patch), and the plan
should say so instead of expecting a gap list from this row.

---

## 6. Plan row 3.4 - the shader pipeline, and the cache V1 lacks

This is the largest single difference between the reference build and our V1,
and it is not in the translator: it is in what surrounds it.

**What the binary shows about the translation itself.**

- A native RDNA2 instruction decoder is inside `jaxe.exe`, not in a separate
  library: the binary carries the console instruction-family names as one
  contiguous string table - scalar and vector ALU families, memory and buffer
  families, interpolation, export and data-share families - together with
  diagnostics such as `implausible VGPR count`, `unexpected FSSM slot count` and
  `FSSM record out of bounds`. FSSM is the native-program metadata block our
  `docs/re/shaders-rdna2-dxil.md` already describes, so their decoder reads the
  same container we mapped.
- Output is **DXIL**: the binary distinguishes DXIL from DXBC explicitly
  (`not a DXBC container`, `no DXIL part (SM5 or older)`), and root signatures
  are built on the host with `D3D12SerializeVersionedRootSignature`.
- The root-signature model is built from parsed resource metadata, and the
  internal vocabulary is visible: staged resource classes for CBVs, SRVs, UAVs,
  samplers, static samplers and an indexed-view class. That is the same
  decomposition our descriptors study derives from public documentation.
- Only vertex, mesh/amplification, pixel and compute stages are translated.
  Geometry, hull and domain appear in their stage enumeration but the pipeline
  code says plainly that only those four kinds are translated, and a stage that
  cannot be translated drops the pipelines that use it rather than failing the
  frame.

**What surrounds it - the part we should copy as a requirement on ourselves.**

1. **Two separate on-disk caches with different lifetimes.**
   `known-shaders.bin` holds translation results keyed by shader hash;
   `known-pipelines.bin` holds the pipeline descriptions earlier sessions drew
   with; `host-pipelines.bin` is the host's own pipeline library, memory-mapped
   when in use and with its pages explicitly released afterwards. Three
   artefacts, three lifetimes: translation, pipeline shape, driver object.
2. **A translator fingerprint.** Entries are stamped with a translator version
   and re-translated when it moves, and the binary carries a developer note
   aimed at itself about bumping it when the output changes. This is the
   difference between a cache and a liability.
3. **A precompile phase that runs before the game starts**, as a separate
   invocation with a job count, skipping whatever is already done: translate all
   shaders out of the title's shader archive first, then compile every recorded
   pipeline. Later launches skip what is finished in about a second. The
   launcher runs it by default, and can be told not to.
4. **A bad-pipeline list.** Pipelines that crash or hang the driver's compiler
   are written to a file with the current fingerprint and not retried until the
   driver or the translator changes.
5. **Two more diagnostic lists**: pipelines to start early, and pipelines that
   are slow. Both are inputs to a later run.

**Verdict.** The plan's section 4 row said "shader translation with an on-disk
warm cache: V1 compiles, no cache, no precompile step - gap". That gap is now
confirmed from a working build rather than from theory, and it is the most
expensive gap on the list, because it is the difference between a first session
that stutters for minutes and one that does not. It is also cheap for us
relative to its value: a content-addressed translation cache, a version stamp,
and a CI-invocable warm pass are all ordinary work.

---

## 7. Plan row 3.5 - XMem and address identity

**The API set, from the import table.** `jaxe.exe` imports
`VirtualAlloc2`, `MapViewOfFile3` and `UnmapViewOfFile2` - the placeholder-based
family - plus `CreateFileMappingW`, `MapViewOfFile`, `GetWriteWatch` and
`ResetWriteWatch`. That combination is unambiguous: they reserve address space
as placeholders, map views of a section into it at chosen addresses, and track
which pages were written with the write-watch API.

**Backing store.** The launcher's own settings expose a switch, in its own
words, that puts the title's memory behind a file on the SSD on machines under
a RAM threshold and keeps it in physical memory above it; its comment records
why, in a measurement: with the larger memory budget the pages went out to disk
and came back while the world streamed in, producing very long frames while
moving. A section size knob and a "reclaim placed" knob sit next to it. The
binary's own strings talk about sections, placed shapes, fillers and reclaim in
the same breath.

**Residency control.** `K32EmptyWorkingSet`, `K32QueryWorkingSetEx`,
`SetProcessInformation`, `GetPhysicallyInstalledSystemMemory` and a residency
priority knob are all present, alongside knobs for a simulated VRAM and RAM size
- that is, they can make the runtime believe it is on a smaller machine, which
is how they developed the 8 GB / 16 GB profile.

**Verdict: corroboration, with one amendment to V2.** The plan says "large, flat
memory footprint backed by the pagefile: V2 proposal A does exactly this -
covered; their numbers are corroboration". Their choice is narrower and
better than the plan's wording: the store is a **section backed by a file the
tool owns**, not the system pagefile, and page writes are tracked rather than
inferred. A file-backed section gives us three things a pagefile does not: the
disk backing can be placed and sized, it can be trimmed or moved without a
reboot-level policy, and it is not shared with everything else on the machine.
`docs/re/xmem-memoria-fisica.md` and the V2 proposal should be amended to name
sections plus write-watch as the mechanism, and to keep the pagefile only as the
last resort when no section can be created.

---

## 8. Plan row 3.6 - descriptors and heaps

Source layout names are visible (`descriptor.rs`, `descriptor/host.rs`), a
dedicated thread is named for heap synchronisation, and the diagnostics describe
the strategy in sentences:

- descriptor records belonging to the title are **patched**, and a journal
  records what was ported;
- views are made **in place** when there is no heap to make them in;
- **tables are given back** and rebuilt from a pool, and a list that runs again
  after its tables were given back is a named event;
- a **mirror dedupe** knob exists, and so do a view cache, a view limit and a
  sampler order;
- a shader reading a root argument the title never set is a named condition, and
  a table outside the bound heaps is another;
- one whole-shader rewrite category is named for descriptor record stores.

**Verdict.** Of the three strategies in `docs/re/descriptors-heaps.md` section
4.3, this is the second one: shadow memory plus bind-time translation, with a
deduplicating cache in front and recycled tables behind. It is not VA identity
for descriptors and not a single real heap with a mirror. That does not change
our decision, and it is worth one line in V3: a working build takes the same
route, so strategy 2 is not a fallback, it is the realistic default.

---

## 9. Plan row 3.7 - command queues and presentation

**Lists.** Translation is threaded separately from submission, with distinct
worker pools for two phases the binary names itself, and a knob for how many
frames may be in flight. Allocators are pooled and capped. Lists that go unused
are trimmed after an idle period, and the binary carries the measured note that
a very small pool made the tool recreate half a thousand list objects per frame
at a visible cost - which is the same conclusion our V4 instrumentation should
reach by measurement rather than by quote.

**Presentation.** The frame interval is set explicitly in milliseconds with a
documented accepted range and a "keep the title's interval" fallback; vsync and
tearing are separate switches; frame generation, the upscaler and the anti-lag
interface are separate switches, and anti-lag is refused while frame generation
is on, for the reason the driver needs to be told which frames it generated.

Two sentences in the binary are directly useful to E3 and V4:

- `a queue still stood at a wait at a present: it was not met` - this is the
  exact failure our V4 frame-token correlation has to detect and log, in the
  same place, with the same words. It confirms that the present-time wait is
  where a mistranslated signal surfaces first.
- `FidelityFX frame generation: no proxy swap chain; presenting without it` -
  a working build **does not** inject a second swap chain to run frame
  generation. It drives FidelityFX against the swap chain it owns and degrades
  to plain presentation when the provider cannot be built. That is a cheaper
  shape than the one our E3 study lists as an option, and it belongs in E3 as
  the observed alternative.

**Not answered:** present mode, sync interval, presented-versus-rendered frame
counts, and queue count. Those need a run and PresentMon.

---

## 10. Plan row 3.8 - measurements

**Not taken.** This analysis was read-only: no title was launched, nothing was
measured, and no number in this file is an fps figure. The measurement sheet in
the task file is empty and stays empty until the owner runs the build.

The build makes that cheap, because it instruments itself:

| Output | What it gives |
|---|---|
| `logs\frames-<stamp>.csv` | frame times per frame, written by the runtime on request - rendered fps and 1% low without PresentMon |
| `logs\run-<stamp>.log` | its own subsystem log, with per-subsystem verbosity |
| `logs\settings-<stamp>.txt` | the complete settings frame for that run, hardware line included |
| an in-game panel | a live overlay of the same numbers |

PresentMon is still needed for what the tool cannot see about itself: present
mode, sync interval, tearing, and presented versus rendered frames.

---

## 11. Red lines and the licence check (input for ADR 0002)

The plan's section 5 lists "ADR 0002: how a third-party build is read" as a
follow-up. This analysis produces three concrete rules for it, one of which the
plan does not yet have.

1. **A GPL-3.0 binary whose source offer cannot be met can still be read.** The
   release's own `README.md` offers the corresponding source as a tag in their
   repository, and that repository returns 404. Reading the binary is not
   affected; relying on their source is, and we do not. Rule: record the
   licence and whether the source offer is reachable, at the time of reading.
2. **The FidelityFX binaries are a carve-out.** The licence shipped inside the
   archive says, in terms, that reverse engineering, decompilation and
   disassembly of that software are not permitted. So the three
   `amd_fidelityfx_*.dll` files are metadata-only for us: file hash, PE version
   resource, and the five documented entry points that the public FidelityFX SDK
   already declares. Nothing else, and no disassembly. This carve-out is
   missing from the plan and would have been easy to breach by accident.
3. **The Agility SDK runtime is redistributable but not analysable for
   derivation.** `D3D12Core.dll` is Microsoft's, shipped unmodified, and its
   version is a fact we may record. We derive nothing from it.

Practically, the analysis targets are `jaxe.exe` and `jaxe.ps1`, both GPL-3.0,
and both read as observers.

---

## 12. Gap list against our role maps

| Observation in the reference build | Our state | Verdict | Lands in |
|---|---|---|---|
| Agility SDK shipped beside the host, both constants exported, version 620 | N3 silent on Agility SDK versus system runtime | **gap closed**; a decision now, not a question | N3, and an ADR if we pin a version |
| A silent fallback to the system runtime when the exports are wrong | nothing | **new gap**: start-time check and log line | N3 |
| Direct D3D12 surface of three functions, everything else by vtable | E2 role map, V4 thunk table | covered; corroborated from the other side | E2, V4 |
| No D3D12-shaped exports at all: interposition by patching | V4 proxy publishes an export table | covered, but the plan should stop expecting a gap list from their exports | V4, plan row 3.3 |
| Host process owns the title, no proxy DLL, no import-order hijack | N2 owns the process, V4 has the thunk table | covered; corroborated | N2, V4 |
| Content-addressed translation cache with a translator fingerprint | V1 compiles, no cache, no fingerprint | **gap** | V1 follow-up |
| Separate pipeline book and host pipeline library, mapped and releasable | nothing | **gap, second half** | V1 follow-up, M1 |
| Precompile phase as a CLI verb, run before the game starts, skipping done work | nothing | **gap** | V1 follow-up, M1 |
| Bad-pipeline, early-pipeline and slow-pipeline lists | nothing | **gap, cheap** | V1 follow-up |
| Section-backed memory with write-watch page tracking | V2 proposal A uses the pagefile | covered in shape; **amend the mechanism** | V2, `xmem-memoria-fisica.md` |
| Simulated VRAM/RAM size for developing a low-end profile | nothing | **gap, cheap** | M1 |
| Shadow memory plus bind-time descriptor translation, deduplicated, recycled tables | V3 strategy 2 | covered | V3 |
| Frame interval set explicitly, tearing and vsync separate, anti-lag refused with frame generation | E3, V4 | covered | E3, V4 |
| Frame generation with no proxy swap chain | E3 lists a second swap chain as an option | covered; **E3 should record the cheaper shape** | E3 |
| "A queue still stood at a wait at a present: it was not met" as a first-class log event | V4 correlates the frame token | covered; **adopt the check** | V4 |
| Per-run settings snapshot plus a frame-time CSV | M1 measures frame time, nothing else | **gap in M1's output contract** | M1 |

No technique listed here requires changing a decision we have already taken.
Two items need scope work (the V1 cache/ precompile follow-up, and the M1 output
contract), one needs a wording change (V2's backing store), and one is a
decision N3 can now close outright.

---

## 13. What still needs the owner, and why

Everything below needs the archive on a Windows machine with an AMD RDNA GPU.
The first two need nothing else; the rest need a run.

| # | Work | How | What to record |
|---|---|---|---|
| 1 | Red-line review of this file and the task file | read, no archive needed | approval in the PR |
| 2 | ~~`dumpbin /exports` and `/imports`~~ | **already done here** (sections 5 and 7) | nothing - this step is retired |
| 3 | Three runs: cold, warm, ten minutes | the launcher, with its logging on | the task file's measurement sheet, one column per run |
| 4 | Cache directory after the first run | list `cache\` and `data\` beside the executable | file names, sizes, entry counts, first bytes - not contents |
| 5 | Present mode and sync from outside | PresentMon on the host process | present mode, sync interval, tearing, presented frames per rendered frame |
| 6 | Peak RSS, peak commit, hard faults | Task Manager or VMMap during run 3 | three numbers per run |
| 7 | Their log, read for the memory and heap strategy | the run log at its highest verbosity | whether commit tracks the footprint from frame one or grows with streaming |
| 8 | Confirm which `D3D12Core.dll` was loaded | their log, or a module list | the version actually in the process |

Items 3 to 7 fill plan rows 3.8, 3.5 and 3.6 with numbers and move this finding
from level B to level A. Item 8 is the one check that turns section 5's
"documented shape" into "and it actually ran".

Row 2 is genuinely retired: the largest part of plan rows 3.1 and 3.3 is now
answered from the archive on any machine, so the owner's remaining work is
measurement, not inventory.

---

## 14. What would raise the level

- Three runs with the measurement sheet filled: rows 3.5, 3.7 and 3.8 move from
  B and open to A, and the finding becomes the level A artefact the task's
  acceptance criteria ask for.
- A module list from a running process confirming `D3D12Core.dll` 1.620.2.0 was
  the one loaded: section 5 moves from A-observed to A-exercised.
- A cache directory listing from the owner: section 6 gains entry counts and
  blob magic bytes, which is the difference between "a cache exists" and "a
  cache of this shape exists".
