# Reference reading: Leila (tshadofr/Leila)

| | |
|---|---|
| Task | E7 - Reference analysis (parent #40), fed by the Leila material |
| Status | Study, first read |
| Evidence level | **B** (overall) - see section 3 |
| Scope | Cache design, driver-compiler containment, XMem address mapping, descriptor and heap patching |
| Out of scope | Copying code, running the title, reproducing game data or offsets |
| Data | Public GPL-3 repository only; no game data read, none included |

## 1. Question and why this reference

Blackwall has four open design questions where another runner's public source
answers "what shape does the code take":

1. What does the shader cache for V1 (the DXIL container) have to be keyed on?
2. What does N3 have to do around a driver shader compile, beyond calling it?
3. What evidence does V2 need before it claims game-to-host address mapping
   works?
4. What does E4/V3 have to patch in the title, and what does patching it
   safely look like?

`tshadofr/Leila` is a public, GPL-3 project that runs an Xbox title on Windows
with its own RDNA2 to DXIL translator. Its source is readable, so it can be
cited at the level of structure and approach. This finding records what was
read, at what evidence level, and what each of the four questions should adopt
now. It does not reproduce code, and it does not claim that Blackwall follows
the same method.

## 2. Method and limits

- **Material:** the public repository `https://github.com/tshadofr/Leila`, read
  at commit `6a21d4c` ("Leila V2", dated 2026-12-05). Licence: GPL-3.0.
- **How it was read:** as source, under the owner's instruction, on the local
  checkout only. Nothing was downloaded into a repository of this org and no
  archive was committed.
- **What was measured:** crate and file counts, module responsibilities, and
  the shape of the public APIs (`Cache`, `Plan`, the compile admission path).
  Six crates (`leila-pe`, `leila-core`, `leila-pipeline`, `leila-shader`,
  `leila-formats`, `leila-loader`) were checked to compile in that checkout.
- **What was not done:** the title was never run, no driver compile was
  observed, no capture was taken, and no claim about measured frame rate is
  repeated here. The project's own performance claims are its author's, and are
  out of scope for this finding.
- **Hygiene:** the source contains title-specific addresses and byte patterns.
  None of them appear here. Where a mechanism is described, the report says
  what the mechanism is and what verifies it, never the value.
- **Copying:** no code was copied. What this finding carries is the contract
  shape of four mechanisms, written in our own words.

## 3. Evidence levels

The scale is the one in [README.md](README.md). This report is **B overall**:
salvaged from a source read, several independent observations agreeing, with
no title run behind it.

| Part | Level | Why |
|---|---|---|
| Project shape and crate split (4) | B | Read directly from the tree at a pinned commit |
| Shader path shape (5) | B | Module boundaries and public types agree across three crates |
| Cache contract (6) | B | API, storage layout, single-flight gate and prune all read in one crate and used by another |
| Driver-compiler containment (7) | B | Admission logic, its floors and its env kill switch are explicit in one module |
| XMem mapping (8) | B | The API family it uses is unambiguous in the module; no run confirms behaviour |
| Descriptor and heap patching (9) | B | Plan type and installer show verification before write, and fail closed |
| Any claim about the title's behaviour | C | Not observed here |

## 4. What the project is

A Windows runner with a Rust engine and a small desktop launcher.

- Ten crates under `engine/crates`, 396 source files, about 404,000 lines of
  Rust, plus a Tauri launcher (`launcher/src-tauri`) with a Vite front end.
- The split that matters to us is by console concern, not by layer:
  `leila-pe` (image and import tables), `leila-loader` (title patching and
  call hooks), `leila-gpu` (host D3D12 device, descriptors, draw state),
  `leila-shader` (RDNA2 decode and DXIL emission), `leila-hle` (kernel and
  system services, including XMem), `leila-pipeline` (a small cache with a
  converter trait), `leila-formats` (textures and packed formats).
- `leila-pipeline` is deliberately tiny: nine lines of `lib.rs` and one cache
  module. Everything that wants a cache depends on the trait, not on the shader
  crate. That separation is the part worth copying.

## 5. The shader path, in outline

The translation is a pipeline of small typed stages inside `leila-shader`:

- `gfx10` holds the instruction encoding of the console ISA, `ir.rs` a
  register-level program, `structure.rs` recovers control flow, and `emit/`
  walks that structure into LLVM bitcode and then a DXIL container
  (`emit/bitcode*`, `emit/container.rs`).
- Two checks sit beside the translation rather than inside it: `emit/host.rs`
  creates a real device and reflects the produced container, and
  `emit/validator.rs` loads `dxil.dll` and asks `DxcCreateInstance` for the
  validator. A translated shader can therefore be rejected before it reaches a
  driver.
- The container is assembled with `dxbc::{Container, Part, FourCC}` in the same
  crate, and parsed back out with the same types, so the writer and the reader
  of the contract share one implementation.

What this tells V1: the container check Blackwall's `IntegrateTranslatedShader`
already performs is the right seam, and validation through `dxil.dll` is a
second, independent check that exists on the host and needs no console data.
What it does not tell us: whether the translation is correct for any title.
That is a runtime claim, and this reference read produces none.

## 6. Cache design, and what V1 should adopt

`leila-pipeline` and `leila-gpu/src/shader_cache.rs` answer question 1.

**The key is content plus producer identity, never the blob alone.** `CacheKey`
is a BLAKE3 hash over the converter id, the converter version and the input
bytes, in that order. Two builds of the same translator that produce different
output cannot share an entry, and neither can two switches of the same build if
the id covers them.

**The producer is a trait, not a function.** `Converter` requires `id`,
`version` and `convert`. The cache stores bytes with no knowledge of shaders.

**The shader cache folds its own switch surface into the id.** The id is
`"<translator> <FORMAT>"`, and the same module carries an explicit list of 57
environment switches that the translator's behaviour depends on. A change to
any of them is a different producer, by construction.

**Storage is a sharded, content-addressed tree.** Files live under a two
character shard directory, written to a temporary file and published with a
rename, so a reader never sees a half-written entry.

**One conversion per key, even across threads.** A per-path gate with a
single-flight lock makes a second caller wait and then find the file, instead
of translating the same shader again.

**Eviction is by age, with a marker.** A `touched-since` file records when the
cache was last swept; `prune(max_age)` runs from a named background thread and
deletes entries older than the age, plus abandoned temporary files.

**The root is refused if it is inside the repository.** `Cache::open` calls
`ensure_outside_repo`. A cache that can land in a working tree is a cache that
ends up in a commit.

Adopt for V1: the contract, not just the key. Content-addressed on disk, keyed
on producer id, producer version and input, with the translator's switches in
the id, single-flight on write, atomic publish, age-based prune, and a hard
refusal to place the root inside the repository. What V1 does not need yet:
the 57 switch names, which are this project's, and the pruning thread, until
there is something to prune.

## 7. Driver-compiler containment, and what N3 should adopt

`leila-gpu/src/compilemem.rs` and `memguard.rs` answer question 2. A driver
compile is treated as a memory reservation that has to be admitted, not as a
call that either works or fails.

- The gate reads free physical memory and free commit, compares them against
  hard floors (1 GiB physical, 4 GiB commit, both overridable by environment),
  and returns one of three verdicts: allow, throttle, or commit and refuse.
- Each compile is charged an expected cost. The first guess is 1 GiB, and after
  four samples the figure becomes the learned value for that compile, bounded
  between 256 MiB and 6 GiB.
- Under the soft floor, compiles run one at a time; above it, the number
  running is bounded by what the remaining commit can pay for.
- A named worker takes the wait, and a timeout exists for the case where the
  admission never clears.
- The whole mechanism has an environment kill switch, and it logs one line at
  start that states the rule it enforces.

Adopt for N3: put the admission check in front of the driver compile, charge a
first guess, learn afterwards, and make the refuse path explicit and logged.
The lesson is not the numbers. It is that a driver compile is the one call in
the frame path whose cost is set by another process, so it needs a governor with
a refusal verdict, and the refusal has to be visible in the log.

## 8. XMem evidence, and what V2 should adopt

`leila-hle/src/modules/xmem.rs` (about 5,400 lines) answers question 3, and it
answers it at the level V2 needs: not "identity mapping is possible" but "these
are the Win32 calls that make it possible".

- Address identity is built on the placeholder API family, not on plain
  allocation: reserve placeholders, then map views into them, with the
  preserve and replace flags, and unmap by view.
- Backing memory can be a sparse file, opened with delete-on-close and marked
  sparse, so a large console range does not cost commit it never touches.
- Console graphics protection bits are translated to host protections by an
  explicit table; the console values are not host values and cannot be passed
  through.
- The console page granularity (64 KiB, clustered at 2 MiB) is modelled where
  the title can see it, over 4 KiB host pages.
- A 32-bit title address region is handled as a separate case with its own
  alignment, and spare placeholders are reserved for the title's own growth so
  that a later map can find contiguous space.
- The module carries its own refusal paths: when the host cannot give the
  requested placement, it says so rather than silently mapping elsewhere.

Adopt for V2: V2's claim must be backed by this call family, not by a
`VirtualAlloc` experiment. The evidence V2 needs is a recorded map at the
title's address, a placeholder preserved across the map, and a protection
translation table that is exercised in both directions. The sparse-backing
detail is the part most likely to be missed and the one that decides whether a
large title range stays inside the commit budget.

## 9. Descriptors and heaps, and what E4/V3 should adopt

`leila-loader/src/cbv_align.rs`, `heap_sites.rs` and `descriptor_sites.rs`
answer question 4. The shape is a static patch plan with verification, applied
once at load.

- The plan is data, not code: a `Plan` carries a pool of byte swaps, an optional
  view block swap, a list of heap shifts, and a list of heap round detours. Each
  swap and detour carries the expected original bytes next to the replacement.
- Installation verifies before it writes. Every expected byte string is read
  back and compared; if any site does not match, that part of the plan is not
  installed and the installer reports which parts it did and did not apply.
  Nothing is written at a site whose bytes were not confirmed.
- Writes go through a protection change, then copy, then restore, then an
  instruction cache flush. The patch is applied by a single function that
  cannot write without the flush.
- Detours are trampolines built from the console instruction encoding
  (`console_insn`), with a length check before the entry is overwritten and a
  jump back to the original flow.
- The heap side is a small interpreter over fixed-size cells of title
  instructions (`Insn::Plain`, `Insn::Relative`, `Insn::Store`), used to
  relocate pointer stores that the console build emits in forms the host cannot
  replay directly.
- Each site is identified by a digest as well as an offset, which makes the
  plan self-invalidating when the title build changes.

Adopt for E4/V3: the plan-as-data shape (expected bytes beside replacement
bytes, per-part install report, digest per site), verification before any write,
and the rule that a mismatched site is skipped, never patched blind. The CBV
problem in E4 is exactly this shape: the console address that the title bakes
into a descriptor is a constant in its code, so the fix is a verified static
patch with a fallback, not a runtime guess.

What E4/V3 should not adopt: the site table itself. Those offsets belong to one
title build. Our equivalent has to be discovered per build and recorded as
data with its digest, never hard-coded from a reference project.

## 10. What this read does not prove

- No title was run, so no statement here about correctness, frame rate or
  stability is measured. Everything in sections 5 to 9 is "the code is shaped
  this way", not "the approach works".
- The compile gates in section 7 are that project's numbers. Ours need our own
  floors, measured on our own host, and a control run before any claim.
- The cache contract in section 6 is adopted as a design. It has no test here
  yet; the test is that a second run of the same input does not translate
  twice, and that a producer change forces a miss.
- Section 8 lists the calls V2 must use. It does not show a working map, and V2
  has to produce one.
- Section 9 describes patching a title that this project already supports. Our
  first title is not that title, so nothing in the site layout transfers.

## 11. Next step

Turn the four adopt-now items into test list entries on the issues that own
them: the cache key and its miss behaviour for V1, the compile admission
verdict for N3, the recorded map for V2, and the verified static patch for
E4/V3. Each entry is a test that can fail, not a design note.

## 12. References

- `https://github.com/tshadofr/Leila`, commit `6a21d4c`, GPL-3.0. Read as
  source, structure and approach only.
- [README.md](README.md) for the evidence scale used here.
