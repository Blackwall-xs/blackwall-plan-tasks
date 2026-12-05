# docs

The map of every document in this repository.

| Path | What it is |
|---|---|
| [`../PLAN.md`](../PLAN.md) | The master plan: goal, stages, gates, task index |
| [`STATUS.md`](STATUS.md) | The current measured state, updated by PRs that change it |
| [`language-choice-rust-vs-cpp.md`](language-choice-rust-vs-cpp.md) | The language decision record, with evidence |
| [`xmem-identity-conditions.md`](xmem-identity-conditions.md) | The three conditions XMem identity depends on, and the system-memory limit of the existing-heap rung (N4) |
| [`tasks/`](tasks/README.md) | Task files, one per task, closed scope |
| [`adr/`](adr/README.md) | Architecture decision records |
| [`re/`](re/) | Reverse-engineering findings, with A/B/C evidence levels |
| [`reference-analysis-jaxe-amd.md`](reference-analysis-jaxe-amd.md) | Plan for reading a third-party reference build, without game data |
| [`reference-repositories.md`](reference-repositories.md) | The third-party reference repositories: what each is, its licence, what we take from it and where its archive is |

## Rules that live across these folders

- Scope changes are PRs, reviewed like code.
- A finding without an evidence level is a rumour; label it A (proven), B
  (consistent evidence) or C (single observation).
- The PR that closes a task fills the task file's "Outcome" section.
