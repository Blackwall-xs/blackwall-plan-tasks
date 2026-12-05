# Blackwall (plan repo)

Plan, specs and task tracking for **Blackwall**, an experimental title runner
for Xbox Series X|S (GDK) games on Windows x64, built clean-room by the
Blackwall-6 team.

**This repository is private.** It holds the plan, the task system and the
process documents. Core code lives in its own repository once it starts.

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
| [`docs/STATUS.md`](docs/STATUS.md) | The current measured state |
| [`docs/adr/`](docs/adr/README.md) | Architecture decision records |

## Status

Experimental, pre-code. The org was created on 2026-12-02. See
[`docs/STATUS.md`](docs/STATUS.md).

## Licence

GPL-3.0-or-later, matching the XCL ecosystem this project studies and may
derive from. See [`LICENSE`](LICENSE).
