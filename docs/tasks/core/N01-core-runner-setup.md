---
id: N1
title: Core runner setup (C++20/CMake, GPL-3.0-or-later)
track: core
stage: 3
status: open
issue: 30
blocked_by: [V1, V2, V3, V4]
requires_gates: []
feeds_gates: []
repo: blackwall-core
files: [docs/tasks/core/N01-core-runner-setup.md, CMakeLists.txt, LICENSE, .github/workflows/ci.yml, tools/check_gates.py, include/blackwall/version.hpp, src/main.cpp, tests/test_version.cpp]
profile: [Core, C++]
adrs: [0001-cplusplus-core-language]
---

# N1 - Core runner setup (C++20/CMake, GPL-3.0-or-later)

## What to build

Initialize the Blackwall core repository (`Blackwall-6/blackwall-core`) as the runner codebase: C++20/CMake build, GPL-3.0-or-later license, project structure, build configuration, CI workflow, and basic scaffolding. The core is adapted from ScarlettX per ADR 0001. This is the foundation for all stage 3 runner work.

## Scope

**In scope:**
- `Blackwall-6/blackwall-core` repository initialization (C++20/CMake)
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

- [ ] `Blackwall-6/blackwall-core` repository created (C++20/CMake, GPL-3.0-or-later)
- [ ] CMake builds cleanly with no warnings
- [ ] CI workflow runs gates G1-G3 on push/PR
- [ ] Basic scaffolding compiles and runs (hello-world level)
- [ ] ADR 0001 (C++ core language) referenced

## Note (2026-12-05)

Two details of the scope above do not match the repository that now exists, and
are kept as written rather than rewritten:

- The repository is named `Blackwall-6/blackwall-core` (the short name
  `Blackwall-6/Blackwall` redirects to it).
- The core repository has **no** `tools/check-gates.ps1` and no G1-G3 gates.
  Its CI runs `pr-hygiene` (template sections, `## Task`, no personal absolute
  paths in added lines) and `build-and-test` (Release configure, build, full
  `ctest`). Its local gates are the same build and test run plus the
  `.githooks/pre-push` hook, as its `README.md` and `CONTRIBUTING.md` state.

## Outcome

(filled by the PR that closes the task)
