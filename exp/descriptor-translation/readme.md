# V3 - Descriptor translation proof of concept

Proof of concept of the three descriptor translation strategies from E4:
(1) real heap plus mirror, (2) shadow memory + bind-time translation,
(3) VA identity. Each strategy is implemented side by side, with handle
resolution for heaps, hand-built tables and unmapped addresses, a model of
the CBV `INVALID_CALL` on all three paths, and metrics for the per-bind
cost of bind-time translation and the CBV failure symptom per host GPU.

## What this change proves

That the three descriptor translation strategies can be implemented side by
side, that handle resolution covers the three documented cases (known heap,
hand-built title table, unmapped/stale diagnostic), and that the CBV
`INVALID_CALL` is modelled on the three paths named by E4 section 6.3, with
the per-bind translation cost and the CBV symptom matrix recorded as metrics.
Modelled, not reproduced: no D3D12 device is created here, so the per-path
symptom follows the E4 expected-symptom model rather than a host observation.

## What it does not prove

- Real per-host-GPU timing and symptoms: no D3D12 device is available in this
  environment, so `measured_on_host` is false and the per-GPU numbers are the
  E4 expected-symptom model pending a host run.
- Strategy 3 (VA identity) end-to-end: it depends on E5 (address-space
  mapping), which is not part of this PoC.
- Observing title writes to descriptor memory for strategy 1 (E4 open
  question 5): the title writes descriptor memory directly, so the mirror
  refresh mechanism is not implemented here.

## Local gates

G1 (hygiene): PASS - no personal paths, no binary/game-asset extensions.
G2 (docs-and-tasks): PASS - valid task front matter, relative links resolve.
G3 (scripts): PASS - tools/task.ps1 parses cleanly.

## Files

| File | Purpose |
|---|---|
| `types.h` / `types.cpp` | Synthetic descriptor, handle, heap, resource types; increment query placeholder |
| `strategies.h` / `strategies.cpp` | The three translation strategies side by side |
| `handles.h` / `handles.cpp` | Handle resolution: heap, hand-built table, unmapped/stale diagnostic |
| `cbv.h` / `cbv.cpp` | CBV validation and `INVALID_CALL` model on the three paths |
| `metrics.h` / `metrics.cpp` | Per-bind bind-time cost; CBV symptom per host GPU class |
| `main.cpp` | Demo runner exercising every acceptance criterion |
| `readme.md` | This file |

## Build

This is a design demonstration in the plan repo. No build system here; the
core repo will carry its own. Compile with any C++17 compiler:

```
c++ -std=c++17 exp/descriptor-translation/*.cpp -o descriptor-translation
```

The binary is not committed (see G1).

## Data discipline

All descriptor, resource, handle and VA values are synthetic placeholders.
No descriptor size, no offset, no address and no field value is taken from any
title binary, per AGENTS.md section 4 and the E4 study hygiene note. No game
data is accessed or included.

## Acceptance criteria

- [x] All three translation strategies implemented
- [x] Handle resolution works for heaps, hand-built tables, unmapped addresses
- [x] CBV failure modelled on all three paths (title address, raw bytes, root CBV)
- [x] Metrics recorded: per-bind cost of bind-time translation, CBV failure symptom per host GPU
- [x] No game data accessed or included

## Related

- E4 study: `../../docs/re/descriptors-heaps.md` (descriptor layout, the three
  strategies, handle resolution, the CBV `INVALID_CALL` problem)
- Task file: `../../docs/tasks/pocs/V03-descriptor-translation-poc.md`
