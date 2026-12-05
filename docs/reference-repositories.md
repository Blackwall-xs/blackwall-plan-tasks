# Reference repositories

The third-party projects Blackwall keeps as design input: what each one is, why
we hold it, the licence it is under, and where its shared archive lives. All of
them are read under the rule in
[ADR 0002](adr/0002-third-party-reference-material.md): cite, never copy. A
reference is a data point for our own decisions, never a specification, and
none of these projects is part of Blackwall's code, history or releases. The
licences below were read from each project's own licence file, and the table
follows the licence audit where the audit corrects a project's README.

| Project | What it is | Licence | What we take from it | Archive |
|---|---|---|---|---|
| `anyps5` - [boykopovar/AnyPS5](https://github.com/boykopovar/AnyPS5) | A high-level-emulation reimplementation of a console API set in C++, not an Xbox project. | `GPL-2.0-only` | Prior art for RDNA2 to SPIR-V shader work, and for the shape of a large console-API stub library. Cannot be combined with our GPL-3.0-or-later code, so it is readable and never copyable. | [anyps5](https://drive.google.com/open?id=1nWPDGt-j1x0Fxx06coGNsjgcVEfNk6h2) |
| `jaxe-amd` - jaxe v2026.12.03.1, no upstream repository (binary release) | A compatibility layer tuned for stable frame pacing, shipped as a binary release with no source for its executable. | `GPL-3.0` (bare GPLv3 in the licence file; no later-version election) | D3D12 device, queue and present patterns, frame pacing, and the structure of a launcher script that starts a title through a proxy set. | [jaxe-amd](https://drive.google.com/open?id=1i3CnR6jVzjdPKyG7jC__g2urF_NMhdxN) |
| `larp` - [gamingwithhomie/larp](https://github.com/gamingwithhomie/larp) | A community fork of a Windows runner, a Rust workspace with replacement HLSL shaders. | `GPL-3.0-or-later` | The runtime contract and diagnostics for N1: startup validation that names the folders it looked for, an observable pipeline gate before input is accepted, and a driver shader-heap ceiling treated as a named failure. Level C. | [larp](https://drive.google.com/open?id=1tbOWv-R4P6WwmPKy09Mav51_boDYW0kv) |
| `larp-amd` - [iceboerg00/larp-amd](https://github.com/iceboerg00/larp-amd) | The same community fork retuned for AMD Radeon, with a larger replacement shader set. | `GPL-3.0-or-later` | Host-interface material the larp note does not carry: a buffer view past the first 4 GiB, view-heap size as a shader-side contract, wave width as a probed host fact, driver-ordering workarounds, and a reasoned per-program decline. Level C. | [larp-amd](https://drive.google.com/open?id=1r3ZQuK464fkK41bCVyjAI5vqF9E5qgP8) |
| `leekvi-native-fonte` - Leek VI Native, no upstream repository (source drop) | A from-scratch C set of replacement libraries for a console title on Windows. | `GPL-3.0-or-later` | D3D12 proxy patterns, console address mapping, frame pacing, DirectStorage file and queue handling, and a build and test harness driven by environment switches. | [leekvi-native-fonte](https://drive.google.com/open?id=1iqgefwquo-gmAAsd-G2IhPDmYxnW9_PK) |
| `leila` - [tshadofr/Leila](https://github.com/tshadofr/Leila) | A Rust engine plus a Tauri launcher, offered as a base engine for other runners. | `GPL-3.0-or-later` | Cache and fingerprint design, a VEH guard around driver compilation, a file-backed XMem with `GetWriteWatch`, evidence for static CBV patching, and a GFX10 opcode table used as a checklist. | [leila](https://drive.google.com/open?id=1bKMCIDyg1DfpeI-mTg7ANwPhCxnOMqN9) |
| `percystar` - [rpatty-dev/PercyStar](https://github.com/rpatty-dev/PercyStar) | Rust tooling for one proprietary engine's asset and shader formats. | `LicenseRef-PercyStar-Non-Commercial-1.2` - bespoke, non-commercial, revocable; not an OSI licence and not SPDX | Useful as a format map only. Nothing here may be copied, and nothing here may be used in anything commercial. | [percystar](https://drive.google.com/open?id=1-MJ5ZsiabMQI2vJoMe_F9r_X1V3fu3mN) |
| `rdna2-conformance` - [alexdeliu/rdna2-conformance](https://github.com/alexdeliu/rdna2-conformance) | MIT probes and a result matrix showing AMD driver miscompiles that appear only in translator-emitted DXIL while the same HLSL passes. | `MIT` | Six DXIL shapes V1 must carry test vectors for, and the oracle method that produced them. Its binary vectors are derived from GPL-2.0-only code and may not be vendored. Level C. | [rdna2-conformance](https://drive.google.com/open?id=1K2sqasTiOHjcc66weyY3ER6USEvITTuO) |
| `revictory-rdna3` - [VGLALALA/ReVictory-RDNA3](https://github.com/VGLALALA/ReVictory-RDNA3) | A Rust fork of a runner, retuned for one RDNA 3 card family, with hand-written DXIL emission and a differential oracle. | `GPL-3.0-or-later` | A wave-size decision procedure (V1), DXIL emission with unproven passes off by default (V1), the translation cache key (V1/N3), a software page table for streamed memory (N4/V2), and lazy pipelines with a library and a usage list (N3/V4). Level C. | [revictory-rdna3](https://drive.google.com/open?id=1YWPBWqAFsaXi-W-UwkoZMLZDD3XEkR5R) |
| `scarlett-layer` - [jadeowaowa/scarlett-layer](https://github.com/jadeowaowa/scarlett-layer) | A C++ and CMake compositor layer covering one commercial title's graphics path. | `Apache-2.0` | The thin-linear 8x8 Morton detiler and the 64 KiB micro-tile geometry as reimplementable arithmetic, present as a per-plane copy into a host DXGI flip-discard swapchain with its three silent assumptions (the V4 present contract), and a differential oracle for V1. Level C. | [scarlett-layer](https://drive.google.com/open?id=1dWQJ80j989FVTvwwhbaL5w3bToKO61ky) |
| `sdl-d3d12x` - [libsdl-org/SDL](https://github.com/libsdl-org/SDL) | Upstream SDL3, held as a sparse checkout of its Direct3D 12 render backend only. | `Zlib` | The D3D12 render backend as a shape reference, and one API surface our docs cite. | [sdl-d3d12x](https://drive.google.com/open?id=1YHBKKIzucRbthdU0rNmtUYM2t3j-OCZM) |
| `silicon-rans` - [microsoft/silicon-rans](https://github.com/microsoft/silicon-rans) | One Microsoft Verilog code sample plus repository boilerplate. | `MIT` | The multiply unit other projects in this set credit: a primary source for the RDNA2 minimisation circuit. | [silicon-rans](https://drive.google.com/open?id=1yXAnNnO9x9KUOh2hZqTj_eFTqlTUhb5J) |
| `victory-xmem` - [lobomfz/VIctory-xmem](https://github.com/lobomfz/VIctory-xmem) | The same runner family taken to Linux with a patched RADV that maps title memory into the GPU. | `GPL-3.0-or-later` | The D3D12 half for N4/V2: a heap opened over the title's own pages, a pagefile-section page store, a 64 KiB dirty ledger, and the placed-then-copy ladder. The Linux and RADV half does not transfer to Windows. Level C. | [victory-xmem](https://drive.google.com/open?id=1URhGe_z5qnmdGhJeb26Bo_qYGaSuBXtE) |
| `vkd3d-proton` - [HansKristian-Work/vkd3d-proton](https://github.com/HansKristian-Work/vkd3d-proton) | D3D12 over Vulkan, for Windows and Linux, held as a partial checkout without its submodules. | `LGPL-2.1-or-later` | The closest maintained implementation of D3D12 semantics outside Microsoft: a shape reference for the translation layer and for descriptor and root-signature handling. Cannot be mixed into GPL-3.0-or-later code. | [vkd3d-proton](https://drive.google.com/open?id=10mGzybH-fp6IgCWXIIlzYbGtZqQAVeuu) |
| `xbox-emulator` - [omonkeyz/xbox-emulator](https://github.com/omonkeyz/xbox-emulator) | A Rust workspace emulator, a continuation of an earlier project whose base was never licensed. | `GPL-3.0-or-later` (asserted over that unlicensed inherited base) | The measurement language for our denominators: a library and export count with a written denominator rule, one export surface per library feeding both the build-time router and a published report, a post-build export-table check, and a two-axis status model with a self-testing coverage generator. Level C. | [xbox-emulator](https://drive.google.com/open?id=1ybCkQWBU2bWDyywNc8AeEULBsNQ6cYJd) |
| `xportpc` - [Its3rr0rsWRLD/XPortPC](https://github.com/Its3rr0rsWRLD/XPortPC) | A C++20 and CMake reimplementation project with a large Python test suite, forked from an upstream that now answers HTTP 451. | `MIT` | A per-form bit-exact oracle (CPU reference against GPU, with references that must fail); a pre-run import classifier with a six-class vocabulary, a per-library matrix and a nine-check preflight, as the input for N2's post-run report; a loader pair where every route and every miss carries a label; and two V1 findings. Level C. | [xportpc](https://drive.google.com/open?id=1DfmS0PoRAMssXiTMa8_1PP-1bix4n5XB) |
| `xsemu` - [zortos293/XSEmu](https://github.com/zortos293/XSEmu) | A Rust workspace emulator for the same console generation. | `GPL-3.0` (the licence file is plain GPLv3; the README claims or-later) | Emulator-side reference for the loader and the D3D12 layer. | [xsemu](https://drive.google.com/open?id=1qk2mDuu8EZbmA4EYXgi8rZ-yLYkPJNHn) |
| `xvalkyrie` - [sammwyy/xvalkyrie](https://github.com/sammwyy/xvalkyrie) | A C++20 high-level-emulation and compatibility layer with a long commit history. | `GPL-3.0` | The import-routing ladder written twice: a resolver returning address and provenance, plus a second path that answers the same question from bytes alone for the pre-flight report (N2); host forwarding gated by an allowlist generated from Microsoft's dependency tables, ordinals never forwarded (N2); and the startup contract a manually mapped image needs on Windows (N1). Level C. | [xvalkyrie](https://drive.google.com/open?id=1Awv5zJMn9xDJpLi7PA3mChzqhF6K4jGI) |

Every archive is one zip per project, in its own folder on the shared Drive,
produced from tracked files only: no git history and no build output. Four of
them were built after pruning what the audit flagged, which is why a few
archives are smaller than the checkout they came from. The licence audit that
produced every licence cell above, and that records what each archive must not
contain, is the project's own document, held outside this repository with the
reference checkouts.

## Not shared

`launcher-do-rafa` - [RParagon/Launcher-do-rafa](https://github.com/RParagon/Launcher-do-rafa),
MIT for its own code, is deliberately not archived. It ships packaged save data
for a commercial title and a BitTorrent metainfo for a game-port distribution,
and it vendors third-party GPL components under their own terms. It is a
launcher and ports collection, not runner input, so there is nothing here for
Blackwall to cite and no archive exists.

## How to read a reference note

Each project above has a longer reading note kept beside its checkout, outside
this repository, together with the audit. Read the note before the checkout:
it records the commit read, the candidates with file and line, what does not
transfer, and a verdict.

Every note carries an evidence level, assigned the same way across this
repository:

- **A** - proven. Measured here, with a record that can be repeated.
- **B** - consistent evidence. Someone read the source or the result and a
  second pass re-read what was disputed, but nothing was built, run or diffed
  at the object level.
- **C** - single observation. One source, read once. A candidate at level C
  still needs our own run before it becomes a requirement.

Most notes in this set are level C, and the audit behind the licence table is
level B. Treat an unlabelled claim as a rumour.
