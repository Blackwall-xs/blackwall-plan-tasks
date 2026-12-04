# exp/xmem-mapping — XMem game-to-host address mapping PoC (V2)

Proof of concept of Proposal A from the E5 study (identity address space,
pagefile-section page store, per-adapter-class heap selection), implemented as
a runnable PowerShell model and measured per E5 section 4.7.

This PoC lives behind a switch (`-RunDemo`, off by default): it is class B
code (behaviour off by default) and proves its own metrics. It does **not** call
D3D12, does **not** touch a title, and accesses **no game data**. All addresses
and page frames are synthetic.

Every number this PoC prints comes from this PowerShell model: page-op cost is a
PowerShell stopwatch around model function calls, and bytes per frame is
arithmetic on the model's page size. None of it is measured on real memory or a
GPU.

## What it implements

- **XMem virtual allocator**: reserve/commit of 64 KB and 2 MB pages inside a
  pre-reserved arena (game VA = host VA by construction).
- **Physical page frame allocator**: PFN in 64 KB units; 2 MB clusters are
  32 consecutive pages on a 2 MB boundary.
- **Map / scatter / unmap**: `Map-PhysicalPages`, `Scatter-Map` (one VA per
  PFN) and `Unmap-VaRange`, keyed by physical page (E5 section 2.4 rules,
  including cache-attribute exclusivity and unmap-before-free).
- **Identity mapping verification**: every mapped VA is confirmed to be the
  host VA of its page, so game VA equals host VA.
- **Per-adapter-class D3D12 heap selection**: Integrated/UMA opens a heap over
  the arena (zero-copy path); Discrete uses a GPU-local heap per graphics class
  with a staging mirror and fence (copy path). Class is a capability query,
  never a vendor check.
- **Metrics**: page-op cost per page (allocate/map/unmap/free over a few
  thousand pages), bytes copied per frame and copy calls per frame, page-table
  lookup cost and hit rate. All of these are PowerShell model timings and
  arithmetic, not real memory or a GPU.
- **Correctness set** (E5 section 4.7): alias write, protection mismatch,
  footprint query, texture alignment exceeding a page, free-while-mapped
  detection.

## How to run

From the repository root:

```
pwsh exp/xmem-mapping/xmem-mapping.ps1 -RunDemo
```

No `-RunDemo` means the script only defines the model functions and exits
(switch off, class B behaviour).

## What it proves

- A 64 KB/2 MB virtual allocator with reserve/commit works inside a reserved
  arena.
- PFNs can be allocated (64 KB units, 2 MB clusters), mapped, scattered and
  unmapped correctly, with the E5 lifecycle rules enforced.
- Game VA can equal host VA (identity mapping) with no CPU-side translation
  layer.
- Heap selection differs correctly between integrated (UMA, zero-copy) and
  discrete (GPU-local + staging mirror) adapter classes.
- Page-op cost and bytes copied per frame are measurable in the model. The
  values are PowerShell stopwatch timings and page-size arithmetic; they are
  not measured on real memory or a GPU.

## What it does not prove

- It does not call real D3D12 or touch a real GPU; heap selection is modelled,
  not implemented against a driver.
- It does not run against any title; the console half of the E5 model cannot be
  confirmed here (E5 evidence level C).
- Proposals B and C (resource-per-allocation, GPU-local canonical) are named in
  E5 but only their copy cost is modelled here, not implemented.

## Local gates

Run before opening or updating the PR:

```
pwsh tools/check-gates.ps1
```

Expected: G1, G2 and G3 all PASS. Paste the summary into the PR's "Local gates"
section.

## Related

- Task file: `../../docs/tasks/pocs/V02-xmem-address-mapping-poc.md` (issue #27)
- Study: `../../docs/re/xmem-memoria-fisica.md` (E5, evidence level C)
- Plan: `../../PLAN.md` section 4.7 (what this PoC measures)
