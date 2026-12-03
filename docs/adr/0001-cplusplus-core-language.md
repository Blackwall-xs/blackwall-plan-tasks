# 0001 - C++ as core language (ScarlettX base)

Date: 2026-12-03
Status: accepted

## Context

The original language decision (docs/language-choice-rust-vs-cpp.md, 2026-12-02)
set Rust as the default for Blackwall's core, citing XSEmu Core and VictoryNative
as Rust reference implementations. Shard (issue #4) proposes reversing this
decision to adopt C++, starting from an existing working C++ codebase
(ScarlettX) rather than building from scratch in Rust.

Arguments for C++:

- ScarlettX is already a working C++ (CMake) Xbox Series X|S HLE runner:
  26/26 synthetic tests passing, 281/422 tracked functions (269 exports) across
  PE64 loading, xgameruntime, d3d12_xs, xg_xs, AcpHal, dstorage_xs,
  GameInput, XAudio2_9, Bink2/FSR, libHttpClient/XCurl; verified hardware-GPU
  in-game runs on real titles (~110-140 fps). Rebuilding in Rust would cost
  months with no runtime gain.
- Native x64 PE32+ titles interact directly with Windows/GDK C++ headers, COM
  vtables (QueryApiImpl, ID3D12Device, IXAudio2), and raw struct/memory
  layouts. C++ consumes d3d12.h, DXC, DirectXMath, and hooking libraries
  directly - no bindgen maintenance, no windows-rs wrapper gaps, no unsafe FFI
  boundary at every vtable slot and hook.
- RE/game-hacking tooling and emulator contributors (xemu, xenia, RPCS3) are
  C++-first; if the people writing the core think in C++, their C++ beats their
  Rust.
- language-choice-rust-vs-cpp.md itself says "never rewrite working code."

Arguments against (noted but outweighed):

- Memory safety in injected code: Rust's safe subset removes use-after-free
  and buffer overrun classes. C++ requires care and auditing.
- Ecosystem: XCL, VictoryNative and community runners are Rust across the
  board; a Rust Blackwall can diff against them.

## Decision

- **Adopt C++ as Blackwall's core language**, reversing the 2026-12-02
  "Rust by default" decision.
- **Adapt ScarlettX as the starting base** for the dedicated core repository
  under Blackwall-6 (GPL-3.0-or-later), rather than building a new core from
  scratch.
- **Keep Blackwall-private** for specs, tasks, gates (G1-G3) and PR classes
  A/B/C, as before.
- **Map ScarlettX's existing findings into Stage 1 studies (E01-E06)**.
- Any future per-component language choice (e.g. a component in Rust talking
  to the C++ core over a C ABI) must carry a measurement, per the plan's
  existing gate rule.

## Consequences

- docs/language-choice-rust-vs-cpp.md is superseded: its "Rust is the default"
  decision is reversed; C++ becomes the default, with per-component exceptions
  allowed only with measurement.
- PLAN.md §6 is updated: core repo language is C++, not "decided when created."
- New core repository will be created under Blackwall-6 when development starts
  (after Stage 1 studies close).
- The Rust safety argument no longer applies to the core; injected-code safety
  in C++ must be handled through careful code and auditing instead.
