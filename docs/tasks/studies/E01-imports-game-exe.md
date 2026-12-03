---
id: E1
title: Imports of the title executable
track: study
stage: 1
status: open
issue: 0
blocked_by: []
requires_gates: []
feeds_gates: []
repo: blackwall-private
files: [docs/re/imports-game-exe.md]
profile: [RE]
adrs: []
---

# E1 - Imports of the title executable

## What to build

A reverse engineering report listing every import of the title executable (Xbox Series build), separating native Windows functions from those coming from console libraries. The report goes in `docs/re/imports-game-exe.md` with evidence level A/B/C.

## Scope

**In scope:**
- List every import of the executable
- Classify each import: native Windows vs console library
- For each console library, list the functions and their known parameters
- Evidence level for each finding

**Out of scope:**
- Implement any of the console libraries (that is a core task, stage 3)
- Download or distribute game files
- Extracted data in this task file. Import counts, library names and any
  other table taken from the binary are game data under `AGENTS.md` section
  4, so this file holds scope only (decision taken in review of PR #2). What
  the report itself records, and how, is decided in the PR that writes
  `docs/re/imports-game-exe.md` and reviewed against that same rule.

## Acceptance criteria

- [ ] Report in `docs/re/imports-game-exe.md` with the complete import list
- [ ] Each import classified as Windows or console
- [ ] Evidence level (A/B/C) assigned to each console DLL group
- [ ] The report cites the command used to extract the import table (e.g. `dumpbin /imports`)

## Outcome

(filled by the PR that closes the task: what was proven, with numbers, and the next step)
