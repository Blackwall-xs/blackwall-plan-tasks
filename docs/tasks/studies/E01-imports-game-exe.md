---
id: E1
title: Imports of the title executable
track: study
stage: 1
status: open
issue: 0
blocked_by: []
requires_gates: []
feeds_gates: []
repo: blackwall-private
files: [docs/re/imports-game-exe.md]
profile: [RE]
adrs: []
---

# E1 - Imports of the title executable

## What to build

A reverse engineering report listing all imports of the title executable (Xbox Series build), separating Windows functions (478 present) from those coming from console DLLs (109: AcpHal, XCRDAPI, XboxBvhBuilder, amd_fidelityfx_loader_xbox, chad, d3d12_xs, xapu, xg_xs, xmem, Bink2Scarlett, libHttpClient.GDK). The report goes in `docs/re/imports-game-exe.md` with evidence level A/B/C.

## Scope

**In scope:**
- List the 587 total imports of the exe
- Classify each import: native Windows vs console DLL
- For each console DLL, list the functions and their known parameters
- Evidence level for each finding

**Out of scope:**
- Implement any of the DLLs (that is a core task, stage 3)
- Download or distribute game files

## Acceptance criteria

- [ ] Report in `docs/re/imports-game-exe.md` with the complete import list
- [ ] Each import classified as Windows or console
- [ ] Evidence level (A/B/C) assigned to each console DLL group
- [ ] The report cites the command used to extract the import table (e.g. `dumpbin /imports`)

## Outcome

(filled by the PR that closes the task: what was proven, with numbers, and the next step)
