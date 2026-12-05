---
id: N3
title: D3D12.X to PC D3D12 translation layer #22
track: core
stage: 3
status: done
issue: 32
blocked_by: [E2, E3, E4, V1, V3]
requires_gates: []
feeds_gates: []
repo: blackwall
files: [docs/tasks/core/N03-d3d12x-translation-layer.md]
profile: [Core, GPU]
adrs: []
---

# N3 - D3D12.X to PC D3D12 translation layer

## What to build

Implement the D3D12.X to PC D3D12 translation layer for the runner. Based on E2 (device vtable, role map, anchor methods), E3 (command queues, PresentX, ExecuteCommandListsX, Signal/Wait), E4 (descriptors, heaps, translation strategies), V1 (shader translator PoC), and V3 (descriptor translation PoC). Translates console D3D12.X calls to PC D3D12 without emulating console hardware.

## Scope

**In scope:**
- Device creation and vtable mapping (role-based, no slot numbers from binary)
- Command queue translation (ExecuteCommandListsX, Signal/Wait, GetDesc)
- PresentX translation (plane parameter blocks, flip-model DXGI swap chain)
- Descriptor heap translation (three strategies from V3)
- Shader translation integration (V1 output: DXIL)
- Console vs PC differences documented and handled

**Out of scope:**
- Console hardware emulation (non-goal per PLAN.md)
- Game-specific offsets, sizes, slot numbers (game data, out of scope)

## Acceptance criteria

- [ ] Device creation translated from console D3D12.X to PC D3D12
- [ ] Command queue calls translated (ExecuteCommandListsX, Signal/Wait)
- [ ] PresentX translated (plane 0 into flip-model DXGI swap chain)
- [ ] Descriptor heap translation uses V3 strategies
- [ ] Shader translation integrates V1 DXIL output
- [ ] No slot numbers, offsets, or sizes from game binary included

## Outcome

Stage 1 of 5 (PR Blackwall-6/blackwall-core#28, merged 2026-12-05T19:30:30Z): role maps, anchors and resolver for the D3D12.X→PC D3D12 translation layer (791 lines), class B behind `BLACKWALL_D3D12X_TRANSLATE` (off by default). 30/30 local tests pass; CI build-and-test and pr-hygiene green. No call site yet — no runtime behaviour change. Foundation for the remaining four stacked stages: #34 device/queue, #31 present, #32 descriptors, #33 shader contract. Tracks plan issue #32 (N3).
