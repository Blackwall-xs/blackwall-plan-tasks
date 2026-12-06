# 0004 - XMem per-range memory policy

Date: 2026-12-06
Status: accepted

## Context

N4 shipped the mechanics of three ways to put a title's memory where the GPU
can read it, plus a copy path, and chose between them with one value: the
adapter class. `SelectXMemHeapPlan` (`include/blackwall/kernel/xmem_mapping.h`,
`XMemHeapPlan`) returns one plan per adapter, so a discrete card sends every
range down the staging copy and an integrated one sends every range down the
custom UMA heap. That is the wrong dimension. On a single discrete card, a
command buffer the GPU reads once and a render target the GPU writes every
frame want different rungs, and the adapter cannot tell them apart. Without a
rule per range the runner has one heap plan per adapter class and no way to
say which range may take the copy-free route.

Three inputs fix the bounds this decision cannot cross:

- The identity conditions C1, C2 and C3 in
  [`xmem-identity-conditions.md`](../xmem-identity-conditions.md). C1 is the
  address honoured or the call failed, C2 is the bytes the title writes being
  the bytes the GPU reads, C3 is one region with one protection and one commit
  state. Every rung below keeps C1; C2 and C3 are what separate them.
- The existing-heaps probe published as PR #42 on `n/xmem-existing-heaps-probe`
  in `blackwall-core`, run on an RX 6750 XT and on WARP on Windows 11 24H2.
  It is the only source of numbers for the opened-heap rung.
- ADR 0002. Nothing here comes from a reference build; the numbers are ours
  and the limits are Microsoft's documented ones.

Evidence levels are the ones in [`re/README.md`](../re/README.md): **A**
measured here, **B** consistent evidence, **C** one observation.

The four rungs:

1. **Custom UMA heap, no copy.** `D3D12_HEAP_TYPE_CUSTOM` with `WRITE_BACK`
   and `MEMORY_POOL_L0`, the GPU reading the pages the CPU wrote. Only an
   integrated adapter can serve it.
2. **Default VRAM heap, staging copy.** The page store is copied into a
   default heap, and back where the title reads what the GPU wrote. C1 holds,
   C2 is broken on purpose and the copied bytes are counted.
3. **Existing heap opened over the title's pages.**
   `OpenExistingHeapFromAddress`, or `OpenExistingHeapFromAddress1` for a
   subrange on Windows 11 24H2 and later, with a placed resource over the
   region. No copy. The memory stays in system memory, so on a discrete card
   the GPU reads it over PCIe.
4. **Zeros with a loud log.** No rung serves the range, the range is left
   unserved and therefore reads back as zeros, and the runner writes one log
   line naming the clause that failed. The alternative, a silent copy or a
   silent zero, hides a wrong answer from the person debugging it.

## Decision

**The rung is chosen per range.** The adapter class becomes a first filter and
nothing more: on an integrated adapter rung 1 is available to every class that
passes its conditions, and on a discrete adapter it is not available at all.
After that filter the range class and a predicate decide. The decision is
expressed as one function, and the rest of this ADR is the content of its
table and of its predicate:

```cpp
XMemRung SelectXMemRung(const XMemRangeDescriptor& range,
                        const XMemAdapterMemoryInfo& adapter,
                        std::string& out_reason) noexcept;
```

### The mapping

