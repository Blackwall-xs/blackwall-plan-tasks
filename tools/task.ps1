<#
.SYNOPSIS
The task system of Blackwall-xs/blackwall-plan-tasks: live state on the task
issues, never a pull request.

.DESCRIPTION
Scope lives in docs/tasks/<track>/<ID>-<slug>.md and changes by PR. Live state
lives on the GitHub issue "<ID> - <name>" as the assignee, the state label and
the comments, and changes only through this script (or gh by hand).

Commands
  list [-Json]                    every open task issue and its live state
  doctor                          read-only: live state against docs/tasks/
  claim <ID|#number> [-Branch <branch>] [-Files "a,b"] [-Force]
                                  assign yourself, label in-progress, post the
                                  claim block and move the board item to
                                  In Progress
  update <ID|#number> -Note "..."  post a progress note (keeps the claim alive)
  release <ID|#number> -Reason "..."
                                  give the task back: unassign, back to ready
                                  and move the board item to Ready
  sync-board                      add every issue of both repositories to the
                                  org project board and set each item's Status
                                  from the issue state and labels
  help                            this text

<ID> is the task ID in the issue title ("<ID> - <name>", for example
"E1 - Device D3D12.X console vtable"). "#12" or "12" addresses the issue by
number, which is the only way in when a title does not follow "<ID> - <name>".

claim, update, release and sync-board accept -WhatIf: they print what would
change and write nothing. That is how the script is tested against a live
repository.

