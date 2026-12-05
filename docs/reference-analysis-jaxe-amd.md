# Reference analysis plan: a third-party Xbox Series compatibility layer

Plan for reading the `jaxe-amd` build as a **reference only**. It answers the
questions in issue #40 without touching game data and without copying code.

The analyst must already hold the zip. This repository never holds it, and no
game data, title import table, offset or capture from any title enters this
analysis.

## 1. What is known before opening the zip

Public sources only, with an evidence level (see [`re/README.md`](re/README.md)).

| Fact | Level | Source |
|---|---|---|
| The build is a "Xbox Series compatibility layer for Windows PCs": unzip, run a launcher, pick your own game folder | B | release notes of the upstream project, mirrored by two third-party trackers |
| The AMD build targets RX 6000 and newer, with FSR, frame generation and Anti-Lag 2 | B | same release notes |
| An 8 GB VRAM / 16 GB RAM "Performance mode" profile targets a steady 30 fps, and renders the Series S profile from 540p upscaled | B | same release notes |
| A `D3D12` folder must sit next to the executable (bundled runtime) | C | one public third-party post |
| Upstream project and account return HTTP 404 as of 2026-12-04 21:22 UTC | A | GitHub API, checked in this session |
| The owner's report: 30+ fps on 18-24 GB of RAM | C | Discord, issue #40 |

Two consequences before any measurement:

1. **The zip may be the last copy.** Record its SHA-256 and a file inventory
   (name, size, hash) in the analysis report. Do not commit the zip or its
   contents; the report carries hashes only.
2. **Every number must carry a measurement frame** (section 2). The owner's
   30+ fps and the public 15.5 fps median from another test pool disagree
   only because their frames differ.

## 2. Measurement frame (record with every number)

| Field | Why |
|---|---|
| CPU, GPU, VRAM, system RAM, pagefile size and location | the 18-24 GB claim is meaningless without the pagefile |
| Driver version, Windows build | AMD driver branches differ |
| Output resolution, internal render resolution, upscale mode | 540p upscaled to 1440p is not 1440p |
| Frame generation on or off, factor | generated frames do not raise rendered fps |
| Preset/profile selected, in-game settings | their "Performance mode" is a fixed preset |
| Scene and position, cold or warm shader cache | their own notes show a 10 s to 1 s gap on first appearance |
| Rendered fps, presented fps, 1% low | three numbers, not one |
| Peak RSS, peak commit charge, hard faults per second | the memory question, measured not quoted |

Tools a human can run without touching game data: `PresentMon` (present mode,
sync interval, ms between presents), Task Manager or VMMap (RSS and commit),
their own log files, and `dumpbin` on **their** binaries.

## 3. Verification checklist

For each row: what to open, what to record, and the question it answers for
us. Record facts and numbers, never their code.

### 3.1 Project shape, build system, language

- Full file inventory with sizes and hashes; folder depth; total size.
- Diff the AMD zip against the vendor build from the same release (about
  52 MB larger): which files make the difference.
- Which files are source, config, data, or binaries; any `.pdb`, `.map`,
  CMake, `.sln`, `package.json`, `Cargo.toml`.
- Licence files and third-party notices inside the zip.
- Expected level: A for the inventory, C for any inference about how it is
  built.

### 3.2 Loader and launcher

- What the launcher starts: the title executable directly, or a host process
  that maps it.
- Injection method: side-by-side proxy DLLs the title imports, an own
  `d3d12.dll` / `dxgi.dll` ahead of the system copy, or a debugger-style
  attach.
- Environment variables, working directory, and privilege level it needs.
- Question for us: N2 (PE loader and import routing) assumes we own the
  process. Record whether a reference build also owns it.

### 3.3 D3D12.X to PC D3D12

- `dumpbin /exports` on **their** proxy or host binaries: the console entry
  points they implement (device creation, `ExecuteCommandLists`, `PresentX`
  family, allocation calls).
- `dumpbin /imports` on the same binaries: do they link `d3d12.dll`,
  `dxgi.dll`, `dxil.dll`, `d3dcompiler`, or ship an Agility SDK
  `D3D12Core.dll` next to the exe.
- Presence of a debug-layer switch, and any D3D12 debug log they can emit.
- Question for us: a gap list against the role map in
  [`re/d3d12-device-vtable.md`](re/d3d12-device-vtable.md) and
  [`re/queues-presentx.md`](re/queues-presentx.md). A call they implement and
  we have not listed is the only thing this section can add.

### 3.4 RDNA2 to DXIL and the shader pipeline

- Is DXC, FXC, `dxilconv` or any compiler DLL shipped? Which version strings.
- Is there an on-disk shader cache (directory, entry count, entry sizes, size
  on disk, first magic bytes)? Are blobs DXBC or DXIL.
- Does the first run take minutes and later runs seconds on the same scene
  (their notes say "long the first time, seconds after")?
- Whether shaders are translated on demand or precompiled at launch.
- Question for us: V1 translates at runtime with no cache. A warm cache is a
  plausible reason their build is playable and ours would not be.

### 3.5 XMem and address identity

- Log lines, config keys or DLL names mentioning memory, pages, reservations
  or clusters.
