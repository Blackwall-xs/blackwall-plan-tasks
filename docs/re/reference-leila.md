# Reference reading: Leila (tshadofr/Leila)

| | |
|---|---|
| Task | E7 - Reference analysis (parent #40), fed by the Leila material |
| Status | Study, first read — held pending ADR 0002 (#43) |
| Evidence level | **C** (overall) - single observation, one repository at one commit; see section 3 |
| Held for | ADR 0002 (#43) — decided and accepted. Its rules govern this finding: read and cite, never copy; no org content may claim our method mirrors another project. The hold is lifted; the PR awaits review and a merge by another maintainer. |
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
read, at what evidence level, and what each of the four questions should take
from it. It does not reproduce code, and it does not claim that Blackwall
follows the same method.

## 2. Method and limits

- **Material:** the public repository `https://github.com/tshadofr/Leila`, read
  at commit `6a21d4c` ("Leila V2", dated 2026-12-05). Licence: GPL-3.0.
- **How it was read:** as source, under the owner's instruction, on the local
  checkout only. Nothing was downloaded into a repository of this org and no
  archive was committed.
- **What was measured:** the crate split, module responsibilities, and the
  shape of the public APIs. No third-party code was built.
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

The scale is the one in [README.md](README.md). This report is **C overall**:
one read of one repository at one commit is a single source, not several
independent observations agreeing, and no title run stands behind it.

| Part | Level | Why |
|---|---|---|
| Project shape and crate split (4) | C | Single observation at one pinned commit; not confirmed by a second source |
| Shader path shape (5) | C | Single observation; structure only, not confirmed by a run |
| Cache contract (6) | C | Single observation; structure only, no values or internal names recorded |
| Driver-compiler containment (7) | C | Single observation; the numbers are that project's, not ours |
| XMem mapping (8) | C | Single observation; the API family is named, no run confirms behaviour |
| Descriptor and heap patching (9) | C | Single observation; shape only, no internal names or site values |
| Any claim about the title's behaviour | C | Not observed here |

## 4. What the project is

A Windows runner with a Rust engine and a small desktop launcher.

- The split that matters to us is by console concern, not by layer:
  `leila-pe` (image and import tables), `leila-loader` (title patching and
  call hooks), `leila-gpu` (host D3D12 device, descriptors, draw state),
  `leila-shader` (RDNA2 decode and DXIL emission), `leila-hle` (kernel and
  system services, including XMem), `leila-pipeline` (a cache with a
  converter trait), `leila-formats` (textures and packed formats).
- `leila-pipeline` is deliberately small: one cache module behind a trait that
  everything else depends on. The crate knows nothing about shaders. That
  separation is the part worth copying.

## 5. The shader path, in outline

The translation is a pipeline of small typed stages: the console ISA encoding,
a register-level program, control-flow recovery, and emission into bitcode and
then a container format. The container is assembled and parsed back with the
same types, so the writer and the reader of the contract share one
implementation.

Two checks sit beside the translation rather than inside it: one creates a
real host device and reflects the produced container, and one asks the host
validator to accept or reject it. A translated shader can therefore be refused
before it reaches a driver.

What this tells V1: the container check Blackwall's pipeline creation already
performs is the right seam, and validation through the host validator is a
second, independent check that needs no console data. What it does not tell
us: whether the translation is correct for any title. That is a runtime claim,
and this reference read produces none.

## 6. Cache design, and the problem it raises for V1

The reference read answers question 1 with a content-addressed shader cache:
the entry is keyed on producer identity plus input, never on the blob alone,
and the cache stores bytes without knowing what a shader is. Storage is
sharded, written to a temporary file and published by rename, so a reader
never sees a half-written entry; one conversion per key, even across threads,
with a per-path gate; eviction by age from a background thread; and a hard
refusal to place the cache root inside the repository.

Problem for V1: a cache keyed only on the blob serves a stale container when
the translator or its settings change. The key must change with the producer
identity and the input, and a version or settings change must force a miss.

Test entry for V1: the same input translated twice with the same translator
hits the cache and does not translate again; change the translator version or
its settings, and the same input must miss. Failure is a hit after a version
bump, serving a container the current translator would not produce.

## 7. Driver-compiler containment, and the problem it raises for N3

A driver compile is treated as a memory reservation that has to be admitted,
not as a call that either works or fails. The gate reads free memory and free
commit and returns one of three verdicts: allow, throttle, or refuse. Each
compile is charged an expected cost; under the soft floor compilations run one
at a time, and above it the number running is bounded by what the remaining
commit can pay for. A named worker takes the wait with a timeout, the whole
mechanism has an environment kill switch, and it logs the rule it enforces.

Problem for N3: a driver compile's cost is set by another process, so the
frame path needs a governor in front of it — with a refusal verdict that is
visible in the log. The numbers in the reference are that project's, measured
on its own host; ours must be our own, measured on our own host.

Test entry for N3: below the commit limit the compile path refuses with a
named reason and never calls the driver; above it the compile runs and the
admitted cost is charged. Failure is a driver compile that starts with no
verdict recorded in the log.

## 8. XMem evidence, and the problem it raises for V2

The reference read answers question 3 at the level V2 needs: not "identity
mapping is possible" but "these are the calls that make it possible". Address
identity is built on the placeholder API family, not on plain allocation:
reserve placeholders, then map views into them, with the preserve and replace
flags, and unmap by view. Backing memory can be a sparse file, opened with
delete-on-close and marked sparse, so a large console range does not cost
commit it never touches. Console protection bits are translated to host
protections by an explicit table; console values are not host values and
cannot be passed through. Page granularity is modelled where the title can see
it, over smaller host pages. A separate title address region is handled as its
own case with its own alignment, and spare placeholders are reserved for the
title's growth so a later map can find contiguous space. The module carries its
own refusal paths: when the host cannot give the requested placement, it says
so rather than silently mapping elsewhere.

Problem for V2: an identity claim backed only by a plain allocation cannot
reserve the title's range first. V2's claim must be backed by this call
family, not by a plain-allocation experiment.

Test entry for V2: a placeholder is reserved, mapped at the title's address,
and the map is recorded with the protection translation that was applied.
Failure is an identity claim backed only by a plain allocation.

## 9. Descriptors and heaps, and the problem it raises for E4/V3

The reference read answers question 4 with a static patch plan, applied once
at load: the plan is data, not code — a pool of byte swaps, an optional view
block swap, a list of heap shifts, and a list of heap detours, each carrying
the expected original bytes beside the replacement. Installation verifies
before it writes: every expected byte string is read back and compared, and
nothing is written at a site whose bytes were not confirmed; a mismatched site
is skipped and reported, never patched blind. Writes go through a protection
change, then copy, then restore, then an instruction cache flush, all in a
single function that cannot write without the flush. Detours are trampolines
built from the console instruction encoding, with a length check before the
entry is overwritten and a jump back to the original flow. The heap side is a
small interpreter over fixed-size cells of title instructions, used to relocate
pointer stores the console build emits in forms the host cannot replay
directly. Each site is identified by a digest as well as an offset, so the
plan invalidates itself when the title build changes.

Problem for E4/V3: patching blind at an unverified address. The console
address the title bakes into a descriptor is a constant in its code, so the
fix is a verified static patch with a fallback, not a runtime guess.

Test entry for E4/V3: an install with one site whose expected bytes do not
match applies the rest, reports the skipped part, and writes nothing at the
mismatched site. Failure is a patch applied at an unverified address.

What E4/V3 should not adopt: the site table itself. Those offsets belong to
one title build. Our equivalent has to be discovered per build and recorded as
data with its digest, never hard-coded from a reference project.

## 10. What this read does not prove

- No title was run, so no statement here about correctness, frame rate or
  stability is measured. Everything in sections 5 to 9 is "the code is shaped
  this way", not "the approach works".
- The compile gates in section 7 are that project's numbers. Ours need our own
  floors, measured on our own host, and a control run before any claim.
- The cache contract in section 6 is taken as a design input. It has no test
  here yet; the test is that a second run of the same input does not translate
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