claim, release and sync-board write the org project board
("Blackwall-xs" project #1). The board follows the label, never the other way
round: an issue's state label is the source of truth and this script moves the
item. sync-board reads issues from both blackwall-plan-tasks and
blackwall-core, because the project is org-level.

Requires gh, authenticated with repo and project scope. The default repository
is Blackwall-xs/blackwall-plan-tasks; set BLACKWALL_TASK_REPO to "owner/repo" to
point the script at a scratch repository. Set BLACKWALL_TASK_PROJECT to
"owner/number" to use a scratch project, and BLACKWALL_TASK_SYNC_REPOS to a
comma-separated "owner/repo" list to change which repositories sync-board
reads.

.EXAMPLE
pwsh tools/task.ps1 list

.EXAMPLE
pwsh tools/task.ps1 claim E1 -Branch e/e1-first-study -Files docs/re/first-study.md

.EXAMPLE
pwsh tools/task.ps1 release M1 -Reason "paused: waiting on the console build"

.EXAMPLE
pwsh tools/task.ps1 sync-board
#>
[CmdletBinding(SupportsShouldProcess = $true)]
param(
    [Parameter(Position = 0)][string]$Command,
    [Parameter(Position = 1)][string]$Id,
    [string]$Branch,
    [string]$Files,
    [string]$Note,
    [string]$Reason,
    # Override a refusal: claim a blocked or already-claimed task, release a
    # task assigned to someone else.
    [switch]$Force,
    [switch]$Json
)

$ErrorActionPreference = 'Stop'
$Owner = 'Blackwall-xs'
# The task repo is blackwall-plan-tasks. It was renamed from Blackwall-private,
# and GitHub still redirects the old name, so a stale name "works" while hiding
# the rename - and stops working the day someone creates a repo under the old
# name.
$RepoName = 'blackwall-plan-tasks'
$Repo = "$Owner/$RepoName"
if ($env:BLACKWALL_TASK_REPO) {
    $parts = $env:BLACKWALL_TASK_REPO -split '/', 2
    if ($parts.Count -ne 2 -or -not $parts[0] -or -not $parts[1]) {
        Write-Host "ERROR: BLACKWALL_TASK_REPO must be 'owner/repo', got '$($env:BLACKWALL_TASK_REPO)'"
        exit 1
    }
    $Owner = $parts[0]
    $RepoName = $parts[1]
    $Repo = "$Owner/$RepoName"
}
$TaskLabel = 'task'
$ReadyLabel = 'ready'
$InProgressLabel = 'in-progress'
$BlockedLabel = 'blocked'
$ClaimLapseDays = 7

# The org project board is one object for both repositories and is opened by
# owner and number, never by the task repo's name. BLACKWALL_TASK_PROJECT is
# the scratch-project override, mirroring BLACKWALL_TASK_REPO.
$ProjectOwner = 'Blackwall-xs'
$ProjectNumber = 1
if ($env:BLACKWALL_TASK_PROJECT) {
    $projParts = $env:BLACKWALL_TASK_PROJECT -split '/', 2
    if ($projParts.Count -ne 2 -or -not $projParts[0] -or -not ($projParts[1] -match '^[0-9]+$')) {
        Write-Host "ERROR: BLACKWALL_TASK_PROJECT must be 'owner/number', got '$($env:BLACKWALL_TASK_PROJECT)'"
        exit 1
    }
    $ProjectOwner = $projParts[0]
    $ProjectNumber = [int]$projParts[1]
}
$ProjectRef = "$ProjectOwner/$ProjectNumber"

# sync-board reads both repositories the project holds: this one and the core
# repo. BLACKWALL_TASK_SYNC_REPOS is a comma-separated override for a scratch
# org.
$SyncRepoNames = @($Repo)
$coreRepo = "$Owner/blackwall-core"
if ($coreRepo -ne $Repo) { $SyncRepoNames += $coreRepo }
if ($env:BLACKWALL_TASK_SYNC_REPOS) {
    $SyncRepoNames = @($env:BLACKWALL_TASK_SYNC_REPOS -split ',' | ForEach-Object { $_.Trim() } | Where-Object { $_ })
    foreach ($syncRepo in $SyncRepoNames) {
        if ($syncRepo -notmatch '^[^/\s]+/[^/\s]+$') {
            Write-Host "ERROR: BLACKWALL_TASK_SYNC_REPOS entry '$syncRepo' is not 'owner/repo'"
            exit 1
        }
    }
}

function Fail([string]$Message) {
    Write-Host "ERROR: $Message"
    exit 1
}

function Invoke-Gh {
    param([string[]]$GhArgs)
    $out = & gh @GhArgs 2>&1
    if ($LASTEXITCODE -ne 0) { Fail "gh $($GhArgs -join ' ') exited $LASTEXITCODE`: $($out -join ' ')" }
    # One string, not an array of lines: callers trim it and compare it.
    return ($out -join "`n")
}

function Invoke-GhJson {
    param([string[]]$GhArgs)
    $raw = Invoke-Gh $GhArgs
    if (-not $raw) { return $null }
    return ($raw | ConvertFrom-Json)
}

function Assert-Gh {
    if (-not (Get-Command gh -ErrorAction SilentlyContinue)) {
        Fail 'gh is not on PATH: install the GitHub CLI, then run "gh auth login".'
    }
    $null = & gh auth status 2>&1
    if ($LASTEXITCODE -ne 0) {
        Fail 'gh is not authenticated for github.com: run "gh auth login" (it needs repo scope).'
    }
}

# The task ID in an issue title, or $null when the title does not follow
# "<ID> - <name>". A $null ID is reported by list and doctor instead of being
# silently treated as the whole title, which is what used to happen.
function Get-TaskIdFromTitle([string]$Title) {
    $m = [regex]::Match($Title, '^([A-Za-z][0-9]+[a-z]?)\s+-\s+')
    if ($m.Success) { return $m.Groups[1].Value }
    return $null
}

# Every open task issue, parsed: Number, Id, Title, Assignees, Labels, Updated.
# Goes through GraphQL: the REST list (repos/.../issues) lagged in a
# freshly-created repo and returned empty with the issue open and labeled.
# Pages until the last page: a cap of 100 issues would have hidden tasks
# without saying so.
function Get-Tasks {
    $query = 'query($owner:String!,$name:String!,$cursor:String){repository(owner:$owner,name:$name){issues(first:100,states:OPEN,after:$cursor){pageInfo{hasNextPage endCursor}nodes{id number title updatedAt labels(first:20){nodes{name}} assignees(first:5){nodes{login}}}}}}'
    $tasks = [System.Collections.Generic.List[object]]::new()
    $cursor = $null
    do {
        $ghArgs = @('api', 'graphql', '-f', "query=$query", '-f', "owner=$Owner", '-f', "name=$RepoName")
        if ($cursor) { $ghArgs += @('-f', "cursor=$cursor") }
        $data = (Invoke-Gh $ghArgs) | ConvertFrom-Json
        $page = $data.data.repository.issues
        foreach ($i in @($page.nodes)) {
            if ($null -eq $i) { continue }
            $labels = @($i.labels.nodes | ForEach-Object { $_.name })
            if ($labels -notcontains $TaskLabel) { continue }
            $tasks.Add([pscustomobject]@{
                    NodeId    = $i.id
                    Number    = $i.number
                    Id        = Get-TaskIdFromTitle $i.title
                    Title     = $i.title
                    Assignees = @($i.assignees.nodes | ForEach-Object { $_.login })
                    Labels    = $labels
                    Updated   = [datetime]$i.updatedAt
                })
        }
        $cursor = if ($page.pageInfo.hasNextPage) { $page.pageInfo.endCursor } else { $null }
    } while ($cursor)
    return $tasks
}

# Resolve "<ID>" or "#12"/"12" to exactly one open task issue.
function Get-Task([string]$TaskRef) {
    $all = @(Get-Tasks)
    if ($TaskRef -match '^#?[0-9]+$') {
        $number = [int]($TaskRef -replace '^#', '')
        $byNumber = @($all | Where-Object { $_.Number -eq $number })
        if ($byNumber.Count -eq 1) { return $byNumber[0] }
        if ($byNumber.Count -eq 0) {
            Fail "no open issue #$number with the '$TaskLabel' label in $Repo (open tasks: $($all.Count))"
        }
    }
    $found = @($all | Where-Object { $_.Id -and ($_.Id -eq $TaskRef) })
    if ($found.Count -eq 0) {
        Fail "no open task issue with ID '$TaskRef' (titles are '<ID> - <name>' with the '$TaskLabel' label). Open tasks: $($all.Count). Try list."
    }
    if ($found.Count -gt 1) {
        Fail "ID '$TaskRef' is ambiguous: $($found.Count) issues ($(($found | ForEach-Object { "#$($_.Number)" }) -join ', ')). Address one by number, for example: task.ps1 $Command $($found[0].Number)"
    }
    return $found[0]
}

function Get-TaskState($Task) {
    if ($Task.Labels -contains $InProgressLabel) { return 'in-progress' }
    if ($Task.Labels -contains $BlockedLabel) { return 'blocked' }
    if ($Task.Labels -contains $ReadyLabel) { return 'ready' }
    return 'no state label'
}

function Get-TaskRef($Task) {
    if ($Task.Id) { return $Task.Id }
    return "#$($Task.Number)"
}

function Set-Label {
    param([int]$Number, [string]$Add, [string]$Remove)
    $ghArgs = @('issue', 'edit', "$Number", '-R', $Repo)
    if ($Add) { $ghArgs += @('--add-label', $Add) }
    if ($Remove) { $ghArgs += @('--remove-label', $Remove) }
    Invoke-Gh $ghArgs | Out-Null
}

function Post-Comment {
    param([int]$Number, [string]$Body)
    # gh reads the body from a file: avoids the quoting, $ and backtick
    # problems. The name is unique per call so two runs on the same task do
    # not overwrite each other's body.
    $tmp = Join-Path ([System.IO.Path]::GetTempPath()) ("blackwall-task-$Number-" + [guid]::NewGuid().ToString('N') + '.md')
    [System.IO.File]::WriteAllText($tmp, $Body, (New-Object System.Text.UTF8Encoding($false)))
    $posted = $false
    try {
        Invoke-Gh @('issue', 'comment', "$Number", '-R', $Repo, '--body-file', $tmp) | Out-Null
        $posted = $true
    } finally {
        Remove-Item -LiteralPath $tmp -Force -ErrorAction SilentlyContinue
        if (Test-Path -LiteralPath $tmp) {
            # The comment is already posted; say so instead of failing the run.
            Write-Host "WARNING: temporary file $tmp was not deleted"
        }
    }
    return $posted
}

function Get-Me {
    return (Invoke-Gh @('api', 'user', '--jq', '.login')).Trim()
}

# --- Project board --------------------------------------------------------

# One GraphQL call for the project id, the Status field and its options. The
# option ids are read, not hardcoded: a renamed or reordered column must not
# silently map to the wrong state.
function Get-ProjectBoard {
    $query = 'query($owner:String!,$number:Int!){organization(login:$owner){projectV2(number:$number){id title fields(first:50){nodes{... on ProjectV2SingleSelectField{id name options{id name}}}}}}}'
    $data = Invoke-GhJson @('api', 'graphql', '-f', "query=$query", '-f', "owner=$ProjectOwner", '-F', "number=$ProjectNumber")
    $project = $data.data.organization.projectV2
    if (-not $project) {
        Fail "project $ProjectRef was not found; the board needs a gh token with the 'project' scope and org read access."
    }
    $status = @($project.fields.nodes | Where-Object { $_ -and $_.name -eq 'Status' })[0]
    if (-not $status) { Fail "project $ProjectRef has no single-select field named 'Status'." }
    $options = [ordered]@{}
    foreach ($option in @($status.options)) { $options[$option.name] = $option.id }
    return [pscustomobject]@{
        Id            = $project.id
        Title         = $project.title
        Ref           = $ProjectRef
        StatusFieldId = $status.id
        Options       = $options
    }
}

# Every item on the board, keyed by the node id of the issue it holds. Pull
# requests and draft issues are counted but kept out of the map: only issues
# are synced.
function Get-BoardItems {
    param($Board)
    $query = 'query($owner:String!,$number:Int!,$cursor:String){organization(login:$owner){projectV2(number:$number){items(first:100,after:$cursor){pageInfo{hasNextPage endCursor}nodes{id type content{... on Issue{id number state repository{nameWithOwner} labels(first:50){nodes{name}}}} fieldValues(first:30){nodes{... on ProjectV2ItemFieldSingleSelectValue{name field{... on ProjectV2SingleSelectField{name}}}}}}}}}}'
    $map = @{}
    $count = 0
    $cursor = $null
    do {
        $ghArgs = @('api', 'graphql', '-f', "query=$query", '-f', "owner=$ProjectOwner", '-F', "number=$ProjectNumber")
        if ($cursor) { $ghArgs += @('-f', "cursor=$cursor") }
        $data = Invoke-GhJson $ghArgs
        $items = $data.data.organization.projectV2.items
        foreach ($node in @($items.nodes)) {
            if ($null -eq $node) { continue }
            $count++
            $content = $node.content
            if (-not $content -or -not $content.id) { continue }
            $statusName = $null
            foreach ($fv in @($node.fieldValues.nodes)) {
                if ($fv -and $fv.field -and $fv.field.name -eq 'Status') { $statusName = $fv.name }
            }
            $map[$content.id] = [pscustomobject]@{
                ItemId = $node.id
                Number = $content.number
                Repo   = $content.repository.nameWithOwner
                State  = $content.state
                Labels = @($content.labels.nodes | ForEach-Object { $_.name })
                Status = $statusName
            }
        }
        $cursor = if ($items.pageInfo.hasNextPage) { $items.pageInfo.endCursor } else { $null }
    } while ($cursor)
    return [pscustomobject]@{ Items = $map; Count = $count }
}

# Every issue of one repository, open and closed. The issues connection leaves
# pull requests out, which is what the board's Repository column counts as
# work.
function Get-RepoIssues {
    param([string]$FullName)
    $parts = $FullName -split '/', 2
    $query = 'query($owner:String!,$name:String!,$cursor:String){repository(owner:$owner,name:$name){issues(first:100,states:[OPEN,CLOSED],after:$cursor){pageInfo{hasNextPage endCursor}nodes{id number state title labels(first:50){nodes{name}}}}}}'
    $list = [System.Collections.Generic.List[object]]::new()
    $cursor = $null
    do {
        $ghArgs = @('api', 'graphql', '-f', "query=$query", '-f', "owner=$($parts[0])", '-f', "name=$($parts[1])")
        if ($cursor) { $ghArgs += @('-f', "cursor=$cursor") }
        $data = Invoke-GhJson $ghArgs
        $page = $data.data.repository.issues
        foreach ($issue in @($page.nodes)) {
            if ($null -eq $issue) { continue }
            $list.Add([pscustomobject]@{
                    NodeId = $issue.id
                    Number = $issue.number
                    State  = $issue.state
                    Title  = $issue.title
                    Repo   = $FullName
                    Labels = @($issue.labels.nodes | ForEach-Object { $_.name })
                })
        }
        $cursor = if ($page.pageInfo.hasNextPage) { $page.pageInfo.endCursor } else { $null }
    } while ($cursor)
    return $list
}

# The board column for an issue, from its state and its labels. The order is
# the one the mapping in docs/tasks/README.md implies and issue #48 recorded: a
# closed issue is Done whatever it says; otherwise the strongest label wins.
# An open issue with no flow label has no column and returns $null; the caller
# leaves it where it is instead of guessing.
function Get-BoardStatusForIssue([string]$State, [string[]]$Labels) {
    if ($State -eq 'CLOSED') { return 'Done' }
    if ($Labels -contains 'needs-maintainer') { return 'Needs maintainer' }
    if ($Labels -contains $BlockedLabel) { return 'Blocked' }
    if ($Labels -contains $InProgressLabel) { return 'In Progress' }
    if ($Labels -contains $ReadyLabel) { return 'Ready' }
    return $null
}

function Add-BoardIssueItem {
    param($Board, [string]$ContentId)
    $mutation = 'mutation($projectId:ID!,$contentId:ID!){addProjectV2ItemById(input:{projectId:$projectId,contentId:$contentId}){item{id}}}'
    $data = Invoke-GhJson @('api', 'graphql', '-f', "query=$mutation", '-f', "projectId=$($Board.Id)", '-f', "contentId=$ContentId")
    return $data.data.addProjectV2ItemById.item.id
}

function Update-BoardItemStatus {
    param($Board, [string]$ItemId, [string]$StatusName)
    $optionId = $Board.Options[$StatusName]
    if (-not $optionId) { Fail "project $($Board.Ref) has no Status option named '$StatusName' (have: $($Board.Options.Keys -join ', '))." }
    $mutation = 'mutation($projectId:ID!,$itemId:ID!,$fieldId:ID!,$optionId:String!){updateProjectV2ItemFieldValue(input:{projectId:$projectId,itemId:$itemId,fieldId:$fieldId,value:{singleSelectOptionId:$optionId}}){projectV2Item{id}}}'
    Invoke-GhJson @('api', 'graphql', '-f', "query=$mutation", '-f', "projectId=$($Board.Id)", '-f', "itemId=$ItemId", '-f', "fieldId=$($Board.StatusFieldId)", '-f', "optionId=$optionId") | Out-Null
}

# Put one issue's item in the column its labels say, adding the item first if
# it is off the board. Returns $true when the board changed. ShouldProcess is
# read from the script's -WhatIf, so a dry run writes nothing.
function Sync-BoardItem {
    param($Board, [hashtable]$Items, [string]$ContentId, [string]$StatusName, [string]$What)
    $item = $Items[$ContentId]
    if (-not $item) {
        if (-not $PSCmdlet.ShouldProcess($What, "add to project '$($Board.Title)' as '$StatusName'")) { return $false }
        $itemId = Add-BoardIssueItem -Board $Board -ContentId $ContentId
        Update-BoardItemStatus -Board $Board -ItemId $itemId -StatusName $StatusName
        $Items[$ContentId] = [pscustomobject]@{ ItemId = $itemId; Status = $StatusName; Number = $null; Repo = $null; State = $null; Labels = @() }
        return $true
    }
    if ($item.Status -eq $StatusName) { return $false }
    if (-not $PSCmdlet.ShouldProcess($What, "move project item '$($item.Status)' -> '$StatusName'")) { return $false }
    Update-BoardItemStatus -Board $Board -ItemId $item.ItemId -StatusName $StatusName
    $item.Status = $StatusName
    return $true
}

function Resolve-ClaimBranch([string]$Requested) {
    if ($Requested) { return $Requested }
    # Falling back to the current branch removes the most common typo: the
    # branch in the claim block not matching the branch that was pushed.
    $current = & git rev-parse --abbrev-ref HEAD 2>$null
    if ($LASTEXITCODE -eq 0 -and $current) {
        $current = $current.Trim()
        if ($current -and $current -ne 'HEAD') { return $current }
    }
    return $null
}

switch ($Command) {

    'list' {
        Assert-Gh
        $tasks = @(Get-Tasks)
        $sorted = @($tasks | Sort-Object Number)
        if ($Json) {
            $sorted | Select-Object Number, Id, Title, Assignees, Labels, Updated | ConvertTo-Json -Depth 4
            exit 0
        }
        Write-Host "Open tasks in $Repo`: $($tasks.Count)"
        if ($tasks.Count -eq 0) { Write-Host '  (none. A task is born by a PR that adds its file under docs/tasks/.)'; exit 0 }
        $refWidth = 6
        foreach ($t in $sorted) {
            $ref = Get-TaskRef $t
            if ($ref.Length -gt $refWidth) { $refWidth = $ref.Length }
        }
        foreach ($t in $sorted) {
            $who = if ($t.Assignees.Count -gt 0) { '@' + ($t.Assignees -join ', @') } else { '-' }
            $note = if ($t.Id) { '' } else { "  [title is not '<ID> - <name>': address it by number]" }
            Write-Host ("  {0,-$refWidth} #{1,-5} {2,-12} {3,-20} {4}{5}" -f (Get-TaskRef $t), $t.Number, (Get-TaskState $t), $who, $t.Title, $note)
        }
        exit 0
    }

    'doctor' {
        Assert-Gh
        $tasks = @(Get-Tasks)
        $problems = [System.Collections.Generic.List[string]]::new()
        $me = Get-Me

        foreach ($t in $tasks) {
            $state = Get-TaskState $t
            if (-not $t.Id) {
                $problems.Add("#$($t.Number): title '$($t.Title)' is not '<ID> - <name>', so it cannot be claimed by ID")
            }
            if ($state -eq 'in-progress' -and $t.Assignees.Count -eq 0) {
                $problems.Add("#$($t.Number): labelled $InProgressLabel with no assignee")
            }
            if ($t.Assignees.Count -gt 0 -and $state -ne 'in-progress') {
                $problems.Add("#$($t.Number): assigned to @$($t.Assignees -join ', @') but its state label is '$state'")
            }
            if ($state -eq 'in-progress' -and $t.Assignees.Count -gt 0) {
                $age = ((Get-Date).ToUniversalTime() - $t.Updated.ToUniversalTime()).Days
                if ($age -ge $ClaimLapseDays) {
                    $problems.Add("#$($t.Number): claim last updated $age days ago (a claim lapses after $ClaimLapseDays days)")
                }
            }
        }

        $byId = @($tasks | Where-Object { $_.Id } | Group-Object Id | Where-Object { $_.Count -gt 1 })
        foreach ($g in $byId) {
            $problems.Add("ID $($g.Name) is on $($g.Count) open issues ($(($g.Group | ForEach-Object { "#$($_.Number)" }) -join ', ')), so claiming it by ID fails")
        }

        # Scope side: a task file whose issue is 0 or missing has no live state.
        $repoRoot = (git rev-parse --show-toplevel 2>$null)
        if ($LASTEXITCODE -eq 0 -and $repoRoot) {
            $repoRoot = $repoRoot.Trim()
            foreach ($file in @(Get-ChildItem -LiteralPath (Join-Path $repoRoot 'docs/tasks') -Recurse -Filter '*.md' -File)) {
                if ($file.Name -in @('README.md', 'template.md')) { continue }
                $head = Get-Content -LiteralPath $file.FullName -TotalCount 25
                $issueLine = @($head | Where-Object { $_ -match '^issue:' })[0]
                $issueNumber = if ($issueLine) { ($issueLine -replace '^issue:\s*', '' -replace '\s.*$', '') } else { '' }
                if (-not ($issueNumber -match '^[0-9]+$') -or [int]$issueNumber -eq 0) {
                    $problems.Add("$($file.Name): front matter has no usable 'issue' number")
                }
            }
        }

        if ($problems.Count -eq 0) {
            Write-Host "doctor: no problems found in $($tasks.Count) open task(s)."
            exit 0
        }
        Write-Host "doctor: $($problems.Count) problem(s) in $($tasks.Count) open task(s)."
        $problems | ForEach-Object { Write-Host "  $_" }
        exit 1
    }

    'claim' {
        Assert-Gh
        if (-not $Id) { Fail 'missing the ID: task.ps1 claim <ID> -Branch <branch> [-Files "a,b"]' }
        $t = Get-Task $Id
        $ref = Get-TaskRef $t
        if ($t.Assignees.Count -gt 0 -and -not $Force) {
            Fail "task $ref (#$($t.Number)) is already claimed by @$($t.Assignees -join ', @'). Pass -Force only to take over a lapsed claim."
        }
        if (($t.Labels -contains $InProgressLabel) -and -not $Force) {
            Fail "task $ref (#$($t.Number)) already has the $InProgressLabel label"
        }
        if (($t.Labels -contains $BlockedLabel) -and -not $Force) {
            Fail "task $ref (#$($t.Number)) is in state ${BlockedLabel}: a maintainer removes the label when the blocker closes, or claim it with -Force."
        }
        $Branch = Resolve-ClaimBranch $Branch
        if (-not $Branch) {
            Fail "missing -Branch: task.ps1 claim $ref -Branch <branch> [-Files `"a,b`"] (and the current directory is not a git branch)"
        }
        if (-not $PSCmdlet.ShouldProcess("task $ref (#$($t.Number))", 'claim')) { exit 0 }

        # Read the board before writing anything, so a missing 'project' scope
        # fails the claim before the issue is touched.
        $board = Get-ProjectBoard
        $boardItems = (Get-BoardItems $board).Items

        $me = Get-Me
        Invoke-Gh @('issue', 'edit', "$($t.Number)", '-R', $Repo, '--add-assignee', $me) | Out-Null
        # A -Force claim also clears 'ready' and 'blocked': one state label on
        # the issue, so the board mapping in docs/tasks/README.md stays true.
        $remove = @()
        if ($t.Labels -contains $ReadyLabel) { $remove += $ReadyLabel }
        if ($t.Labels -contains $BlockedLabel) { $remove += $BlockedLabel }
        Set-Label -Number $t.Number -Add $InProgressLabel -Remove ($remove -join ',')
        $filesLine = if ($Files) { $Files } else { '(no file declared)' }
        $body = @"
### Claim
- By: @$me
- Branch: ``$Branch``
- Files: $filesLine
- Claimed: $((Get-Date).ToString('yyyy-MM-dd HH:mm'))

Do not start before you are assigned. Rules: AGENTS.md and CONTRIBUTING.md.
"@
        $null = Post-Comment -Number $t.Number -Body $body
        $null = Sync-BoardItem -Board $board -Items $boardItems -ContentId $t.NodeId -StatusName 'In Progress' -What "task $ref (#$($t.Number))"
        Write-Host "OK: task $ref (#$($t.Number)) claimed by @$me, branch $Branch, label $InProgressLabel set, board item In Progress, comment posted."
        exit 0
    }

    'update' {
        Assert-Gh
        if (-not $Id) { Fail 'missing the ID: task.ps1 update <ID> -Note "..."' }
        if (-not $Note) { Fail "missing -Note: task.ps1 update $Id -Note `"...`"" }
        $t = Get-Task $Id
        $ref = Get-TaskRef $t
        $me = Get-Me
        if ($t.Assignees.Count -eq 0) {
            Write-Host "WARNING: task $ref (#$($t.Number)) has no assignee. Claim it first: task.ps1 claim $ref -Branch <branch>"
        }
        if (-not $PSCmdlet.ShouldProcess("task $ref (#$($t.Number))", 'post a progress note')) { exit 0 }
        $body = @"
### Progress
- By: @$me
- Note: $Note
- $((Get-Date).ToString('yyyy-MM-dd HH:mm'))
"@
        $null = Post-Comment -Number $t.Number -Body $body
        Write-Host "OK: progress posted on task $ref (#$($t.Number))."
        exit 0
    }

    'release' {
        Assert-Gh
        if (-not $Id) { Fail 'missing the ID: task.ps1 release <ID> -Reason "..."' }
        if (-not $Reason) { Fail "missing -Reason: task.ps1 release $Id -Reason `"...`"" }
        $t = Get-Task $Id
        $ref = Get-TaskRef $t
        $me = Get-Me
        $mine = $t.Assignees -contains $me
        if (-not $mine -and $t.Assignees.Count -gt 0 -and -not $Force) {
            Fail "task $ref (#$($t.Number)) is assigned to @$($t.Assignees -join ', @'), not to you (@$me). Pass -Force to release someone else's claim."
        }
        if (-not $PSCmdlet.ShouldProcess("task $ref (#$($t.Number))", 'release')) { exit 0 }

        # Read the board before writing anything, so a missing 'project' scope
        # fails the release before the issue is touched.
        $board = Get-ProjectBoard
        $boardItems = (Get-BoardItems $board).Items

        $body = @"
### Released
- By: @$me
- Reason: $Reason
- $((Get-Date).ToString('yyyy-MM-dd HH:mm'))
"@
        $null = Post-Comment -Number $t.Number -Body $body
        $removeInProgress = if ($t.Labels -contains $InProgressLabel) { $InProgressLabel } else { '' }
        Set-Label -Number $t.Number -Add $ReadyLabel -Remove $removeInProgress
        # Every assignee, not only the caller: a released task with a leftover
        # assignee and a 'ready' label is a claim nobody can take.
        $assignees = if ($t.Assignees.Count -gt 0) { $t.Assignees } else { @($me) }
        foreach ($assignee in $assignees) {
            Invoke-Gh @('issue', 'edit', "$($t.Number)", '-R', $Repo, '--remove-assignee', $assignee) | Out-Null
        }
        $null = Sync-BoardItem -Board $board -Items $boardItems -ContentId $t.NodeId -StatusName 'Ready' -What "task $ref (#$($t.Number))"
        Write-Host "OK: task $ref (#$($t.Number)) released, back to $ReadyLabel, board item Ready."
        exit 0
    }

    'sync-board' {
        Assert-Gh
        $board = Get-ProjectBoard
        $before = Get-BoardItems $board
        $boardItems = $before.Items
        $issues = [System.Collections.Generic.List[object]]::new()
        foreach ($syncRepo in $SyncRepoNames) {
            foreach ($issue in @(Get-RepoIssues $syncRepo)) { $issues.Add($issue) }
        }

        $added = 0
        $moved = 0
        $unchanged = 0
        $noLabel = 0
        $disagreements = 0
        foreach ($issue in $issues) {
            $ref = "$($issue.Repo)#$($issue.Number)"
            $desired = Get-BoardStatusForIssue $issue.State $issue.Labels
            $item = $boardItems[$issue.NodeId]
            if (-not $item) {
                $disagreements++
                $added++
                if ($null -eq $desired) {
                    $noLabel++
                    if ($PSCmdlet.ShouldProcess($ref, "add to project '$($board.Title)' (no state label)")) {
                        $itemId = Add-BoardIssueItem -Board $board -ContentId $issue.NodeId
                        $boardItems[$issue.NodeId] = [pscustomobject]@{ ItemId = $itemId; Status = $null; Number = $issue.Number; Repo = $issue.Repo; State = $issue.State; Labels = $issue.Labels }
                    }
                    Write-Host "  add : $ref (no state label: added without a Status)"
                } else {
                    $null = Sync-BoardItem -Board $board -Items $boardItems -ContentId $issue.NodeId -StatusName $desired -What $ref
                    Write-Host "  add : $ref -> $desired"
                }
                continue
            }
            if ($null -eq $desired) {
                $noLabel++
                Write-Host "  keep: $ref (no state label; left at '$($item.Status)')"
                continue
            }
            if ($item.Status -eq $desired) {
                $unchanged++
                continue
            }
            $disagreements++
            $moved++
            $oldStatus = $item.Status
            $null = Sync-BoardItem -Board $board -Items $boardItems -ContentId $issue.NodeId -StatusName $desired -What $ref
            Write-Host "  move: $ref '$oldStatus' -> $desired"
        }

        $changes = $added + $moved
        Write-Host "sync-board: project '$($board.Title)' ($($board.Ref)); $($issues.Count) issue(s) from $($SyncRepoNames.Count) repo(s); $($before.Count) item(s) before this run."
        Write-Host "  added: $added, status moved: $moved, already correct: $unchanged, no state label: $noLabel"
        if ($disagreements -eq 0) {
            Write-Host "OK: 0 disagreements; the board matches every issue."
        } else {
            Write-Host "OK: $disagreements disagreement(s) resolved in $changes change(s); run again and expect 0."
        }
        exit 0
    }

    'help' {
        Get-Help $PSCommandPath -Full
        exit 0
    }

    default {
        Fail "unknown command '$Command'. Use: list [-Json] | doctor | claim <ID> [-Branch <b>] [-Files <f>] [-Force] | update <ID> -Note <n> | release <ID> -Reason <r> | sync-board | help"
    }
}
