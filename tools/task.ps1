<#
task.ps1 - the task system of Blackwall-6/Blackwall-private.

Commands:
  list                                   show every open task issue and its live state
  claim <ID> -Branch <branch> [-Files "a,b,c"]
                                         claim a task: assigns you, labels in-progress,
                                         posts the claim block on the issue
  update <ID> -Note "..."                post a progress note (keeps the claim alive)
  release <ID> -Reason "..."             give the task back: unassigns, back to ready

Task issues are titled "<ID> - <name>" (for example "E1 - Map D3D12.X device
creation") and carry the "task" label. Live state is the issue's assignee
and labels; scope lives in docs/tasks/<track>/<ID>-<slug>.md.

Requires: gh, authenticated, with repo scope on this repository.
#>
[CmdletBinding()]
param(
    [Parameter(Position = 0)][string]$Command,
    [Parameter(Position = 1)][string]$Id,
    [string]$Branch,
    [string]$Files,
    [string]$Note,
    [string]$Reason
)

$ErrorActionPreference = 'Stop'
$Owner = 'Blackwall-6'
$RepoName = 'Blackwall-private'
$Repo = "$Owner/$RepoName"
$TaskLabel = 'task'
$ReadyLabel = 'ready'
$InProgressLabel = 'in-progress'
$BlockedLabel = 'blocked'

function Fail([string]$Message) {
    Write-Host "FALHA: $Message"
    exit 1
}

function Invoke-Gh {
    param([string[]]$GhArgs)
    $out = & gh @GhArgs 2>&1
    if ($LASTEXITCODE -ne 0) { Fail "gh $($GhArgs -join ' ') devolveu $LASTEXITCODE`: $out" }
    return $out
}

# Every open task issue, parsed: Number, Id, Title, Assignees, Labels.
# Vai por GraphQL: o REST list (repos/.../issues) ficou atrás num repo
# recém-criado e devolvia vazio com a issue aberta e labeled.
function Get-Tasks {
    $query = 'query{repository(owner:"' + $Owner + '",name:"' + $RepoName + '"){issues(first:100,states:OPEN){nodes{number title updatedAt labels(first:20){nodes{name}} assignees(first:5){nodes{login}}}}}}'
    $json = Invoke-Gh @('api', 'graphql', '-f', "query=$query")
    $data = $json | ConvertFrom-Json
    $nodes = @($data.data.repository.issues.nodes)
    foreach ($i in $nodes) {
        $labels = @($i.labels.nodes | ForEach-Object { $_.name })
        if ($labels -notcontains $TaskLabel) { continue }
        # Issue titles are '<ID> - <name>'. Some titles in this repo carry a
        # non-ASCII separator (e.g. 'V3 ÔÇö Descriptor...') instead of ' - ',
        # so a plain split on ' - ' returns the whole title and no ID ever
        # matches. Extract the leading task ID token ([A-Z][A-Z0-9]*) which
        # works for either separator form.
        $id = if ($i.title -match '^([A-Z][A-Z0-9]*)') { $matches[1] } else { ($i.title -split ' - ', 2)[0] }
        [pscustomobject]@{
            Number    = $i.number
            Id        = $id
            Title     = $i.title
            Assignees = @($i.assignees.nodes | ForEach-Object { $_.login })
            Labels    = $labels
            Updated   = $i.updatedAt
        }
    }
}

function Get-Task([string]$TaskId) {
    $all = @(Get-Tasks)
    $found = @($all | Where-Object { $_.Id -eq $TaskId })
    if ($found.Count -eq 0) {
        Fail "nenhuma issue de task aberta com ID '$TaskId' (os titulos sao '<ID> - <nome>', com a label '$TaskLabel'). Tasks abertas: $($all.Count)"
    }
    if ($found.Count -gt 1) {
        Fail "ID '$TaskId' ambiguo: $($found.Count) issues (#$($found.Number -join ', #'))"
    }
    return $found[0]
}

function Set-Label {
    param([int]$Number, [string]$Add, [string]$Remove)
    $args = @('issue', 'edit', "$Number", '-R', $Repo)
    if ($Add -and $Add -ne '') { $args += @('--add-label', $Add) }
    if ($Remove -and $Remove -ne '') { $args += @('--remove-label', $Remove) }
    Invoke-Gh $args | Out-Null
}

function Post-Comment {
    param([int]$Number, [string]$Body)
    # gh le o corpo de um ficheiro: evita o problema de aspas, $ e backticks.
    $tmp = Join-Path ([System.IO.Path]::GetTempPath()) "blackwall-task-$Number.md"
    [System.IO.File]::WriteAllText($tmp, $Body, (New-Object System.Text.UTF8Encoding($false)))
    try {
        Invoke-Gh @('issue', 'comment', "$Number", '-R', $Repo, '--body-file', $tmp) | Out-Null
    } finally {
        Remove-Item -LiteralPath $tmp -Force
    }
    if (Test-Path -LiteralPath $tmp) { Fail "o ficheiro temporario $tmp nao foi apagado" }
}

function Get-Me {
    (Invoke-Gh @('api', 'user', '--jq', '.login')).Trim()
}

switch ($Command) {

    'list' {
        $tasks = @(Get-Tasks)
        Write-Host "Tasks abertas em $Repo`: $($tasks.Count)"
        if ($tasks.Count -eq 0) { Write-Host "  (nenhuma. As tasks nascem por PR em docs/tasks/.)"; exit 0 }
        foreach ($t in ($tasks | Sort-Object Id)) {
            $state = if ($t.Labels -contains $InProgressLabel) { 'in-progress' }
                     elseif ($t.Labels -contains $BlockedLabel) { 'blocked' }
                     elseif ($t.Labels -contains $ReadyLabel) { 'ready' }
                     else { 'sem label de estado' }
            $who = if ($t.Assignees.Count -gt 0) { '@' + ($t.Assignees -join ', @') } else { '-' }
            Write-Host ("  {0,-6} #{1,-5} {2,-12} {3,-20} {4}" -f $t.Id, $t.Number, $state, $who, $t.Title)
        }
        exit 0
    }

    'claim' {
        if (-not $Id) { Fail 'falta o ID: task.ps1 claim <ID> -Branch <branch> [-Files "a,b"]' }
        if (-not $Branch) { Fail "falta -Branch: task.ps1 claim $Id -Branch <branch> [-Files `"a,b`"]" }
        $t = Get-Task $Id
        if ($t.Assignees.Count -gt 0) {
            Fail "a task $Id (#$($t.Number)) ja esta claimada por @$($t.Assignees -join ', @')"
        }
        if ($t.Labels -contains $InProgressLabel) {
            Fail "a task $Id (#$($t.Number)) ja tem a label $InProgressLabel"
        }
        $me = Get-Me
        Invoke-Gh @('issue', 'edit', "$($t.Number)", '-R', $Repo, '--add-assignee', $me) | Out-Null
        $removeReady = if ($t.Labels -contains $ReadyLabel) { $ReadyLabel } else { '' }
        Set-Label -Number $t.Number -Add $InProgressLabel -Remove $removeReady
        $filesLine = if ($Files) { $Files } else { '(nenhum ficheiro declarado)' }
        $body = @"
### Claim
- By: @$me
- Branch: ``$Branch``
- Files: $filesLine
- Claimed: $((Get-Date).ToString('yyyy-MM-dd HH:mm'))

Nao comeces antes de estares assigned. Regras: AGENTS.md e CONTRIBUTING.md.
"@
        Post-Comment -Number $t.Number -Body $body
        Write-Host "OK: task $Id (#$($t.Number)) claimada por @$me, branch $Branch, label $InProgressLabel posta, comentario publicado."
        exit 0
    }

    'update' {
        if (-not $Id) { Fail 'falta o ID: task.ps1 update <ID> -Note "..."' }
        if (-not $Note) { Fail "falta -Note: task.ps1 update $Id -Note `"...`"" }
        $t = Get-Task $Id
        $me = Get-Me
        $body = @"
### Progress
- By: @$me
- Note: $Note
- $((Get-Date).ToString('yyyy-MM-dd HH:mm'))
"@
        Post-Comment -Number $t.Number -Body $body
        Write-Host "OK: progresso publicado na task $Id (#$($t.Number))."
        exit 0
    }

    'release' {
        if (-not $Id) { Fail 'falta o ID: task.ps1 release <ID> -Reason "..."' }
        if (-not $Reason) { Fail "falta -Reason: task.ps1 release $Id -Reason `"...`"" }
        $t = Get-Task $Id
        $me = Get-Me
        $body = @"
### Released
- By: @$me
- Reason: $Reason
- $((Get-Date).ToString('yyyy-MM-dd HH:mm'))
"@
        Post-Comment -Number $t.Number -Body $body
        $removeInProgress = if ($t.Labels -contains $InProgressLabel) { $InProgressLabel } else { '' }
        Set-Label -Number $t.Number -Add $ReadyLabel -Remove $removeInProgress
        Invoke-Gh @('issue', 'edit', "$($t.Number)", '-R', $Repo, '--remove-assignee', $me) | Out-Null
        Write-Host "OK: task $Id (#$($t.Number)) libertada, de volta a $ReadyLabel."
        exit 0
    }

    default {
        Fail "comando desconhecido '$Command'. Usa: list | claim <ID> -Branch <b> | update <ID> -Note <n> | release <ID> -Reason <r>"
    }
}
