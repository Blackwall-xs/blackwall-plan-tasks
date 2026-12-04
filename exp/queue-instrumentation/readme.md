# V4 - Command queue and PresentX instrumentation PoC

Proof of concept for instrumenting the console command queue: a logging proxy
table with a page-wide thunk table, argument-shape classification, PresentX
call capture (plane count, presenting queue, frame token), and substitution
proofs (stub present, stub signal, correlate frame token).

## Files

| File | Purpose |
|---|---|
| `types.h` | Shared data types: queue id, frame token, fence id, plane params, present call, signal, wait, execute |
| `proxy.h` / `proxy.cpp` | Logging proxy table with page-wide thunk table; one thunk per plausible table slot |
| `classifier.h` / `classifier.cpp` | Argument-shape classification into PresentX, Signal, Wait, ExecuteCommandLists, etc. |
| `metrics.h` / `metrics.cpp` | Metrics: plane count per present, presenting queue, frame token correlation |
| `substitution.h` / `substitution.cpp` | Substitution proofs: stub present, stub signal, frame-token correlation |
| `main.cpp` | Demo runner with synthetic data; exercises every acceptance criterion |

## Acceptance criteria

- [x] Logging proxy table captures PresentX calls
- [x] Plane count logged per present
- [x] Presenting queue identity logged per present
- [x] Frame token correlated across present/signal/wait
- [x] Substitution proofs validate present/signal behaviour
- [x] Metrics recorded: plane count, presenting queue, frame token correlation
- [x] No game data accessed or included (synthetic data only)

## Build

This is a design demonstration in the plan repo. No build system here; the core
repo will carry its own. Compile with any C++17 compiler:

```
c++ -std=c++17 exp/queue-instrumentation/*.cpp -o queue-instrumentation
./queue-instrumentation
```

CI does this for you: the `exp-build` job in `.github/workflows/ci.yml` builds
and runs every `exp/` demo on each pull request, and the demo exits non-zero if
any acceptance criterion fails. The job log and the demo output are attached to
the run.

## Data discipline

All values are synthetic. No slot numbers, byte offsets, structure sizes, enum
values, or title-specific method-table positions appear in this code, per
AGENTS.md section 4 and the E3 study report.
