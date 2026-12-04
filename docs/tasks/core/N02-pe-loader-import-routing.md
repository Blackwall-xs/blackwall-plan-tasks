---
id: N2
title: PE loader and import routing #21
track: core
stage: 3
status: open
issue: 31
blocked_by: [E1, N1]
requires_gates: []
feeds_gates: []
repo: blackwall
files: [docs/tasks/core/N02-pe-loader-import-routing.md]
profile: [Core, RE]
adrs: []
---

# N2 - PE loader and import routing

## What to build

Implement the PE loader and import routing for the runner. The loader maps a title's EXE and DLLs into the runner's process (relocations, imports, delay-loads, TLS callbacks, exception tables). Import routing decides where each import goes: our replacement library, the title's own DLL, the Windows DLL of the same name, or a logged stub. Based on E1's classification rule (native Windows vs console library).

## Scope

**In scope:**
- PE EXE/DLL mapping into runner process
- Relocations, delay-loads, TLS callbacks, exception tables
- Import routing table (replacement / title DLL / Windows DLL / logged stub)
- Classification rule: native Windows function vs console library function
- Stub implementation for not-implemented functions (logs the call)

**Out of scope:**
- Console library implementations (stage 3 core, separate tasks)
- Title executable import table reproduction (game data, out of scope)

## Acceptance criteria

- [ ] PE loader maps EXE and DLLs into runner process
- [ ] Relocations, delay-loads, TLS callbacks, exception tables handled
- [ ] Import routing table classifies each import correctly
- [ ] Logged stubs record calls to report.json after a run
- [ ] No import table, size, or library list from game binary included

## Outcome

(filled by the PR that closes the task)
