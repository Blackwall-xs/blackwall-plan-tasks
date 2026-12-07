# tools

| Tool | What it does |
|---|---|
| [`task.ps1`](task.ps1) | The task system: `list [-Json]`, `doctor`, `claim <ID\|#number> [-Branch <b>] [-Files "a,b"] [-Force]`, `update <ID\|#number> -Note "..."`, `release <ID\|#number> -Reason "..."`, `help`. Talked to with `pwsh tools/task.ps1 ...`. |
| [`check-gates.ps1`](check-gates.ps1) | The local gates G1-G3 (hygiene, docs and tasks, script syntax). The same script runs in CI; see AGENTS.md section 6. Talked to with `pwsh tools/check-gates.ps1`. |

The task script talks to GitHub through `gh` and only touches live state
(issue assignees, labels, comments). Scope changes always go through a PR to the
task file; the script never edits `docs/tasks/`.

Written clean-room for this org. It is intentionally smaller than the
tooling it mirrors: features land when a task needs them.

## task.ps1 in practice

- `<ID>` is the task ID from the issue title (`E1`, `N5`). `#51` or `51`
  addresses the issue by number, which is the only way in when a title does not
  follow `<ID> - <name>`. `doctor` lists those titles.
- `claim` refuses a task that is already claimed, already `in-progress`, or
  still `blocked`; `-Force` overrides each of those and is for taking over a
  lapsed claim. With no `-Branch` it uses the current git branch.
- `release` unassigns every assignee, not only the caller, and puts the task
  back to `ready`; releasing someone else's claim needs `-Force`.
- `claim`, `update` and `release` accept `-WhatIf`, which prints what would
  change and writes nothing. That is how the script is tested against a live
  repository.
- The repository defaults to `Blackwall-xs/blackwall-plan-tasks`; set
  `BLACKWALL_TASK_REPO=owner/repo` to point the script at a scratch repository.

## check-gates.ps1 in practice

- G1 fails on a personal or machine-tied path: a user-profile directory under
a drive letter, this workspace's root, a project root on another drive, a UNC
share, a WSL mount, or a profile environment variable. It also fails on a
binary or game-asset extension. The message quotes the rule name and the start
of the match. `AGENTS.md` and the gate script itself are exempt, because they
contain such paths on purpose.
- G2 fails on a task file with a missing front-matter key, a `status` outside
  `open|done|dropped`, an `id` that does not match its file name, a `track` that
  does not match its folder (`study` lives in `studies/`, `poc` in `pocs/`), an
  issue number in the title that does not match the `issue:` field, and on a
  markdown link that does not resolve. Links inside inline code and inside
  fenced code blocks are not checked.
- A task title may carry its issue number as a trailing `#<number>`
  (`title: Device D3D12.X console vtable #11`), and it may carry none at all
  (`title: PE loader and import routing`); both shapes pass. When a number is
  there, G2 requires it to equal `issue:`, because a stale number points a
  reader at an issue that does not exist or, worse, at an unrelated one. Only
  the trailing number counts: a `#` anywhere else in a title is prose (`C#`).
  `issue: 0` is the template's placeholder and skips the comparison.
- G3 parses every tracked `*.ps1`, not only those in `tools/`.
