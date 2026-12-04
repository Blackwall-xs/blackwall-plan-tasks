---
id: E6
title: RDNA2 to DXIL shader translator #15
track: study
stage: 1
status: open
issue: 15
blocked_by: [E2, E4]
requires_gates: []
feeds_gates: []
repo: blackwall-private
files: [docs/re/shaders-rdna2-dxil.md]
profile: [RE, GPU]
adrs: []
---

# E6 - RDNA2 to DXIL shader translator

## What to build

A reverse engineering report documenting the Xbox Series RDNA2 shader container format, how they are compiled, and what is needed to translate them to DXIL (the format used by PC via DXC). The report goes in `docs/re/shaders-rdna2-dxil.md` with evidence level.

## Scope

**In scope:**
- Document the RDNA2 shader container format
- Document how the game loads and uses shaders
- RDNA2 -> DXIL translation proposals

**Out of scope:**
- Implement the shader translator (core task, stage 2 PoC)
- Download or distribute game shaders

## Acceptance criteria

- [ ] Report in `docs/re/shaders-rdna2-dxil.md`
- [ ] Shader format documented
- [ ] Evidence level assigned

## Outcome

(filled by the PR that closes the task)
