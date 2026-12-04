---
id: V2
title: XMem game-to-host address mapping proof of concept #17
track: poc
stage: 2
status: open
issue: 27
blocked_by: [E5]
requires_gates: []
feeds_gates: []
repo: blackwall-private
files: [docs/tasks/pocs/V02-xmem-address-mapping-poc.md, exp/xmem-mapping/]
profile: [GPU, Memory]
adrs: []
---

# V2 - XMem game-to-host address mapping proof of concept

## What to build

A proof of concept of the recommended XMem address mapping from E5: identity game VA = host VA with a pagefile-section page store and per-adapter-class D3D12 heaps. The PoC allocates XMem-style virtual ranges (64 KB and 2 MB pages, reserve/commit), maps physical page frames (PFN in 64 KB units, 2 MB clusters, map/scatter/unmap), and translates game addresses to host addresses for both integrated and discrete adapters. Success is measured by page operation cost and bytes copied per frame.

## Scope

**In scope:**
- XMem virtual allocator (64 KB and 2 MB page options, reserve/commit)
- Physical page frame allocator (PFN in 64 KB units, 2 MB clusters)
- Map/scatter/unmap operations
- Identity mapping: game VA = host VA
- Per-adapter-class D3D12 heap selection (integrated vs discrete)
- Metrics: page-op cost, bytes copied per frame

**Out of scope:**
- Full XMem allocator with aliasing/cache-attribute rules (that is stage 3 core)
- Game memory as GPU memory implementation (that is stage 3 core)

## Acceptance criteria

- [ ] XMem virtual allocator reserves and commits 64 KB and 2 MB pages
- [ ] Physical page frame allocator maps/unmaps PFNs in 64 KB units
- [ ] Map/scatter/unmap operations work correctly
- [ ] Identity mapping (game VA = host VA) verified
- [ ] Per-adapter-class D3D12 heap selection works for integrated and discrete
- [ ] Metrics recorded: page-op cost, bytes copied per frame
- [ ] No game data accessed or included

## Outcome

(filled by the PR that closes the task)
