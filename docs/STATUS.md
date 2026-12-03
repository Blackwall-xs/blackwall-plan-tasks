# STATUS

The current measured state. A number that changes this state goes here in
the same PR that produced it. Dated entries, newest first.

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
- No CI yet (Shard owns it). No gates defined yet. No tasks defined yet.
- Licence: GPL-3.0-or-later, org-wide, so any future derivation from the
  XCL ecosystem is compliant from day one.
- Task board: [github.com/orgs/Blackwall-6/projects/1](https://github.com/orgs/Blackwall-6/projects/1).
- Branch protection on `main` is not enforceable on GitHub (private repo,
  org free plan); the rule is review-only until the org upgrades to GitHub
  Pro.