- Peak commit charge against the title's console memory budget: does commit
  track the full footprint from the first frame (identity mapping backed by
  the pagefile) or grow with streaming?
- Pagefile requirement: size, and whether the tool refuses to start with a
  small one. Hard-fault rate while playing.
- Question for us: V2 chose identity game VA = host VA with a pagefile-backed
  page store. A reference build that demands a large pagefile and holds a
  flat commit is independent support for that choice.

### 3.6 Descriptors and heaps

- Strings in their binaries and logs about descriptor heaps, increments,
  mirrors or bind-time rewriting.
- Whether a shader-visible heap size is exposed as a setting, and its values.
- Any debug-layer error text they surface (it names the failing strategy).
- Question for us: the three strategies in V3 (real heap plus mirror, shadow
  memory plus bind-time translation, VA identity). Identify which one they
  run, as a data point, not as a design we copy.

### 3.7 Command queues and presentation

- Present mode from `PresentMon`: flip model or blit, sync interval, tear
  support, number of presented frames per rendered frame.
- Present queue count, frame latency setting, whether frame generation uses a
  second swap chain or an injected module (for AMD, an FSR or Anti-Lag
  module).
- Any ETL or CSV diagnostics the tool can produce.
- Question for us: E3 and V4 assume plane 0 into a flip model swap chain with
  the frame token correlated across present, signal and wait. Check whether a
  working build needed anything beyond that shape.

### 3.8 Performance and memory, measured

Fill the measurement frame from section 2 for at least three runs: first
launch (cold), second launch (warm), and ten minutes of play. Report rendered
fps, presented fps, 1% low, peak RSS, peak commit, and hard faults.

### 3.9 Red lines for the analyst

- No title import table, no title offsets, no decompiled title code, no game
  strings, assets or captures, in the report or anywhere else.
- If a log or cache entry contains game content, do not quote it; state that
  it exists and stop.
- Do not copy their config values or constants into our code or task files.
  Record what a value achieves, never the value as a requirement.
- Read their binaries as an observer. Our role map keeps deriving from public
  documentation and our own logged runs.

## 4. What could apply to Blackwall

Screened against the stage-2 proofs of concept (V1 to V4) and the stage-3
tasks (N1 to N4). "Covered" means our plan already answers it; "gap" means
nothing in the plan does.

| Reference technique | Our state | Verdict | Lands in |
|---|---|---|---|
| Proxy DLL or host process that owns the title | N2 owns the process, V4 has the thunk table | covered | N2, V4 |
| Console D3D12.X entry points implemented as exports | E2 role map, V4 proxy | covered; their export list can only produce a gap list | E2, N3 |
| Bundled D3D12 runtime (`D3D12Core.dll`) | N3 does not say whether we ship the Agility SDK or use the system runtime | **gap, and a cheap one to close** | N3, ADR if we ship |
| Shader translation with an on-disk warm cache | V1 compiles, no cache, no precompile step | **gap** | V1 follow-up, M1 metric |
| Reduced internal resolution plus FSR plus frame generation | M1 measures frame time, page-op cost, bytes copied; no resolution ladder, no rendered versus presented split | **gap in M1 scope** | M1 |
| Large, flat memory footprint backed by the pagefile | V2 proposal A does exactly this | covered; their numbers are corroboration | V2, N4 |
| Per-vendor branches and presets | N4 per-adapter-class heaps | covered | N4 |
| Preset chosen from RAM and VRAM heuristics | nothing | low value | none |

No technique in the table requires changing a decision. Three items need
scope work, listed in section 5.

## 5. Follow-ups to create

| # | What | Class | Why now | Owner |
|---|---|---|---|---|
| 1 | Task file `E7` in the studies track, `docs/tasks/studies/E07-third-party-reference-analysis.md`, plus its row in `PLAN.md` section 8, with issue #40 as the live state | A | the checklist in section 3 needs a closed scope and an owner | the maintainer who holds the zip |
| 2 | Scope amendment to `M1`: rendered versus presented fps, resolution ladder, peak RSS and peak commit, cold and warm cache as separate runs | A | without it no third-party fps claim can be compared to ours | bench profile |
| 3 | `ADR 0002`: how a third-party build is read. Hashes only, no bytes, no code, no title data, evidence levels, licence check before any derivation | A | the org has a licence rule but no reading rule | owner or documentation maintainer |

Explicitly **not** recommended: a task to "port" anything from the reference
build, and any task that needs the title. The zip is one data point on a
question our own measurements answer.

## 6. Who does what

- **Analysis:** the maintainer who already holds the zip, offline, on a
  machine that is not a build host. The report is a `docs/re/` finding at
  level A or B depending on how many rows in section 3 were measured rather
  than inferred.
- **Review:** another maintainer, checking the red lines in section 3.9 and
  that no personal path, hash of a title file or game content slipped in.
- **Landing:** one class A PR with the finding, this plan linked from it, and
  the `PLAN.md` row. Gates G1 to G3 run as usual.
- **The zip stays outside the org.** Share its SHA-256, not the file.

## 7. Open questions for the owner

1. Which maintainer runs the analysis, and on which machine?
2. Is the archived zip allowed to be kept as a private copy for a second
   reading, given upstream is gone?
3. Should ADR 0002 (follow-up 3) land before or after the analysis report?