| Range class | What it covers | Rung | Evidence | The measurement that would change it |
|---|---|---|---|---|
| **R1, GPU read once** | command buffers, constant data, index and vertex data written once and read by the GPU | 3 when `CanOpenExistingHeap` holds, else 2 | **C** for the choice, **A** for the open cost | M1, arm `r1-rung2-vs-rung3`: the same 64 MiB R1 range on both rungs, 60 s each, on the same discrete host; promote if rung 3 lowers frame time or the copied bytes without raising faults |
| **R2, CPU and GPU both touch** | frame data, world stream, dynamic buffers, anything the title reads after the GPU writes | 3 when `CanOpenExistingHeap` holds, else 2 | **C** for the choice, **A** for the copy rung 2 takes | M1, arm `r2-rung3-faults`: 60 s of a frame that writes on the GPU and reads on the CPU; on a discrete adapter the copy stays until the arm shows rung 3 with no readback fault and no stall |
| **R3, texture** | sampled textures, including any tiled or swizzled layout | 2. 3 only for a `ROW_MAJOR` sampled texture, and only after the arm below | **B** for the layout refusal, **C** for the choice | M1, arm `r3-rowmajor-sample`: 60 s of a frame sampling one 64 MiB `ROW_MAJOR` texture; promote R3 to rung 3 only if sampling cost does not rise |
| **R4, render target and depth** | any range with an RTV, a DSV or a UAV the GPU writes | 2 | **B**, from the documented system-memory-only limit of the opened heap | none planned: the rung cannot hold VRAM, so no measurement can promote it |
| **R5, protection or commit changes** | ranges the title protects, decommits or frees while the runner holds them | 2 when the change is per frame; 3 when the changes per run stay under `kProtectionChangeBudget` | **A** for the teardown cost, **C** for the budget | the per-frame cost of a forwarded protection change, which no run has taken; promote a per-frame class to 3 only if that cost falls under one frame's budget |
| **R6, everything else** | a range that fails any clause of `CanOpenExistingHeap` and is not R1, R2 or R3 | 4 | **A**, from the probe rows that were refused | a probe row that opens the failing case, which is how each refusal stops being a refusal |

Two rules hold the table together:

- **A copy is taken only where the table names it, and both directions are
  counted.** R2 is served by rung 2 when the predicate fails because the title
  reads what the GPU wrote, and rung 2 copies up and back; `bytes_copied_frame`
  counts both directions per class, so the copy is visible in the metrics
  rather than hidden behind the class. R2 reaches rung 3 wherever the
  predicate holds, and on an integrated adapter the shared heap serves it and
  nothing is copied.
- **No promotion without a run.** Every row that is level C stays level C
  until the arm in its last column has been measured. A reviewer may accept a
  row at C; nobody may quietly upgrade it.

`kProtectionChangeBudget` is fixed at 1 change per range per second of
runtime, so a range that changes protection per frame never reaches rung 3. The
number is a starting point, not a measurement, and the row says so.

### The predicate for rung 3

The predicate is what a reader can check in code, so it is written as clauses
that each read one field of the range or the adapter. All eight must hold:

```cpp
bool CanOpenExistingHeap(const XMemRangeDescriptor& range,
                         const XMemAdapterMemoryInfo& adapter,
                         std::string& out_failed_clause) noexcept;
```

| Clause | The check | Where the value comes from | Evidence |
|---|---|---|---|
| **P1, interface** | `adapter.has_device13`, or the range is exactly one whole region so `OpenExistingHeapFromAddress` can be used | `ID3D12Device13` is present on Windows 11 24H2; the probe confirms it | **A** |
| **P2, own allocation** | `range.base == range.allocation_base && range.size == range.allocation_size`, or P1 holds and `[base, base + size)` lies inside one `VirtualAlloc` region with a 64 KiB aligned offset | the allocator's region map (`XMemVirtualAllocator::Region`) | **A** for the whole region, **A** for a 4 MiB subrange at a 2 MiB offset; a 64 KiB aligned offset is not itself proven, so it stays **C** |
| **P3, committed** | `VirtualQuery` reports `MEM_COMMIT` for the whole range, and the backing section was created with `SEC_COMMIT` | `XMemPhysicalPageStore::ClusterSection` and the probe's section rows | **A**; `SEC_RESERVE` is refused |
| **P4, one protection** | one `PAGE_*` value for every page of the range, and `range.protection_changes_last_frame == 0` | the allocator's per-region protection, and the count N4 keeps for C3 | **A** for the refusal of `VirtualProtect` while the heap stands, **B** for the count |
| **P5, shape** | `range.page_kind == Buffer`, or `range.page_kind == Texture && range.texture_layout == D3D12_TEXTURE_LAYOUT_ROW_MAJOR` | the resource description the runner is about to create | **A** |
| **P6, cross-adapter flag** | a buffer carries `D3D12_RESOURCE_FLAG_ALLOW_CROSS_ADAPTER`; a texture carries it as well | the placed resource the probe created | **A**; without it the placed resource is refused with `E_INVALIDARG` |
| **P7, no write binding** | no RTV, no DSV and no UAV bound to the range | the resource description | **B** |
| **P8, ceiling** | `range.size <= kExistingHeapCeiling`, which is 4 GiB today | the probe, which refuses to try above 4 GiB unless asked | **A** under 4 GiB, **C** above: nobody has run the `--large` rows |

