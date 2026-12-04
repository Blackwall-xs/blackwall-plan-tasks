---
id: V1
title: RDNA2 to DXIL shader translator proof of concept #16
track: poc
stage: 2
status: open
issue: 26
blocked_by: [E6]
requires_gates: []
feeds_gates: []
repo: blackwall-private
files: [docs/tasks/pocs/V01-shader-translator-poc.md, exp/shader-translator/]
profile: [GPU, RE]
adrs: []
---

# V1 - RDNA2 to DXIL shader translator proof of concept

## What to build

A minimal proof of concept implementing the first translation option recommended by E6: RDNA2 shader container → typed IR → HLSL → DXC → DXIL. The PoC reads a public RDNA2 shader container (no game data), decodes the container chain (DXBC → DXIL/`NOBC` → XDAT → XBCH → FSSM), emits typed IR, lowers to HLSL, and compiles with DXC to DXIL. Success is measured by a DXC-compiled DXIL blob that loads on a PC D3D12 device without validation errors.

## Scope

**In scope:**
- Container decoder for the public RDNA2 shader chain (no title binaries)
- Typed IR representation of RDNA2 shader operations
- IR → HLSL emitter
- DXC invocation to produce DXIL
- Validation that the DXIL blob loads on a PC D3D12 device (create shader, no validation errors)
- Metrics: translation time, DXIL size, instruction count

**Out of scope:**
- Full RDNA2 instruction coverage (only the subset needed for the PoC)
- Shader execution or rendering (that is stage 3 core)
- Game shader containers (only public samples/documentation)

## Acceptance criteria

- [ ] Container decoder reads a public RDNA2 shader container without errors
- [ ] Typed IR represents all decoded operations
- [ ] HLSL emitter produces compilable HLSL from the IR
- [ ] DXC compiles the HLSL to a valid DXIL blob
- [ ] DXIL blob loads on a PC D3D12 device (create shader succeeds, no validation errors)
- [ ] Metrics recorded: translation time, DXIL size, instruction count
- [ ] No game data accessed or included

## Outcome

(filled by the PR that closes the task)
