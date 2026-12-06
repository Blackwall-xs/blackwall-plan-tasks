---
id: N7
title: Shader-heap ceiling as a named failure
track: core
stage: 3
status: open
issue: 55
blocked_by: [N1]
requires_gates: []
feeds_gates: []
repo: blackwall-core
files: [docs/tasks/core/N07-shader-heap-ceiling.md, include/blackwall/gpu/, src/gpu/, include/blackwall/core/config.h]
profile: [Core, GPU, measurement]
adrs: [0002]
---

# N7 - Shader-heap ceiling as a named failure

## What to build

A configured ceiling on the driver shader heap, checked before every compile,
so that running out of shader memory is a refusal with a name, a limit and a
count, not a driver failure the runner cannot explain. N3 translates shaders
and has no budget at all; the first title with enough pipelines would fail
inside the driver, and the runner would only see the device leave.

The ceiling is bytes, set in one place, with a default and a headroom fraction
over the largest shader built so far. A compile that would cross it is refused
as `shader-heap-exhausted`, with the configured limit, the built bytes, the
free bytes and the peak. Shaders already built stay valid, and the title sees a
named refusal instead of a lost device.

One observation of a shipped compatibility layer (level C) is that it treats
the driver's shader-heap ceiling as a named failure rather than a crash. Per
ADR 0002 that is a data point, not a requirement: the setting, the counters
and the refusal name are our own design.

## Scope

**In scope:**
- One ceiling setting, with a default, a floor and a headroom fraction.
- The check at the compile entry point, before any driver call.
- The named refusal `shader-heap-exhausted` with limit, built, free and peak.
- Counters for shaders built, bytes freed and peak bytes, rolled per frame
  where a frame exists.
- A log line per refusal, with the numbers above.
- A test with a synthetic allocator, which proves the refusal and that no
  compile starts after it.

**Out of scope:**
- The shader translator itself. That is E6 and V1.
- The translation cache key. That is V1.
- Measuring the driver's real heap size: the ceiling is ours, not the
  driver's, and the two are deliberately not conflated.
- Any title-specific budget or a per-title shader limit.

## Acceptance criteria

- [ ] One place defines the ceiling, with a default and a headroom fraction,
      and a test asserts the default.
- [ ] The check runs before the driver call and refuses with
      `shader-heap-exhausted` and the four numbers.
- [ ] A refused compile starts nothing: the test asserts that the driver entry
      point was not reached.
- [ ] Counters for built, freed and peak bytes are reported, and a log line
      records each refusal.
- [ ] A run on the synthetic allocator is recorded in the Outcome, with the
      sampled numbers and the headroom it leaves.
- [ ] No title data, asset, offset or capture is read or included.

## Outcome

(filled by the PR that closes the task: the ceiling as built, the sampled
numbers, and the next step)
