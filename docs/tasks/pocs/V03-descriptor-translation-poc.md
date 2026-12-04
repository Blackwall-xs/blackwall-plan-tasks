---
id: V3
title: Descriptor translation proof of concept #18
track: poc
stage: 2
status: open
issue: 28
blocked_by: [E4]
requires_gates: []
feeds_gates: []
repo: blackwall-private
files: [docs/tasks/pocs/V03-descriptor-translation-poc.md, exp/descriptor-translation/]
profile: [GPU]
adrs: []
---

# V3 - Descriptor translation proof of concept

## What to build

A proof of concept of the three descriptor translation strategies from E4: (1) real heap + mirror, (2) shadow memory + bind-time translation, (3) VA identity. The PoC implements each strategy and measures the per-bind cost of bind-time translation and the CBV failure symptom per host GPU (three paths: CreateConstantBufferView with a title address, raw console descriptor bytes in a shader-visible heap, root CBV).

## Scope

**In scope:**
- Three translation strategies implemented side by side
- Handle resolution for heaps, hand-built tables, and unmapped addresses
- CBV failure reproduction on all three paths
- Metrics: per-bind cost of bind-time translation, CBV failure symptom per host GPU

**Out of scope:**
- Full descriptor heap implementation (that is stage 3 core)
- Game descriptor data (only synthetic test data)

## Acceptance criteria

- [ ] All three translation strategies implemented
- [ ] Handle resolution works for heaps, hand-built tables, unmapped addresses
- [ ] CBV failure reproduced on all three paths (title address, raw bytes, root CBV)
- [ ] Metrics recorded: per-bind cost of bind-time translation, CBV failure symptom per host GPU
- [ ] No game data accessed or included

## Outcome

(filled by the PR that closes the task)
