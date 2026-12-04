---
id: E4
title: Descriptors and resource heaps #13
track: study
stage: 1
status: open
issue: 13
blocked_by: [E2]
requires_gates: []
feeds_gates: []
repo: blackwall-private
files: [docs/re/descriptors-heaps.md]
profile: [RE, GPU]
adrs: []
---

# E4 - Descriptors and resource heaps

## What to build

A reverse engineering report documenting how descriptors are raw addresses on the console (GPU address equal to CPU address), how descriptor heaps are placed and translated, and how a CBV pointing outside PC buffers crashes the device (INVALID_CALL). The report goes in `docs/re/descriptors-heaps.md` with evidence level. Descriptor sizes and offsets seen in the title binary are game data under `AGENTS.md` section 4, so neither this file nor the report records the values (decision taken in review of PR #2).

## Scope

**In scope:**
- Document the console descriptor layout by kind (views, samplers)
- Document descriptor heap creation and translation
- Document the CBV problem with game memory addresses vs PC

**Out of scope:**
- Implement descriptors (core task)
- Record descriptor sizes or offsets taken from the binary: game data under `AGENTS.md` section 4

## Acceptance criteria

- [ ] Report in `docs/re/descriptors-heaps.md`
- [ ] Descriptor layout documented, with no size or offset taken from the binary
- [ ] Console vs PC problems recorded
- [ ] Evidence level assigned

## Outcome

(filled by the PR that closes the task)
