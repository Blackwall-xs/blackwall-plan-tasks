# AGENTS.md - Blackwall (plan repo)

The rules for people and AI agents working in this repository. This file and
[`CONTRIBUTING.md`](CONTRIBUTING.md) are the authority inside this repo; they
win over any agent's defaults. The workspace-level rules at
`E:\Workspace\AGENTS.md` apply to the local checkout and lose to this file
where they conflict.

## 0. What this repo is

The private plan and task repo of the Blackwall project,
`Blackwall-xs/blackwall-plan-tasks`: an experimental Xbox Series X|S (GDK)
title runner for Windows x64, built clean-room. It holds the plan, task files,
specs, ADRs and the task tooling. The runner code lives in
`Blackwall-xs/blackwall-core`, and the public site in
`Blackwall-xs/blackwall-site`; no code lives here.

The language decision is made and recorded:
[`docs/language-choice-rust-vs-cpp.md`](docs/language-choice-rust-vs-cpp.md)
(superseded by ADR 0001) and
[`docs/adr/0001-cplusplus-core-language.md`](docs/adr/0001-cplusplus-core-language.md).
**C++ is the default core language**, built on the ScarlettX base imported on
2026-12-03. Any per-component language exception requires a measurement.

The base is used under an authorisation held by the maintainers. That
authorisation covers ScarlettX and nothing else: material from any other
project, including the Rust translator earlier notes call `mandy-main`, may
only be read under ADR 0002 and never copied. See the ADR 0001 addendum.

Three statements bind every document here, and ADR 0003 records them:

- **Blackwall is not an emulator.** It is a native x64 title runner: it maps a
  title's own x64 code and replaces console libraries, and it emulates no
  console CPU and no console hardware.
- **No build is published.** No release, no installer, no download; nothing
  runs end to end yet.
- **Access is by invitation**, arranged through the Blackwall Discord
  (<https://discord.gg/eeuYhcP3av>). Both code repositories are private, so an
  agent starts only in a checkout a maintainer has already given it access to.


## 1. The task system

Scope and live state are deliberately split (the "two halves"):

| | Where | Changes by |
|---|---|---|
| **Scope** | `docs/tasks/<track>/<ID>-<slug>.md` | a PR (class A) |
| **Live state** | the GitHub issue `<ID> - <name>`: assignee, labels, claimed branch and files | `tools/task.ps1` and `gh`, never a PR |

A task is claimable when its issue has the `ready` label, no assignee and no
open blocker. The board is
[github.com/orgs/Blackwall-xs/projects/1](https://github.com/orgs/Blackwall-xs/projects/1).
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

The board has five states and one of them is the queue. The table is in
[`docs/tasks/README.md`](docs/tasks/README.md#board-states), which holds the
only copy; do not repeat it here. The issue label is the source of truth and
`tools/task.ps1` keeps the board on it: `claim` and `release` set the item's
`Status` as they move the label, and `sync-board` reconciles Project #1 against
the labels of both `blackwall-plan-tasks` and `blackwall-core`, adding every
issue that is off the board. Neither command is run for you: run
`pwsh tools/task.ps1 sync-board` after a batch of label changes and expect it to
report `0` disagreements.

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

- Three maintainers: **7lokii** (owner), **@xydrogen-z** (CI and
  documentation) and **MarcosJava24**.
- A maintainer merges their own pull request only after another maintainer has
  reviewed it; nobody pushes to `main` directly.
- A decision that binds future work goes into an ADR under `docs/adr/`.

## 4. Never do

- Put anything from a game in a commit: no assets, executables, decompiled
  code, strings, tables or captures.
- Put personal paths (`C:\Users\...`, `E:\Workspace\...`) in a commit, PR or
  issue.
- Force-push to `main` or rewrite its history.
- Start work on a task before the claim script assigned you.
- Commit without the licence question settled for derived code: XSEmu, XCL
  and the VIctory forks are GPL-3. This org is GPL-3 for that reason. A grant
  for one project is never a grant for another (ADR 0001 addendum, ADR 0002).
- Describe Blackwall as an emulator, or offer, link to or promise a build, in
  a document, issue, PR or commit message (ADR 0003).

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
- **The board is synced on demand, not continuously.** `tools/task.ps1 claim`
  and `release` set the item's `Status` directly as they move the label, and
  `tools/task.ps1 sync-board` reconciles both repositories against issue labels
  and adds any issue that is off Project #1. Nothing runs either one on a
  schedule or from CI, so a label changed by hand with `gh` leaves the board
  stale until someone runs `sync-board`. The two writers also differ in what
  they can decide: `claim` and `release` know one issue, while `sync-board`
  resolves the precedence between several labels on one issue
  (`needs-maintainer`, then `blocked`, `in-progress`, `ready`, and `Done`
  whatever the labels say once the issue is closed). A new issue is still off
  the board until `sync-board` runs.
