---
id: N1
title: Core runner setup (C++20/CMake, GPL-3.0-or-later) #20
track: core
stage: 3
status: open
issue: 30
blocked_by: [V1, V2, V3, V4]
requires_gates: []
feeds_gates: []
repo: blackwall
files: [docs/tasks/core/N01-core-runner-setup.md]
profile: [Core, C++]
adrs: [0001-cplusplus-core-language]
---

# N1 - Core runner setup (C++20/CMake, GPL-3.0-or-later)

## What to build

Initialize the Blackwall core repository (`Blackwall-6/Blackwall`) as the runner codebase: C++20/CMake build, GPL-3.0-or-later license, project structure, build configuration, CI workflow, and basic scaffolding. The core is adapted from ScarlettX per ADR 0001. This is the foundation for all stage 3 runner work.

## Scope

**In scope:**
- Blackwall-6/Blackwall repository initialization (C++20/CMake)
- GPL-3.0-or-later license
- Project directory structure (src, include, tests, exp, docs, tools)
- CMake build configuration
- CI workflow (gates G1-G3)
- Basic scaffolding (CMakeLists.txt, main entry, version header)

**Out of scope:**
- PE loader, import routing (N2)
- D3D12.X translation layer (N3)
- XMem memory mapping (N4)
- Shader translator (V1, stage 2)

## Acceptance criteria

- [ ] Blackwall-6/Blackwall repository created (C++20/CMake, GPL-3.0-or-later)
- [ ] CMake builds cleanly with no warnings
- [ ] CI workflow runs gates G1-G3 on push/PR
- [ ] Basic scaffolding compiles and runs (hello-world level)
- [ ] ADR 0001 (C++ core language) referenced

## Outcome

(filled by the PR that closes the task)
