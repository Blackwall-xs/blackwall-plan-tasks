---
id: E3
title: Command queues and PresentX
track: study
stage: 1
status: open
issue: 0
blocked_by: [E1, E2]
requires_gates: []
feeds_gates: []
repo: blackwall-private
files: [docs/re/queues-presentx.md]
profile: [RE, GPU]
adrs: []
---

# E3 - Command queues and PresentX

## What to build

A reverse engineering report documenting the console command queues: slots 16/17 (Signal/Wait), 20 (GetDesc), 35 (ExecuteCommandListsX), 32 (PresentX), and how the PC queue vtable ends at 0x98 while PresentX is slot 0x100 of the console queue. The report goes in `docs/re/queues-presentx.md` with evidence level.

## Scope

**In scope:**
- Map the console command queue vtable slots
- Document PresentX behavior (render target copy from plane 0 to DXGI swap chain)
- Document ExecuteCommandListsX and Signal/Wait

**Out of scope:**
- Implement queues (core task)

## Acceptance criteria

- [ ] Report in `docs/re/queues-presentx.md` with mapped slots
- [ ] PresentX behavior documented
- [ ] Evidence level assigned

## Outcome

(filled by the PR that closes the task)
