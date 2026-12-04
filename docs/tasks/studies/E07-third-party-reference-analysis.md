---
id: E7
title: Third-party reference analysis of a working compatibility build #41
track: study
stage: 1
status: open
issue: 41
blocked_by: [E2, E3, E4, E5, E6]
requires_gates: []
feeds_gates: []
repo: blackwall-private
files: [docs/re/reference-build-jaxe-amd.md]
profile: [RE, GPU, measurement]
adrs: []
---

# E7 - Third-party reference analysis of a working compatibility build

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

| Work | Needs the archive | Who |
|---|---|---|
| Hash, inventory, folder shape, licence and notice files | yes | human holding the archive |
| `dumpbin /exports` and `/imports` on their host and proxy binaries | yes | human holding the archive |
| Shader cache inspection (directory, entry count, magic bytes, DXBC vs DXIL) | yes | human holding the archive |
| PresentMon, RSS, commit and hard-fault capture across three runs | yes | human holding the archive |
| Reading logs for memory, heap and descriptor strategy | yes | human holding the archive |
| Red-line review of the draft finding before it lands | no | second maintainer |
| Scope, protocol, sheet, gate runs, and the PR that lands the finding | no | anyone with the repo |
| Public-source facts and evidence levels for plan section 1 | no | anyone with the repo |
| Gap list against our role maps, once the raw numbers exist | no | anyone with the repo |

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
3. **Tool readiness on a Windows analysis host.** `dumpbin` is available from
   the installed Visual Studio Build Tools, and `certutil` covers hashing, so
   plan rows 3.1 and 3.3 need no installation. `PresentMon` and VMMap are not
   installed and must be fetched before the measurement runs in plan
   section 3.8, otherwise that row produces no numbers. A command-line
   extractor is also absent, so inventory work needs Explorer, PowerShell
   `Expand-Archive`, or an installed archiver.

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
| Host or proxy process that owns the title | N2 owns the process, V4 has the thunk table | covered | N2, V4 |
| Console entry points as exports | E2 role map, V4 proxy | covered; the export list can only produce a gap list | E2, N3 |
| Bundled D3D12 runtime | N3 silent on Agility SDK versus system runtime | gap, cheap, and now specified without the archive | N3, ADR if we ship |
| Shader translation with an on-disk warm cache | V1 compiles, no cache, no precompile step | gap | V1 follow-up, M1 metric |
| Reduced internal resolution, FSR, frame generation | M1 has no resolution ladder and no rendered versus presented split | gap in M1 scope | M1 |
| Large flat footprint backed by the pagefile | V2 proposal A does this | covered; their numbers corroborate | V2, N4 |
| Per-vendor branches and presets | N4 per-adapter-class heaps | covered | N4 |

## Acceptance criteria

- [ ] Finding in `docs/re/reference-build-jaxe-amd.md` with an evidence level.
- [ ] Archive SHA-256 and file inventory recorded, hashes only.
- [ ] At least six of the nine checklist rows in plan section 3 answered, with
      the rows that were not answered named and the reason given.
- [ ] Three measurement runs, or an explicit statement of which fields could
      not be measured.
- [ ] Gap list against the five role maps.
- [ ] Red-line review by a second maintainer recorded in the PR.
- [ ] `pwsh tools/check-gates.ps1` green for the head commit.

## Outcome

(filled by the PR that closes the task: what was proven, with numbers, and the
next step.)
