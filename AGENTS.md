# AGENTS.md - Blackwall (plan repo)

The rules for people and AI agents working in this repository. This file and
[`CONTRIBUTING.md`](CONTRIBUTING.md) are the authority inside this repo; they
win over any agent's defaults. The workspace-level rules at
`E:\Workspace\AGENTS.md` apply to the local checkout and lose to this file
where they conflict.

## 0. What this repo is

The private plan and task repo of the Blackwall project: an experimental
Xbox Series X|S (GDK) title runner for Windows x64, built clean-room. It
holds the plan, task files, specs, ADRs and the task tooling. Core code gets
its own repository when it starts; until then, no code lives here.

The language decision is made and recorded:
[`docs/language-choice-rust-vs-cpp.md`](docs/language-choice-rust-vs-cpp.md)
(superseded by ADR 0001) and
[`docs/adr/0001-cplusplus-core-language.md`](docs/adr/0001-cplusplus-core-language.md).
**C++ is the default core language**, adapted from the existing C++ codebase
ScarlettX. Any per-component language exception requires a measurement.

## 1. The task system

Scope and live state are deliberately split (the "two halves"):

| | Where | Changes by |
|---|---|---|
| **Scope** | `docs/tasks/<track>/<ID>-<slug>.md` | a PR (class A) |
| **Live state** | the GitHub issue `<ID> - <name>`: assignee, labels, claimed branch and files | `tools/task.ps1` and `gh`, never a PR |

A task is claimable when its issue has the `ready` label, no assignee and no
open blocker. The board is
[github.com/orgs/Blackwall-6/projects/1](https://github.com/orgs/Blackwall-6/projects/1).
Claim it before writing anything:

```
pwsh tools/task.ps1 claim E1 -Branch e/e1-first-study -Files docs/re/first-study.md
```

The script assigns you, adds `in-progress`, removes `ready` and posts the
claim block on the issue. **Do not start before you are assigned.** One
task, one owner.

Keep the claim alive: post progress with `pwsh tools/task.ps1 update <ID> -Note "..."`
at least every 7 days. A claim with no update for 7 days lapses and a
maintainer may release it. If you stop, release it:
`pwsh tools/task.ps1 release <ID> -Reason "..."`.

### Board states

The board has five states and one of them is the queue:

| Board state | When it holds | Issue label |
|---|---|---|
| `Ready` | free to claim: no assignee, no open blocker | `ready` |
| `In Progress` | someone is assigned and working | `in-progress` |
| `Blocked` | waits on a dependency or an unanswered question | `blocked` |
| `Needs maintainer` | a maintainer decision is required first | `needs-maintainer` |
| `Done` | closed with the merging PR linked | none, the issue is closed |

The issue label is the source of truth; the board state follows it. A closed
issue is `Done` whatever its labels said, so the flow labels are removed when
the issue closes. The project is org-level and holds items from this repo and
from `Blackwall-6/blackwall-core`; the Repository column says which.

## 2. Branches and pull requests

- **Nobody pushes to `main`.** Everything goes in through a PR.
- **One change per PR**, small (about 400 changed lines of code as a
  reference). Do not mix refactoring with behaviour changes.
- Branch prefixes:

| Prefix | For what |
|---|---|
| `e/` | study / reverse engineering task |
| `v/` | proof of concept behind a switch |
| `n/` | core code, once the core repo exists |
| `m/` | bench and measurement |
| `fix/` | defect fix |
| `docs/` | documentation only |
| `wip/` | paused, not compiled or not tested work |
| `exp/` | closed experiment, kept as a reference, never merged |

- Large implementations get their own working branch and land in small
  stages, each stage its own PR.

### PR classes

| Class | What it is | What it needs to merge |
|---|---|---|
| **A** | document, study, spec, task file, ADR | review by the other maintainer; the template filled in |
| **B** | code behind a switch that is off | review + the PoC's own metric + what it proves and does not prove |
| **C** | behaviour on by default, or behaviour change without a switch | review + an A/B measurement against a control from `main` on the same machine |

The PR template is filled in completely. A PR with an empty template is sent
back.

## 3. Governance

- Three maintainers: **7lokii** (owner), **Shard** (CI and documentation)
  and **MarcosJava24**.
- All maintainers merge. Any maintainer may merge their own PR after review
  by another maintainer.
- A decision that binds future work goes into an ADR under `docs/adr/`.

## 4. Never do

- Put anything from a game in a commit: no assets, executables, decompiled
  code, strings, tables or captures.
- Put personal paths (`C:\Users\...`, `E:\Workspace\...`) in a commit, PR or
  issue.
- Force-push to `main` or rewrite its history.
- Start work on a task before the claim script assigned you.
- Commit without the licence question settled for derived code: XSEmu, XCL
  and the VIctory forks are GPL-3. This org is GPL-3 for that reason.

## 5. Records

- A decision goes into an ADR (`docs/adr/`).
- A measured result goes into `docs/STATUS.md`.
- A reverse-engineering finding goes into `docs/re/`, with an A/B/C evidence
  level.
- The PR that closes a task sets `status: done` and fills the task file's
  "Outcome" section.
- A new or sharpened term goes into [`GLOSSARY.md`](GLOSSARY.md).

## 6. Local gates

Run `tools/check-gates.ps1` (`G1`–`G3`, defined in [`PLAN.md`](PLAN.md) section 5) before opening or updating a PR, and paste its output summary into the PR's "Local gates" section. Hosted CI runs the same script on every pull request and push to `main`. A PR without a pasted gate summary is sent back.

## 7. Known gaps

- **Branch protection is not enforced on GitHub**: this is a private repo on
  the org's free plan, and GitHub requires GitHub Pro for branch rules on
  private repositories. The `main is sacred` rule is enforced by review only
  until the org upgrades or the repo goes public.
- The board is not auto-synced by `tools/task.ps1`; issue labels are the
  source of truth and the board state follows by hand. Nothing adds a new
  issue to the project automatically either, so a task can sit off the board
  until someone adds it.
