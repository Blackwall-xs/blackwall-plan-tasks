---
id: M1
title: Benchmark harness (frame time, page-op cost, bytes copied per frame) #24
track: bench
stage: 4
status: open
issue: 34
blocked_by: [N1, N2, N3, N4]
requires_gates: []
feeds_gates: []
repo: blackwall-core
files: [docs/tasks/bench/M01-benchmark-harness.md]
profile: [Bench, GPU]
adrs: []
---

# M1 - Benchmark harness

## What to build

Build the benchmark harness for stage 4 fidelity and reach. Measures frame time, page-op cost, and bytes copied per frame across integrated and discrete adapters. Provides the measurement set that would confirm the Stage 2 PoC decisions and stage 3 core design.

## Scope

**In scope:**
- Frame time measurement harness
- Page-op cost measurement (from V2/XMem)
- Bytes copied per frame measurement
- Integrated vs discrete adapter comparison
- Per-title measurement reporting

**Out of scope:**
- Title-specific optimization (per title, stage 4 ongoing)
- Performance regression tracking (can be added later)

## Acceptance criteria

- [ ] Frame time measurement works
- [ ] Page-op cost measurement works
- [ ] Bytes copied per frame measurement works
- [ ] Integrated vs discrete adapter comparison reported
- [ ] Per-title measurement reporting format defined

## Outcome

(filled by the PR that closes the task)
