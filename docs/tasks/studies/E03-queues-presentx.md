---
id: E3
title: Command queues and PresentX #12
track: study
stage: 1
status: open
issue: 12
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

A reverse engineering report documenting the console command queues: which queue calls the game makes (Signal, Wait, GetDesc, ExecuteCommandListsX, PresentX), what each one does, and how the console queue differs from the PC queue. The report goes in `docs/re/queues-presentx.md` with evidence level. Slot numbers and offsets seen in the title binary are game data under `AGENTS.md` section 4, so neither this file nor the report records the values (decision taken in review of PR #2).

## Scope

**In scope:**
- Document the method and tooling used to map the console command queue vtable
- Document PresentX behaviour (render target copy from plane 0 to DXGI swap chain)
- Document ExecuteCommandListsX and Signal/Wait behaviour

**Out of scope:**
- Implement queues (core task)
- Record slot numbers or offsets taken from the binary: game data under `AGENTS.md` section 4

## Acceptance criteria

- [ ] Report in `docs/re/queues-presentx.md` with the method used to map the queue
- [ ] PresentX behaviour documented
- [ ] Evidence level assigned
- [ ] No slot number or offset from the binary in the report

## Outcome

(filled by the PR that closes the task)
