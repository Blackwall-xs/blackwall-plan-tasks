# STATUS

The current measured state. A number that changes this state goes here in
the same PR that produced it. Dated entries, newest first.

## 2026-12-06 - N4 merged

- N4 - XMem memory mapping integration (#33) is done: Blackwall-6/blackwall-core#29 merged by the owner at merge commit `01bd66f5` (head `6f543f5`, base `main` `dc2b113`) on 2026-12-06. CI green (4 jobs), ctest 33/33 on `6f543f5`, 30 consecutive `test_xmem_mapping` runs with 0 failures, gates G1-G3 PASS. Task file `docs/tasks/core/N04-xmem-memory-mapping.md` status open -> done; PLAN.md row N4 open -> done. Next in the N4 stack: #40 -> #48 -> #42, each retargeted to `main` after the previous merge.

## 2026-12-05 - board states and task index

- Board: the project field has five states (Ready, In Progress, Blocked,
  Needs maintainer, Done) and every issue of this org is an item on it. 20
  issues were off the board before today, five of them because nothing adds
  an issue to the project automatically.
- Drift: five items disagreed with their issue labels (three tasks labelled
  `in-progress` sat in `Todo`, one in `Todo` while `ready`). The issue label
  is the source of truth and the mapping is written once, in
  [`docs/tasks/README.md`](tasks/README.md#board-states).
- Board scope: the project now carries the tasks of `blackwall-core` as well.
  Those 14 tasks live only in that repo, outside `PLAN.md` section 8 and
  without task files here.
- Task index: the E1 row of `PLAN.md` pointed at issue #1 instead of #10.

## 2026-12-04 - CI, gates, and tasks live

- CI: Stage 0 CI workflow and G1-G3 gate checks merged via PR #3
  (`.github/workflows/ci.yml` + `tools/check-gates.ps1`).
- Gates: G1 (hygiene), G2 (docs-and-tasks), G3 (scripts) defined in
  `PLAN.md` section 5 and running on every PR and push to `main`.
- Tasks: E1-E6 study tasks defined with GitHub issues #10-#15, all task
  files linked via PR #16. E1 in-progress; E2-E6 ready.
- Team: MarcosJava24 added as third maintainer (PR #8).
- Core repo: `Blackwall-6/Blackwall` created (C++20/CMake, GPL-3.0-or-later).

## 2026-12-03 - governance and language

- Governance: both maintainers may merge their own PR after review (previously
  nobody merged their own PR). Push to `main` remains disallowed; everything
  goes through a PR.
- Language: core is C++ by default (ScarlettX base), reversing the 2026-12-02
  "Rust by default" decision (ADR 0001).

## 2026-12-02 - foundation

- Org `Blackwall-6` created; this repo is its first.
- Language decision made: C++ is the default core language, adapted from the
  existing C++ codebase ScarlettX (ADR 0001, 2026-12-03), reversing the
  2026-12-02 "Rust by default" decision recorded in
  [`docs/language-choice-rust-vs-cpp.md`](language-choice-rust-vs-cpp.md)
  (now superseded). Any per-component language exception requires a
  measurement.
- Task system in place: `docs/tasks/`, `tools/task.ps1`
  (`list`, `claim`, `update`, `release`).
- Licence: GPL-3.0-or-later, org-wide, so any future derivation from the
  XCL ecosystem is compliant from day one.
- Task board: [github.com/orgs/Blackwall-6/projects/1](https://github.com/orgs/Blackwall-6/projects/1).
- Branch protection on `main` is not enforceable on GitHub (private repo,
  org free plan); the rule is review-only until the org upgrades to GitHub
  Pro.