#### P7 as amended

P7 read "no RTV, DSV or UAV binding, and `range.gpu_writes` is false" when
this ADR was accepted, and its second half refuses the class it was written
for: `range.gpu_writes` is true for every R2 range, because a range the title
reads after the GPU writes is by definition a range the GPU writes.
Implemented literally, P7 sent every R2 range to rung 4 on both adapter
classes, so the R2 row of the table could never be served and the class
existed only in the table. The two halves of the clause were doing different
jobs: the binding decides whether the opened heap can hold the range, and the
flag classifies the range as R2, which is `XMemRangePolicy`'s job and not the
predicate's. A field that classifies a range cannot also refuse it.

P7 now reads the binding and only the binding. An RTV, a DSV or a UAV is what
makes a range a resource the opened heap cannot hold — the opened heap cannot
hold VRAM — and it is also what makes the range R4. A range the GPU writes
through the rung that serves it is not refused: rung 2 copies one way and
reads back the other, and rungs 1 and 3 let the GPU write the pages the CPU
reads without a copy. `range.gpu_writes` stays in the descriptor, because it
is how the policy recognises R2.

The effect on the table is one row: R2 is served, at rung 3 when the
predicate holds and at rung 2 when it does not. P7 refuses R4 alone, which is
the class whose definition is the binding.

The clause keeps its number and its place in the list; only its name changes,
from `not a GPU write target` to `no write binding`, and the log line carries
`"P7-write-binding"`.

Alignment is part of P2, not a separate clause: the range base and size are
multiples of the allocation granularity the runner queries (64 KiB on x64),
never of a constant it assumes.

`out_failed_clause` is the name of the clause (`"P6-cross-adapter-flag"`), and
it reaches the log line rung 4 writes. That is why the predicate returns a
string: the person reading the log needs the clause, not a verdict.

### The cost model

| Cost | Rung 1 | Rung 2 | Rung 3 | Rung 4 |
|---|---|---|---|---|
| Open cost | 0, the plan already exists | 0, one heap created once per adapter | 10.2 to 10.9 ms per 64 MiB on the GPU, 4.1 to 5.7 ms on WARP, 8.2 ms for a 64 MiB `SEC_COMMIT` section, 1.1 ms for a 4 MiB subrange | 0 |
| Teardown after a protection change | 0 | 0 | 1.06 ms per 64 MiB on the GPU, 42 us on WARP | 0 |
| Copy bytes per frame | 0 | 2x the bytes touched, up and down, counted in `bytes_copied_frame` | 0 | 0 |
| Faults per frame | 0 | 0 | unmeasured: residency and trim of an opened heap are not probed, **C** | 0 |
| Effective bandwidth | local VRAM | VRAM bandwidth | system memory over PCIe; Microsoft calls `MEMORY_POOL_L0` "not efficient for discrete and NUMA adapter architectures", and the number against rung 2 is unmeasured, **C** | 0 |
| Console bandwidth | no | no | no | no |

