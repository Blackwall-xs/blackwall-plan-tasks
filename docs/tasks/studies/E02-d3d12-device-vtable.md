---
id: E2
title: Device D3D12.X and console vtable
track: study
stage: 1
status: open
issue: 0
blocked_by: [E1]
requires_gates: []
feeds_gates: []
repo: blackwall-private
files: [docs/re/d3d12-device-vtable.md]
profile: [RE, GPU]
adrs: []
---

# E2 - Device D3D12.X and console vtable

## What to build

A reverse engineering report documenting the console D3D12.X device vtable: known slots (78-82 for frame pacing, 19 for CreateUnorderedAccessView, 26 for GetCustomHeapProperties, 48 for CreateCommandQueueX, 133 for textures, etc.), device memory layout (device+0x10 queue type, device+0x18 command list fields), and how console D3D12.X objects differ from PC's opaque COM objects. The report goes in `docs/re/d3d12-device-vtable.md` with evidence level.

## Scope

**In scope:**
- Map the console D3D12.X device vtable slots
- Document memory fields read directly by the game (device+0x18, device+0x10, etc.)
- Document descriptors as raw addresses (32 bytes for views, 16 for samplers)
- Compare with the PC implementation (ID3D12Device1+) at the same positions

**Out of scope:**
- Implement the D3D12.X device (core task)
- Translate shaders (E6)

## Acceptance criteria

- [ ] Report in `docs/re/d3d12-device-vtable.md` with mapped slots
- [ ] Each slot documented with offset, function and signature
- [ ] Console vs PC differences recorded
- [ ] Evidence level assigned

## Outcome

(filled by the PR that closes the task)
