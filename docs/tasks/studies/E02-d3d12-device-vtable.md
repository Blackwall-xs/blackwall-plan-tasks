---
id: E2
title: Device D3D12.X console vtable #11
track: study
stage: 1
status: open
issue: 11
blocked_by: [E1]
requires_gates: []
feeds_gates: []
repo: blackwall-plan-tasks
files: [docs/re/d3d12-device-vtable.md]
profile: [RE, GPU]
adrs: []
---

# E2 - Device D3D12.X and console vtable

## What to build

A reverse engineering report documenting the console D3D12.X device vtable: which slots the game calls and for what, how the device object is laid out in memory by role, and how console D3D12.X objects differ from PC's opaque COM objects. The report goes in `docs/re/d3d12-device-vtable.md` with evidence level. Slot numbers, offsets and sizes seen in the title binary are game data under `AGENTS.md` section 4, so neither this file nor the report records the values (decision taken in review of PR #2).

## Scope

**In scope:**
- Document the method and tooling used to map the console D3D12.X device vtable
- Document which device memory fields the game reads directly, by role
- Document that descriptors are raw addresses on the console and what that means for the runner
- Compare with the PC implementation (ID3D12Device1+) for the same calls

**Out of scope:**
- Implement the D3D12.X device (core task)
- Translate shaders (E6)
- Record slot numbers, offsets or sizes taken from the binary: game data under `AGENTS.md` section 4

## Acceptance criteria

- [ ] Report in `docs/re/d3d12-device-vtable.md` with the method used to map the vtable
- [ ] Each slot documented by role and signature, with no value taken from the binary
- [ ] Console vs PC differences recorded
- [ ] Evidence level assigned
- [ ] No slot number, offset or size from the binary in the report

## Outcome

(filled by the PR that closes the task)