The last row is a reminder rather than a cost: none of these rungs gives the
console's one-pool bandwidth on a discrete host. Rung 3 removes the copy and
keeps the transport. No log line, metric name or document may call an opened
heap console memory.

### The failure mode of each rung

| Rung | How it fails | What the title observes | What the log says |
|---|---|---|---|
| 1 | the adapter is not UMA, so `CreateHeap` refuses the custom heap | nothing yet, because the plan is rejected before a range is served | one line naming the adapter class and the rung 2 plan that replaces it |
| 2 | the copy is stale: the title reads before the GPU finished writing | the previous frame's bytes, which no fault reports | `bytes_copied_frame` for the class, and one line the first time a readback happens without a fence |
| 3 | any of P1 to P8 fails, or the open call refuses | the range is served by the fallback the table gives it: 2 for R1, R2, R3 and R5, and 4 for R6 | one line per distinct range: base, size, class, failed clause |
| 4 | the range is refused by policy | zeros: the range is left unserved, so reads return nothing the title wrote | one line per distinct range, naming the clause and the reason from `out_reason` |

A refused range is logged once per distinct range and once per class, not once
per use. A title that touches ten thousand refused ranges gets a summary line
and a counter, because a log that hides its own length is not a log anyone
reads.

### What N4 keeps and what it loses

These parts of N4 stop being per adapter and become per range:

| N4 says | After this decision |
|---|---|
| "Per-adapter-class D3D12 heap selection (integrated vs discrete)" | the adapter class says whether rung 1 is on the table; `SelectXMemRung` decides per range |
| `XMemHeapPlan::gpu_can_read_identity_pages`, one value per adapter | one value per range: true on rungs 1 and 3, false on 2 and 4 |
| "Metrics: page-op cost, bytes copied per frame" | the same counters, plus per class: rungs served, bytes copied, ranges refused and the clauses they failed. `XMemMetricsSnapshot` grows `ranges_by_rung[rung][class]` and `refused_ranges` |
| the heap plan is chosen at `Initialize` | the plan is still chosen there; the rung is chosen when a range is committed and can change when a committed range is reclassified (a range that gains an RTV moves from 3 to 2 on the next commit) |

## Consequences

- A discrete host stops copying ranges that never needed a copy. The command
  buffer, the constant data and the `ROW_MAJOR` sampled texture can be read
  where they were written.
- The runner gains a refusal path it did not have: a range can be visible and
  unserved at once. Rung 4 is the only correct answer for a range no rung can
  hold, and it will appear in the log before it appears in a frame.
- Rung 3 is diagnostic-grade by Microsoft's own description and this decision
  treats it that way: it is per range, logged per range, and never the default
  for a range class without a named measurement.
- Two numbers are still missing and both are named above: the bandwidth of
  rung 3 against rung 2 on the same discrete host, and the per-frame cost of a
  forwarded protection change. Until M1 runs the `r1-rung2-vs-rung3` arm and a
  protection-change run exists, R1, R2, R3 and R5 stay level C and the table
  is a hypothesis with a test attached to each row. The copy R2 takes on a
  discrete adapter is not part of that hypothesis — rung 2 is measured and its
  bytes are counted — and what R2 waits for is the arm that says the copy can
  stop.
- P7 as amended corrects a clause that contradicted the table it belongs to;
  it opens no rung and adds no class. R4 still takes rung 2, R2 still takes
  rung 3 where the predicate holds, and the difference is that an R2 range now
  reaches a rung instead of being refused with a clause name in the log.
- The section ceiling is 4 GiB in the predicate because that is the limit the
  probe did not cross, not because it is the platform's limit. Raising it needs
  the `--large` rows to run and a new ADR, because P8 is a recorded decision.
- Nothing in this ADR came from a reference project. The probe source
  (`src/kernel/xmem_existing_heaps.cpp`, PR #42) is ours, and the limits that
  are not ours are quoted from Microsoft's documentation in
  [`xmem-identity-conditions.md`](../xmem-identity-conditions.md).
