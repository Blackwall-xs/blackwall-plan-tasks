---
id: M2
title: Extended benchmark harness (rendered vs presented fps, RAM and commit, resolution ladder) #42
track: bench
stage: 4
status: open
issue: 42
blocked_by: []
requires_gates: []
feeds_gates: []
repo: blackwall-core
files: [docs/tasks/bench/M02-extended-benchmark-harness.md]
profile: [Bench, GPU, measurement]
adrs: [0004-xmem-range-policy]
---

# M2 - Extended benchmark harness

## What to build

Extend the M1 harness so a run can be compared with a third-party performance
claim. After this task the harness reports rendered fps and presented fps as
two numbers instead of frame time alone, tracks peak RSS and peak commit for
the run rather than only bytes copied per frame, and sweeps a resolution
ladder instead of measuring one internal resolution. The same task runs the
three ADR 0004 arms M1 named and left unrun, so the rung table stops being a
hypothesis with a test attached to every row.

The three metrics are the ones the reference analysis found missing against
what a third-party build reports (30+ fps on 18-24 GB of RAM); see
[`reference-analysis-jaxe-amd.md`](../../reference-analysis-jaxe-amd.md),
sections 2 and 5. [`M01-benchmark-harness.md`](M01-benchmark-harness.md) is the
harness this task extends, and
[`ADR 0004`](../../adr/0004-xmem-range-policy.md) holds the rung table whose
evidence column the arms move.

## Scope

**In scope:**
- Rendered fps (frames the runner produced) and presented fps (frames the
  swap chain presented), reported separately, plus 1% low for each.
- Peak RSS and peak commit for a whole run, sampled alongside the existing
  per-frame counters, and the difference between them reported (the pagefile
  backing a flat footprint is the interesting number, not RSS alone).
- A resolution ladder: the same workload at several internal render
  resolutions with one output resolution, so a reduced-resolution path and an
  upscale stage can be described with numbers.
- Cold and warm runs recorded as separate results of the same workload, since
  a shader or page cache that is warm changes both fps and commit.
- An extension of the per-title reporting format
  (`blackwall.bench.title/1` and its text twin in `docs/BENCHMARKS.md`) for
  the fields above, versioned if the change is not additive.
- The three ADR 0004 arms M1 declared unrun, each 60 s on the same discrete
  host: `r1-rung2-vs-rung3` (the same 64 MiB R1 range on rungs 2 and 3),
  `r2-rung3-faults` (a frame that writes on the GPU and reads on the CPU) and
  `r3-rowmajor-sample` (a frame sampling one 64 MiB `ROW_MAJOR` texture).
- Recording each arm's result in the ADR 0004 rung table's evidence column, or
  stating in the task Outcome why an arm could not change it.

**Out of scope:**
- Any title run. The harness measures our own frame loop; nothing here needs
  a game and no game data is committed.
- Frame generation and upscaling as features. The ladder describes what a
  reduced internal resolution costs; it does not implement FSR or a
  generated-frame path.
- Per-vendor presets chosen from RAM and VRAM heuristics, which the reference
  analysis screened out as low value.
- Performance regression tracking across commits, still left open by M1.
- Raising the ADR 0004 section ceiling (P8) above 4 GiB, which needs the
  probe's `--large` rows and a new ADR.

## Acceptance criteria

- [ ] A run reports rendered fps and presented fps as separate numbers, with
      1% low for each, and the two disagree in a run whose present is
      deliberately throttled (so the split is proved to be two counters and
      not one counter read twice).
- [ ] Peak RSS and peak commit are recorded per run and per resolution rung,
      and a run that copies N MiB per frame shows the copy in the commit
      figure as well as in `bytes_copied_frame`.
- [ ] The resolution ladder runs at least three internal render resolutions
      against one output resolution, and the results are reported per rung in
      the same format as the rest of the run.
- [ ] Cold and warm runs of one workload are recorded as separate results, and
      the report says which one a comparison should use.
- [ ] The reporting format covers the new fields; `docs/BENCHMARKS.md` and the
      schema agree, and the existing M1 fields keep their meaning.
- [ ] The three ADR 0004 arms (`r1-rung2-vs-rung3`, `r2-rung3-faults`,
      `r3-rowmajor-sample`) have run, each with its 60 s result on one discrete
      host, and either the ADR 0004 rung table's evidence column is updated in
      a class A PR or the Outcome states why the arm left it unchanged.
- [ ] The new tests pass on Windows, Release, MSVC x64 with
      `-DBLACKWALL_WARNINGS_AS_ERRORS=ON`, and gates G1 to G3 pass on the head
      commit of the PR.

## Outcome

(filled by the PR that closes the task: what was proven, with numbers, and
the next step)
