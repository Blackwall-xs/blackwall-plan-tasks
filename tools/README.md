# tools

| Tool | What it does |
|---|---|
| [`task.ps1`](task.ps1) | The task system: `list`, `claim <ID> -Branch <b> [-Files "a,b"]`, `update <ID> -Note "..."`, `release <ID> -Reason "..."`. Talked to with `pwsh tools/task.ps1 ...`. |

The script talks to GitHub through `gh` and only touches live state (issue
assignees, labels, comments). Scope changes always go through a PR to the
task file; the script never edits `docs/tasks/`.

Written clean-room for this org. It is intentionally smaller than the
tooling it mirrors: features land when a task needs them.
