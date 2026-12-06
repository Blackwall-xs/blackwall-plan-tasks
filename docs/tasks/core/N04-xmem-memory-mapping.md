---
id: N4
title: XMem memory mapping integration
track: core
stage: 3
status: open
issue: 33
blocked_by: [E5, V2]
requires_gates: []
feeds_gates: []
repo: blackwall-core
files: [docs/tasks/core/N04-xmem-memory-mapping.md, include/blackwall/kernel/xmem_mapping.h, src/kernel/xmem_mapping.cpp, include/blackwall/gpu/d3d12_backend.h, src/gpu/d3d12_backend.cpp, tests/test_xmem_mapping.cpp, docs/XMEM_MAPPING.md]
profile: [Core, Memory, GPU]
adrs: []
---

# N4 - XMem memory mapping integration

## What to build

Integrate XMem memory mapping into the runner core. Based on E5 (XMem allocators, game memory = GPU memory problem, three address mapping proposals) and V2 (identity mapping PoC). Implements the recommended design: identity game VA = host VA with pagefile-section page store and per-adapter-class D3D12 heaps. The three conditions that identity depends on, and the system-memory limit of the existing-heap rung, are recorded in [`xmem-identity-conditions.md`](../../xmem-identity-conditions.md).

## Scope

**In scope:**
- XMem virtual allocator integration (64 KB and 2 MB pages)
- Physical page frame management (PFN, 2 MB clusters)
- Identity mapping: game VA = host VA
- Per-adapter-class D3D12 heap selection (integrated vs discrete)
- The per-range rung that N5 (ADR 0004) assigns, once that decision is accepted: the heap plan becomes a choice per range class, not one per adapter
- Game memory = GPU memory contract (one pool, one page table on console)
- Metrics: page-op cost, bytes copied per frame

**Out of scope:**
- Multi-title fidelity tuning (stage 4)
- Performance optimization beyond PoC metrics

## Acceptance criteria

- [ ] XMem virtual allocator integrated into runner
- [ ] Physical page frame management works
- [ ] Identity mapping (game VA = host VA) verified in runner context
- [ ] Per-adapter-class D3D12 heap selection works
- [ ] The per-range policy from N5 is applied: each range class takes the rung ADR 0004 assigns it, and a refused range is visible in the log rather than silently copied
- [ ] Metrics recorded: page-op cost, bytes copied per frame
- [ ] No game data accessed or included

## Outcome

(filled by the PR that closes the task)
