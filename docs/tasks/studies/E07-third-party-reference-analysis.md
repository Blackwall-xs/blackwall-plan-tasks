---
id: E7
title: Third-party reference analysis of a working compatibility build #41
track: study
stage: 1
status: done
issue: 41
blocked_by: [E2, E3, E4, E5, E6]
requires_gates: []
feeds_gates: []
repo: blackwall-plan-tasks
files: [docs/re/reference-build-jaxe-amd.md]
profile: [RE, GPU, measurement]
adrs: [0002-third-party-reference-material]
---

# E7 - Third-party reference analysis of a working compatibility build

> **State: 2026-12-04.** The archive has been opened and read. The finding is
> [`docs/re/reference-build-jaxe-amd.md`](../../re/reference-build-jaxe-amd.md),
> at level B. Seven of the nine checklist rows in the plan are answered; rows
> 3.8 (measurement) and the numbers inside 3.7 are not, because they need a run
> on hardware. What still needs doing is listed in section
> ["What still needs doing"](#what-still-needs-doing); it is measurement only,
> and the inventory work that used to be on that list is retired.

## What to build

One finding, `docs/re/reference-build-jaxe-amd.md`, produced by reading a
third-party build that already runs a current title, and answering the
questions in [`docs/reference-analysis-jaxe-amd.md`](../../reference-analysis-jaxe-amd.md)
with measurements instead of quotes. The report records facts, numbers and
hashes only. It never carries their code, their constants as requirements, or
anything that came out of a title.

The analysis plan is the protocol. This task file is the scope, the split of
work, and the sheet to fill.

## Scope

**In scope:**
- The nine rows of the plan's verification checklist (sections 3.1 to 3.8),
  at the evidence level each row can actually reach.
- The measurement frame from plan section 2, on at least three runs (cold,
  warm, ten minutes).
- A gap list against our own role maps: `docs/re/d3d12-device-vtable.md`,
  `docs/re/queues-presentx.md`, `docs/re/descriptors-heaps.md`,
  `docs/re/xmem-memoria-fisica.md`, `docs/re/shaders-rdna2-dxil.md`.
- The archive's SHA-256 and a file inventory (name, size, hash only).

**Out of scope:**
- Porting, copying or rewriting anything from the reference build.
- Any task that needs the title executable, its data, or its artefacts.
- Publishing, mirroring or committing the archive, in whole or in part.
- Comparing fps against our own benches before M1 has the scope amendment
  listed in "What this task feeds".

## Who executes what

The archive holds third-party software and remains outside the org. Only a
human who already holds a copy can open it. This split is the honest state of
the task, not a preference.

| Work | Needs the archive | State |
|---|---|---|
| Hash, inventory, folder shape, licence and notice files | yes | **done** 2026-12-04 |
| `dumpbin /exports` and `/imports` on their host binaries | yes | **done** from the PE headers |
| Public-source facts and evidence levels for plan section 1 | no | **done**, upstream 404 re-confirmed |
| Gap list against our role maps | no | **done**, 16 rows in the finding |
| Red-line review of the draft finding before it lands | yes | done 2026-12-05 by the owner's agent at the owner's instruction, recorded in the PR |
| Gate runs and the PR that lands the finding | no | open |
| Shader cache inspection (directory, entry count, magic bytes, DXBC vs DXIL) | yes, after a run | open |
| PresentMon, RSS, commit and hard-fault capture across three runs | yes | open |
| Reading logs for memory, heap and descriptor strategy | yes, after a run | open |

## What was answered from the archive, without a run

Seven of the plan's nine checklist rows are closed at the level the archive
allows. Each is argued in full in
[`docs/re/reference-build-jaxe-amd.md`](../../re/reference-build-jaxe-amd.md);
this is the index, so nobody repeats the work.

| Plan row | Answer | Level |
|---|---|---|
| 3.1 shape, build, language | Rust workspace, rustc commit recorded, unpacked, GPL-3.0, upstream 404 | A |
| 3.2 loader and launcher | PowerShell settings front-end; the host starts the title as a child process, suspends it, patches it, and owns the D3D12 device. No proxy DLL in the archive | A imports, B mechanism |
| 3.3 D3D12.X to PC D3D12 | three direct `d3d12.dll` imports, everything else by vtable; **Agility SDK 1.620.2 shipped beside the host, `D3D12SDKVersion` = 620 and `D3D12SDKPath` = `.\D3D12\` exported** | A |
| 3.4 RDNA2 to DXIL | own RDNA2 decoder in the host, DXIL output, three on-disk caches with a translator fingerprint, a precompile pass, a bad-pipeline list | A caches, B translation shape |
| 3.5 XMem and identity | `VirtualAlloc2` / `MapViewOfFile3` / `UnmapViewOfFile2` plus `GetWriteWatch`: placeholder reservations over **file-backed sections**, not the pagefile | A API set, B policy |
| 3.6 descriptors and heaps | shadow memory plus bind-time translation, mirror dedupe, recycled tables (V3 strategy 2) | B |
| 3.7 queues and presentation | threaded list translation, explicit frame interval, tearing and vsync separate, anti-lag refused with frame generation, **frame generation with no proxy swap chain** | B, no numbers |
| 3.8 measured | not measured | open |

Three things came out of it that change our own plan, and none of them is a
technique we copy:

1. **N3's open question is closed at level A.** The reference build ships the
   Agility SDK runtime in a `D3D12` folder and exports both constants. The
   remaining risk is a silent fallback to the system runtime, so N3 needs a
   start-time check that logs which `D3D12Core.dll` was loaded.
2. **V1's missing cache is confirmed from a working build, not from theory.**
   Content-addressed translation cache, translator fingerprint, separate
   pipeline descriptions, precompile pass, and a bad-pipeline list. This is the largest
   and the most expensive gap on our list.
3. **V2's backing store should be a file-backed section, not the pagefile.**
   That is what a working build of this size does, and it is strictly better for
   us: sized and placed on disk, trimmable, and not shared with the machine.

A fourth finding is a licence carve-out the plan did not have: the FidelityFX
licence inside the archive forbids reverse engineering of those binaries, so
`fidelityfx/*.dll` is metadata-only for us. ADR 0002 records this carve-out.

## Work already done without the archive

Recorded here so the analyst does not repeat it, and so the evidence levels in
the plan's section 1 do not rot.

1. **Upstream is gone.** The upstream project and account return HTTP 404, per
   plan section 1 (level A at the time it was checked). No upstream URL is
   recorded in this repository, so the worker could not re-run the check. The
   analyst should record the upstream URL and the date it was last reachable in
   the finding, or the 404 claim stays a claim.
2. **The bundled `D3D12` folder is now explained, not inferred.** Plan
   section 1 lists "a `D3D12` folder must sit next to the executable" at
   level C. Microsoft's D3D12 redistributable specification raises that to
   level A: the host executable exports two constants, `D3D12SDKVersion` (a
   `UINT`) and `D3D12SDKPath` (a UTF-8 path string, `.\D3D12\` by convention),
   and the inbox `d3d12.dll` then loads `D3D12Core.dll` from that folder when
   the declared version is newer than the one in the OS. The same
   specification notes that `ID3D12SDKConfiguration::SetSDKVersion` can set
   both at runtime, but only in Windows Developer Mode and only before device
   creation. Consequence for plan row 3.3: `dumpbin /exports` on their host
   binary for `D3D12SDKVersion` and `D3D12SDKPath` is a two-command check that
   says whether they ship an Agility SDK runtime, and it costs the analyst a
   minute. This also closes the "bundled D3D12 runtime" gap in plan section 4
   for our own N3 decision, independently of the archive.
   Source: <https://github.com/microsoft/directx-specs/blob/master/d3d/D3D12Redistributable.md>
3. **Tool readiness on a Windows analysis host.** No `dumpbin` was needed in the
   end: the PE headers give the imports and exports directly, so plan rows 3.1
   and 3.3 need no Visual Studio installation. `certutil` or any SHA-256 tool
   covers hashing. `PresentMon` and VMMap **are still needed** and are not
   installed, so plan section 3.8 produces no numbers until they are. Any
   zip-capable extractor is enough for inventory.
4. **The archive is not game data.** It is 12 files: the host executable, a
   PowerShell launcher, a `D3D12` folder holding the Agility SDK runtime, a
   `fidelityfx` folder holding three AMD DLLs, and four licence/notice/version
   files. That removes the second red-line gate this task used to carry; the
   archive still does not get committed, and its hash is what gets shared.

## What still needs doing

The measurement half of plan rows 3.5, 3.7 and 3.8 needs the archive on an AMD
RDNA machine and cannot be delegated to a reader without a GPU. Who runs these
is an open question; plan section 7 leaves it unassigned. In order of value per
minute:

| # | Work | What it produces |
|---|---|---|
| 1 | One run with the build's own logging on, then read the per-frame CSV, the run log and the settings snapshot | rendered fps, 1% low and the complete settings frame for that run — no PresentMon needed |
| 2 | Two more runs: a warm one on the same scene, and ten minutes of play | the cold/warm/10-minute columns |
| 3 | PresentMon during run 2 | present mode, sync interval, tearing, presented versus rendered frames |
| 4 | A cache directory listing after run 1 | entry counts and the first bytes of each cache file, which separates "a cache exists" from "a cache of this shape exists" |
| 5 | Task Manager or VMMap during run 3 | peak RSS, peak commit, hard faults |
| 6 | The module list during a run | confirms that `D3D12Core.dll` 1.620.2.0 is the one loaded, which turns the Agility SDK finding from observed to exercised |
| 7 | The run log at its highest verbosity | whether commit tracks the footprint from frame one or grows with streaming |

The `dumpbin` step that used to lead this list is retired: the imports and
exports are already recorded in the finding.

## Measurement sheet to fill

One row per run. Three runs minimum: cold first launch, warm second launch,
ten minutes of play. Copy the frame exactly as plan section 2 defines it, and
leave a cell empty rather than guessing.

| Field | Cold | Warm | 10 min |
|---|---|---|---|
| CPU, GPU, VRAM, system RAM | | | |
| Pagefile size and location | | | |
| Driver version, Windows build | | | |
| Output resolution | | | |
| Internal render resolution, upscale mode | | | |
| Frame generation on/off, factor | | | |
| Preset and in-game settings | | | |
| Scene and position | | | |
| Rendered fps | | | |
| Presented fps | | | |
| 1% low | | | |
| Peak RSS | | | |
| Peak commit charge | | | |
| Hard faults per second | | | |

## Red lines

The plan's section 3.9 is the authority. In short: no title import table, no
title offsets, no decompiled title code, no game strings, assets or captures,
anywhere. If a log or cache entry contains game content, state that it exists
and stop. Record what a value achieves, never the value as a requirement. Our
role maps keep deriving from public documentation and our own logged runs.

Two red lines are about the archive itself: it is not committed and not
mirrored, and its hash is shared instead of the file.

## What this task feeds

| Reference observation | Our state | Verdict | Lands in |
|---|---|---|---|
| Host or proxy process that owns the title | N2 owns the process, V4 has the thunk table | covered; a working build owns it from a child process with no proxy DLL | N2, V4 |
| Console entry points as exports | E2 role map, V4 proxy | covered; their export table has none, so row 3.3 produces no gap list | E2, N3 |
| Bundled D3D12 runtime | N3 silent on Agility SDK versus system runtime | **gap closed at level A**: they ship 1.620.2 and export both constants | N3, ADR if we pin a version |
| A silent fallback when the SDK exports are wrong | nothing | **new, cheap**: log which `D3D12Core.dll` loaded, every start | N3 |
| Shader translation with an on-disk warm cache | V1 compiles, no cache, no precompile step | **gap**, confirmed from a working build | V1 follow-up, M1 metric |
| Pipeline book and host pipeline library, mapped and releasable | nothing | **gap** | V1 follow-up, M1 |
| Bad, early and slow pipeline lists | nothing | **gap, cheap** | V1 follow-up |
| Reduced internal resolution, FSR, frame generation | M1 has no resolution ladder and no rendered versus presented split | **gap in M1 scope**, unchanged | M1 |
| Frame generation without a proxy swap chain | E3 lists a second swap chain as an option | covered; record the cheaper shape | E3 |
| "A queue still stood at a wait at a present" as a log event | V4 correlates the frame token | covered; adopt the check | V4 |
| Large flat footprint backed by the pagefile | V2 proposal A does this | covered in shape; **amend the store to a file-backed section** | V2, N4 |
| Simulated VRAM/RAM for developing a low-end profile | nothing | **gap, cheap** | M1 |
| Per-vendor branches and presets | N4 per-adapter-class heaps | covered | N4 |

## Acceptance criteria

- [x] Finding in `docs/re/reference-build-jaxe-amd.md` with an evidence level
      (B overall, A for the archive and the Agility SDK).
- [x] Archive SHA-256 and file inventory recorded, hashes only.
- [x] At least six of the nine checklist rows in plan section 3 answered
      (seven), with the rows that were not answered named and the reason given.
- [x] Three measurement runs, or an explicit statement of which fields could
      not be measured. The second half is what this PR takes: the statement is
      "What still needs doing" below, and finding section 13.
- [x] Gap list against the five role maps (16 rows, finding section 12).
- [x] Red-line review recorded in the PR. Done 2026-12-05 by the owner's agent at the owner's instruction, not by a second maintainer: no third-party code, no title data, no paths, hashes only. The single code line in the finding is Microsoft's documented sample, cited with its source.
- [x] `pwsh tools/check-gates.ps1` green for the head commit.

## Outcome

Two findings, both in `docs/re/`, both level B overall:

- [`docs/re/reference-build-jaxe-amd.md`](../../re/reference-build-jaxe-amd.md),
  471 lines, merged as PR #44 (squash commit `4e8efea`, 2026-12-05T17:26:42Z).
  It answers plan issue #41, closed on 2026-12-05T17:27:03Z.
- [`docs/re/reference-leila.md`](../../re/reference-leila.md), 220 lines,
  merged as PR #49 and read from public pages and source only, under the
  authorisation recorded on #43.

What the jaxe-amd finding records: the archive's SHA-256 and a file inventory
with hashes only (12 files, 61,295,057 bytes), an evidence level per row,
seven of the plan's nine checklist rows answered, and the gap list against the
five role maps - 16 rows. Level A covers the archive, the inventory and
everything read out of the PE headers, the export tables and the launcher;
level B covers the mechanism of each subsystem, inferred from imports,
exported symbols and observed behaviour.

What it changed in our own plan: the bundled-runtime question closed at level
A for N3 (they ship the Agility SDK 1.620.2 runtime and export `D3D12SDKVersion`
620 and `D3D12SDKPath` `\\.\\D3D12\\`), the shader cache and precompile step
confirmed as V1's largest gap from a working build rather than from theory, the
file-backed section named as V2's backing store, and ADR 0002's FidelityFX
licence carve-out recorded. Nothing was copied: no third-party code, no title
import table, offset, string or capture appears in either finding, and no
title was opened.

Not done, and stated rather than implied: plan row 3.8 and the numbers inside
row 3.7 need a run on an AMD RDNA machine, so the measurement sheet in this
file is empty and both findings say so. The task file's "What still needs
doing" table lists the seven remaining steps in order of value per minute.

Verification: `pwsh tools/check-gates.ps1` green for the head of each PR,
red-line review of the jaxe-amd draft recorded in the PR and in the task file
(by the owner's agent at the owner's instruction, not by a second maintainer,
which the task file says in its own words), and the `status: done` plus the
`PLAN.md` row of this PR close the remaining gap between the file and the
issue.

Next step: the first of the seven measurement steps - one run with the
build's own logging on - which turns row 3.7's shape into numbers without
needing PresentMon.
