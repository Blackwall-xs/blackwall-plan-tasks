# Blackwall (plan repo)

Plan, specs and task tracking for **Blackwall**, an experimental title runner
for Xbox Series X|S (GDK) games on Windows x64, built clean-room by the
Blackwall-xs team.

**This repository is private.** It holds the plan, the task system and the
process documents. Core code lives in
[`Blackwall-xs/blackwall-core`](https://github.com/Blackwall-xs/blackwall-core).

**Blackwall is not an emulator.** It maps a title's own x64 code onto the host
CPU and reimplements the console libraries, so no console CPU and no console
hardware is emulated (ADR 0003).

**No build is published.** There is no release, no installer and no download:
nothing runs end to end yet. When a build is published it will be a test build
for invited testers first.

## Method

This project runs on a disciplined, measured method:

- **Scope lives in task files**, one file per task under
  [`docs/tasks/`](docs/tasks/README.md), with a closed scope and acceptance
  criteria.
- **Live state lives on GitHub issues**: assignee, `ready` / `blocked` /
  `in-progress` labels, claimed branch and files.
- **Work goes in by pull request only.** Nobody pushes to `main`.
- **PR classes** A (documents, RE, specs), B (code behind an off switch) and
  C (behaviour on by default) carry different evidence requirements. See
  [`CONTRIBUTING.md`](CONTRIBUTING.md).
- **Three maintainers** (`7lokii`, `@xydrogen-z` and `MarcosJava24`). A
  maintainer merges their own pull request only after another maintainer has
  reviewed it; nobody pushes to `main` directly.
- **Everything is measured** before it becomes a decision. A change without
  a number is an opinion.

## Key documents

| Document | What it is |
|---|---|
| [`PLAN.md`](PLAN.md) | The master plan: goal, stages, task index |
| [`AGENTS.md`](AGENTS.md) | The rules for people and AI agents working here |
| [`CONTRIBUTING.md`](CONTRIBUTING.md) | How to claim a task and land a PR |
| [`docs/tasks/README.md`](docs/tasks/README.md) | How the task system works |
| [`docs/language-choice-rust-vs-cpp.md`](docs/language-choice-rust-vs-cpp.md) | Original language decision (superseded by ADR 0001) |
| [`docs/adr/0001-cplusplus-core-language.md`](docs/adr/0001-cplusplus-core-language.md) | C++ as the default core language (ScarlettX base), accepted |
| [`docs/adr/0003-native-runner-no-published-build.md`](docs/adr/0003-native-runner-no-published-build.md) | Not an emulator, no published build, access by invitation (accepted) |
| [`docs/STATUS.md`](docs/STATUS.md) | The current measured state |
| [`docs/adr/`](docs/adr/README.md) | Architecture decision records |

## Access

Both code repositories are private and entered by invitation. The way in is
the Blackwall Discord (<https://discord.gg/eeuYhcP3av>): join it, say what you
want to work on, and a maintainer sends the invitation. There is no public
issue tracker and no anonymous contribution path. See ADR 0003.

## Status

Experimental, pre-code plan; the core repo holds the runner under
construction. The org was created on 2026-12-02. See
[`docs/STATUS.md`](docs/STATUS.md).

## Licence

GPL-3.0-or-later, matching the XCL ecosystem this project studies and may
derive from. See [`LICENSE`](LICENSE).
