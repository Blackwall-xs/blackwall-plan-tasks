---
id: E5
title: XMem and console physical memory #14
track: study
stage: 1
status: open
issue: 14
blocked_by: [E1]
requires_gates: []
feeds_gates: []
repo: blackwall-private
files: [docs/re/xmem-memoria-fisica.md]
profile: [RE]
adrs: []
---

# E5 - XMem and console physical memory

## What to build

A reverse engineering report documenting how the console XMem allocates physical pages, how the game treats game memory as GPU memory, and how to map game memory addresses to PC resources. The report goes in `docs/re/xmem-memoria-fisica.md` with evidence level.

## Scope

**In scope:**
- Document physical page allocation by XMem
- Document the "game memory = GPU memory" problem
- Address mapping proposals

**Out of scope:**
- Implement XMem (core task)

## Acceptance criteria

- [ ] Report in `docs/re/xmem-memoria-fisica.md`
- [ ] Physical page allocation documented
- [ ] Evidence level assigned

## Outcome

(filled by the PR that closes the task)
