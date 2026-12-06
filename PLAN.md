# PLAN - Blackwall

The living spec. Every stage, gate and task of the project is either here or
linked from here. If a decision changes a goal, a gate or the order, this
file changes in the same PR.

## 1. Goal

An experimental title runner for Xbox Series X|S (GDK) games on Windows x64,
built clean-room by the Blackwall-6 team. The runner maps a title's own x64
code onto the host CPU, replaces the console libraries Windows does not
have, and translates the title's graphics calls (D3D12.X to PC D3D12) and
shaders (RDNA2 to DXIL) without emulating console hardware.

## 2. Non-goals

- No emulation of console CPU or hardware. Blackwall is a title runner, not an
  emulator (ADR 0003).
- No support for obtaining games: the runner takes unpacked titles the user
  already owns.
- No game data in any repository of this org.
- No published build until a title runs end to end: no release, no installer,
  no download (ADR 0003).
- No anonymous access: both code repositories are private and entered by
  invitation (ADR 0003).

### Position, distribution and access

These statements bind every document of the org. They are recorded as ADR
0003 and this table is the summary.

| Question | Answer |
|---|---|
| Is Blackwall an emulator? | No. It is a native x64 title runner: it maps the title's own x64 code and replaces console libraries. No console CPU and no console hardware is emulated. |
| Is there a build to download? | No. No release, no installer, no download; nothing runs end to end yet. |
| How does someone get in? | By invitation, arranged through the Blackwall Discord (<https://discord.gg/eeuYhcP3av>). Both code repositories are private. |
| What is the core based on? | The C++ ScarlettX base imported on 2026-12-03, used with an authorisation held by the maintainers. The authorisation covers ScarlettX only (ADR 0001 addendum). |

## 3. Method

The method is measured, spec-driven, one change per PR, task files with
closed scope, issues as live state, PR classes A/B/C. Details in
[`AGENTS.md`](AGENTS.md) and
[`CONTRIBUTING.md`](CONTRIBUTING.md).

## 4. Stages

| Stage | What it is | Gate to leave it |
|---|---|---|
| 0 - Foundation | This repo, the task system, CI, the language decision | CI green on a trivial PR |
| 1 - Studies | Reverse engineering and reading: XCL behaviour, D3D12.X surface, RDNA2 shader containers | Each study card closed with an evidence level |
| 2 - Proofs of concept | Small pieces behind switches, each with its own metric | PoC proves its claim or is parked in `exp/` |
| 3 - Core | The runner itself, in its own repo, only after stage 2 evidence | First title boots to a frame |
| 4 - Fidelity and reach | More titles, performance, caches, warm-up | Measured per title |

## 5. Gates

Run all gates locally with `powershell -NoProfile -ExecutionPolicy Bypass -File tools/check-gates.ps1` (or `pwsh tools/check-gates.ps1`); CI runs the same script via [`.github/workflows/ci.yml`](.github/workflows/ci.yml).

| ID | Name | What it checks |
|---|---|---|
| `G1` | `hygiene` | No personal paths or forbidden binary/game-asset extensions in tracked files |
| `G2` | `docs-and-tasks` | Valid task front matter under `docs/tasks/` and resolving relative markdown links |
| `G3` | `scripts` | PowerShell AST syntax check on `tools/*.ps1` |

## 6. Repos

| Repo | What lives there | Visibility |
|---|---|---|
| `Blackwall-6/blackwall-plan-tasks` (this repo) | plan, tasks, specs, ADRs, tooling | private, by invitation |
| `Blackwall-6/blackwall-core` (core repo) | the runner code, C++ by default, built on the ScarlettX base | private, by invitation |
| `Blackwall-6/blackwall-site` (site repo) | the public site and its status snapshot | public |

## 7. Team

| Who | Role |
|---|---|
| 7lokii | maintainer, owner |
| @xydrogen-z | maintainer, CI and documentation |
| MarcosJava24 | maintainer |

A maintainer merges their own pull request only after another maintainer has
reviewed it; nobody pushes to `main` directly.

## 8. Task index

Tasks are added by PR: a task file under `docs/tasks/<track>/` plus its row
here plus its issue. The issue holds the live state; this table holds the
scope links only.

| ID | Task | Track | Status | Task file |
|---|---|---|---|---|
| E1 | Imports of the title executable #10 | study | done | docs/tasks/studies/E01-imports-game-exe.md |
| E2 | Device D3D12.X console vtable #11 | study | done | docs/tasks/studies/E02-d3d12-device-vtable.md |
| E3 | Command queues and PresentX #12 | study | done | docs/tasks/studies/E03-queues-presentx.md |
| E4 | Descriptors and resource heaps #13 | study | done | docs/tasks/studies/E04-descriptors-heaps.md |
| E5 | XMem and console physical memory #14 | study | done | docs/tasks/studies/E05-xmem-memoria-fisica.md |
| E6 | RDNA2 to DXIL shader translator #15 | study | done | docs/tasks/studies/E06-shaders-rdna2-dxil.md |
| E7 | Third-party reference analysis of a working compatibility build #41 | study | in progress | docs/tasks/studies/E07-third-party-reference-analysis.md |
| V1 | RDNA2 to DXIL shader translator proof of concept #26 | poc | done | docs/tasks/pocs/V01-shader-translator-poc.md |
| V2 | XMem game-to-host address mapping proof of concept #27 | poc | done | docs/tasks/pocs/V02-xmem-address-mapping-poc.md |
| V3 | Descriptor translation proof of concept #28 | poc | done | docs/tasks/pocs/V03-descriptor-translation-poc.md |
| V4 | Command queue and PresentX instrumentation proof of concept #29 | poc | done | docs/tasks/pocs/V04-command-queue-instrumentation-poc.md |
| N1 | Core runner setup (C++20/CMake, GPL-3.0-or-later) #30 | core | open | docs/tasks/core/N01-core-runner-setup.md |
| N2 | PE loader and import routing #31 | core | done | docs/tasks/core/N02-pe-loader-import-routing.md |
| N3 | D3D12.X to PC D3D12 translation layer #32 | core | done | docs/tasks/core/N03-d3d12x-translation-layer.md |
| N4 | XMem memory mapping integration #33 | core | done | docs/tasks/core/N04-xmem-memory-mapping.md |
| N5 | XMem per-range memory policy #51 | core | done | docs/tasks/core/N05-xmem-range-policy.md |
| N6 | Pipeline readiness gate before input #54 | core | done | docs/tasks/core/N06-pipeline-readiness-gate.md |
| N7 | Shader-heap ceiling as a named failure #55 | core | done | docs/tasks/core/N07-shader-heap-ceiling.md |
| M1 | Benchmark harness (frame time, page-op cost, bytes copied per frame) #34 | bench | done | docs/tasks/bench/M01-benchmark-harness.md |
| M2 | Extended benchmark harness (rendered vs presented fps, RAM and commit, resolution ladder) #42 | bench | open | docs/tasks/bench/M02-extended-benchmark-harness.md |

Task ID prefixes: `E` study, `V` proof of concept, `N` core, `M` bench.
Numbers pad to two digits in file names (`E01-...`), not in prose (`E1`).
