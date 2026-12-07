# How to contribute: branches, pull requests and merge

The rules for the maintainers and any contributor to work on the same plan
without breaking `main`. The task system details live in
[`AGENTS.md`](AGENTS.md); the plan itself is [`PLAN.md`](PLAN.md).

## Before step 0: access, and what this project is

- **Access is by invitation.** Both code repositories are private. The way in
  is the Blackwall Discord (<https://discord.gg/eeuYhcP3av>): join it, say what
  you want to work on, and a maintainer sends the invitation. There is no
  anonymous contribution path (ADR 0003).
- **There is no build to download.** No release, no installer and no
  download; nothing runs end to end yet. What you run is what you build from
  your own checkout (ADR 0003).
- **Blackwall is not an emulator.** It is a native x64 title runner: it maps a
  title's own x64 code and replaces console libraries, and it emulates no
  console CPU and no console hardware (ADR 0003). Write about it that way in
  the PR, in the issue and in the documents.

## 0. First time here? A step-by-step checklist

1. **Read the rules.** Read [`AGENTS.md`](AGENTS.md) and this file. If you
   use an AI agent, tell it to read both first.
2. **Find a free task.** Run `pwsh tools/task.ps1 list`, or look at the
   [task board](https://github.com/orgs/Blackwall-xs/projects/1). A free task has the `ready` label, no assignee and no
   open blocker, and sits in the board's `Ready` column.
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
6. **Check before you push.** Run `pwsh tools/check-gates.ps1` locally
   (G1-G3 gates) before opening or updating a PR, and paste its output
   summary into the PR's "Local gates" section. Hosted CI runs the same
   script via `.github/workflows/ci.yml`.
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
- Start work on a task before the claim script assigned you.
- Describe Blackwall as an emulator, or offer, link to or promise a build, in
  a document, issue, PR or commit message (ADR 0003).
- Treat a permission held for one third-party project as a permission for
  another; the ScarlettX base authorisation covers ScarlettX only, not
  `mandy-main` or anything else (ADR 0001 addendum, ADR 0002).

## If you're stuck

Do not guess. Ask on the task's issue
(`gh issue comment <number> --body "..."`) and add the `needs-info` label if
information is missing. If you need a decision, label the issue
`needs-maintainer` and list the options.

## Board states

The board has five states. The issue label decides the state, and the state is
moved by hand after the label changes. The table is in
[`docs/tasks/README.md`](docs/tasks/README.md#board-states), which holds the
only copy.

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
   Set the state to `Done` and remove the flow labels from the issue.
3. If the PR changed a result or a stage's status, update
   [`docs/STATUS.md`](docs/STATUS.md) in the same PR or right after.
