# STATUS

The current measured state. A number that changes this state goes here in
the same PR that produced it. Dated entries, newest first.

## 2026-12-02 - foundation

- Org `Blackwall-VI` created; this repo is its first.
- Language decision made: Rust by default for the core, C++ allowed per
  component with a measurement. Evidence in
  [`language-choice-rust-vs-cpp.md`](language-choice-rust-vs-cpp.md):
  XSEmu Core is Rust, VictoryNative is 257,507 lines of working Rust.
- Task system in place: `docs/tasks/`, `tools/task.ps1`
  (`list`, `claim`, `update`, `release`).
- No CI yet (Shard owns it). No gates defined yet. No tasks defined yet.
- Licence: GPL-3.0-or-later, org-wide, so any future derivation from the
  XCL ecosystem is compliant from day one.
- Task board: [github.com/orgs/Blackwall-VI/projects/1](https://github.com/orgs/Blackwall-VI/projects/1).
- Branch protection on `main` is not enforceable on GitHub (private repo,
  org free plan); the rule is review-only until the org upgrades to GitHub
  Pro.
