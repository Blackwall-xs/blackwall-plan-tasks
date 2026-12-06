---
id: N6
title: Pipeline readiness gate before input
track: core
stage: 3
status: open
issue: 54
blocked_by: [N1]
requires_gates: []
feeds_gates: []
repo: blackwall-core
files: [docs/tasks/core/N06-pipeline-readiness-gate.md, include/blackwall/runtime/, src/runtime/, include/blackwall/core/config.h]
profile: [Core, GPU, measurement]
adrs: [0002]
---

# N6 - Pipeline readiness gate before input

## What to build

A named readiness state in the runner, and a rule that a title's input is not
accepted until that state is reached. Today there is nothing between "booted"
and "running": a title can be handed input while its pipeline is still being
built, so the first frames are whatever the driver happened to finish, and the
runner cannot say whether a slow start was the title or us.

The gate makes the wait explicit and observable, so V4 has a signal to
instrument instead of owning one, and a title cannot act on input for a frame
that was never prepared.

States: `cold`, `compiling`, `ready`, `faulted`.

- Input offered in `cold` or `compiling` is held in a bounded queue, and the
  held count is reported.
- Input offered in `faulted` is refused with a log line that names the
  subsystem that failed.
- Nothing is dropped silently, in either direction.

One observation of a shipped compatibility layer (level C) is that it does not
accept input until its pipeline is ready. Per ADR 0002 that is a data point,
not a requirement: the state names, the bounded queue and the counters below
are our own design.

## Scope

**In scope:**
- The four states, one transition function, one test per edge.
- The bounded input queue and its held count.
- A readiness counter: frames and milliseconds from boot to `ready`, and the
  peak number of held events.
- A log line per transition with the state, the elapsed time and the held
  count.
- The `faulted` refusal path, named after the subsystem that failed.
- A synthetic pipeline the test drives, so the gate is proven without a title.
- A switch, off by default, until the state machine is stable.

**Out of scope:**
- Shader translation and its cache. That is N3 and V1.
- PresentX instrumentation of the queue. That is V4; it reads this state, it
  does not own it.
- Input routing and HLE. This task holds input, it does not translate it.
- Any title-specific readiness rule.

## Acceptance criteria

- [ ] Four states exist with a single transition function and a test per edge.
- [ ] Input offered before `ready` is held, not dropped, and the held count is
  reported per frame.
- [ ] Input offered in `faulted` is refused with a log line naming the
  subsystem.
- [ ] Boot to ready is measured in frames and milliseconds on the synthetic
  pipeline, and the sampled values are recorded in the Outcome.
- [ ] V4 can read the state and the counters without a copy of the state
  machine or a second truth.
- [ ] The switch is off by default and a test asserts the default.
- [ ] No title data, asset, offset or capture is read or included.

## Outcome

(filled by the PR that closes the task: the state machine as built, the sampled
boot-to-ready numbers, and the next step)
