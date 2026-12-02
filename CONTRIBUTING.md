# How to contribute: branches, pull requests and merge

The rules for two maintainers and any contributor to work on the same plan
without breaking `main`. The task system details live in
[`AGENTS.md`](AGENTS.md); the plan itself is [`PLAN.md`](PLAN.md).

## 0. First time here? A step-by-step checklist

1. **Read the rules.** Read [`AGENTS.md`](AGENTS.md) and this file. If you
   use an AI agent, tell it to read both first.
2. **Find a free task.** Run `pwsh tools/task.ps1 list`, or look at the
   [task board](https://github.com/orgs/Blackwall-VI/projects/1). A free task has the `ready` label, no assignee and no
   open blocker.
3. **Claim it before you write anything.**

   ```
   pwsh tools/task.ps1 claim E1 -Branch e/e1-first-study -Files docs/re/first-study.md
   ```

   On success the script assigns you and adds the `in-progress` label.
   **Do not start until you are assigned.**
4. **Branch.** Create a branch named by the prefix table in
   [`AGENTS.md`](AGENTS.md) section 2 (for example `docs/r1-readme` or
   `fix/board-links`).
5. **One change per PR.** Keep it small (about 400 changed lines of code at
   most). Know your PR class: **A** is a document, study, spec, task file or
   ADR; **B** is code behind a switch that is off; **C** turns a switch on
   by default. Each class needs different evidence before merge.
6. **Check before you push.** There is no hosted CI yet: write
   `n/a: no gates yet in this repo` in the PR's "Local gates" section until
   the first CI task lands.
7. **Open the PR.** Fill in every field of
   [`.github/pull_request_template.md`](.github/pull_request_template.md).
   Say what the change proves and what it does not prove. An empty template
   is sent back.
8. **Answer review.** Push fixes as new commits to the same branch. Do not
   open a second PR for the same change.
9. **Keep the claim alive, or give it back.** Update at least every 7 days
   (`pwsh tools/task.ps1 update <ID> -Note "..."`), or release the task
   (`pwsh tools/task.ps1 release <ID> -Reason "..."`). A claim with no
   update for 7 days lapses.

## Never do

- Put anything from a game in a commit: no assets, executables, decompiled
  code, strings, tables or captures.
- Put personal paths in a commit, PR or issue.
- Force-push to `main`, or rewrite its history.
- **Merge your own PR.** The other maintainer merges it after review. This
  applies to both maintainers; cross review is the whole point.
- Start work on a task before the claim script assigned you.

## If you're stuck

Do not guess. Ask on the task's issue
(`gh issue comment <number> --body "..."`) and add the `needs-info` label if
information is missing. If you need a decision, label the issue
`needs-maintainer` and list the options.

## Commits

- Use your own GitHub identity (preferably the noreply email). Never commit
  with someone else's identity.
- Message in English, like every file of this repository: the first line
  says what changes; the body says why.
- Commits by AI agents carry the model's `Co-Authored-By` line.

## After the merge (whoever merged)

1. If the PR closed a task: close its issue with the PR link, the numbers
   and the next step.
2. Check the board reflects the new state (`pwsh tools/task.ps1 list`); the
   board's issue fields are updated by hand until a task needs automation.
3. If the PR changed a result or a stage's status, update
   [`docs/STATUS.md`](docs/STATUS.md) in the same PR or right after.
