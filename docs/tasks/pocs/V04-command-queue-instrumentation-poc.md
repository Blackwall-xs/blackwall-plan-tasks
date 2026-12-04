---
id: V4
title: Command queue and PresentX instrumentation proof of concept #19
track: poc
stage: 2
status: open
issue: 29
blocked_by: [E3]
requires_gates: []
feeds_gates: []
repo: blackwall-private
files: [docs/tasks/pocs/V04-command-queue-instrumentation-poc.md, exp/queue-instrumentation/]
profile: [GPU]
adrs: []
---

# V4 - Command queue and PresentX instrumentation proof of concept

## What to build

A proof of concept implementing an instrumented run that logs plane count, presenting queue, and frame token per present (from E3's next step). The PoC builds a logging proxy table with page-wide thunk table, classifies argument shapes, and performs substitution proofs (stub the present, stub the signal, correlate the frame token). Success is measured by logged plane count, presenting queue identity, and frame token correlation per present.

## Scope

**In scope:**
- Logging proxy table with page-wide thunk table
- Argument-shape classification
- Substitution proofs (stub present, stub signal, correlate frame token)
- PresentX call shape logging (planeCount, plane parameter blocks, optional present block)
- ExecuteCommandListsX and Signal/Wait logging
- Metrics: plane count per present, presenting queue, frame token correlation

**Out of scope:**
- Full command queue implementation (that is stage 3 core)
- Game command stream data (only synthetic test data)

## Acceptance criteria

- [ ] Logging proxy table captures PresentX calls
- [ ] Plane count logged per present
- [ ] Presenting queue identity logged per present
- [ ] Frame token correlated across present/signal/wait
- [ ] Substitution proofs validate present/signal behavior
- [ ] Metrics recorded: plane count, presenting queue, frame token correlation
- [ ] No game data accessed or included

## Outcome

(filled by the PR that closes the task)
