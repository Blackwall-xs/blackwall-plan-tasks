<#
check-gates.ps1 - Local and CI gate checks for Blackwall-private (Stage 0).

Gates:
  G1 (hygiene)        : No personal paths or binary/game-asset files in git.
  G2 (docs-and-tasks) : Valid task front matter and resolving relative markdown links.
  G3 (scripts)        : PowerShell AST syntax check for tools/*.ps1.
#>
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'

$RepoRoot = (git rev-parse --show-toplevel).Trim()
if (-not $RepoRoot) {
    Write-Error 'Not inside a git repository.'
    exit 1
}

Push-Location $RepoRoot
try {
    $trackedFiles = @(git ls-files)
    $failures = [System.Collections.Generic.List[string]]::new()

    # --- G1: Hygiene (personal paths & binary/game extensions) ---
    $g1Errors = [System.Collections.Generic.List[string]]::new()
    # Personal-path pattern. Kept in single quotes on purpose: PowerShell must not
    # consume the backslashes, so what the regex engine sees is exactly this text.
    # Each '\\' below is one regex escape for one literal backslash, and '[\\/]'
    # accepts either separator so 'E:\Workspace\...' and 'E:/Workspace/...' both match.
    $pathPattern = '(?i)(?:[A-Z]:[\\/]Users[\\/]|E:[\\/]Workspace(?:[\\/]|$)|/Users/[A-Za-z0-9._-]+/|/home/[A-Za-z0-9._-]+/)'
    $pathExclusions = @('AGENTS.md', 'tools/check-gates.ps1')
    $forbiddenExts = @('.exe', '.dll', '.pdb', '.xex', '.xvd', '.wic', '.xvc', '.msi', '.bin', '.pak', '.iso')

    foreach ($relPath in $trackedFiles) {
        if (-not (Test-Path -LiteralPath $relPath -PathType Leaf)) { continue }

        $ext = [System.IO.Path]::GetExtension($relPath).ToLowerInvariant()
        if ($forbiddenExts -contains $ext) {
            $g1Errors.Add("G1: forbidden binary/game-asset extension in '$relPath'")
            continue
        }

        if ($pathExclusions -contains $relPath) { continue }
        $lines = Get-Content -LiteralPath $relPath -ErrorAction SilentlyContinue
        if ($null -eq $lines) { continue }
        for ($i = 0; $i -lt $lines.Count; $i++) {
            if ($lines[$i] -match $pathPattern) {
                $g1Errors.Add("G1: personal path match in '${relPath}:$($i + 1)'")
            }
        }
    }

    if ($g1Errors.Count -eq 0) {
        Write-Host "G1 (hygiene): PASS ($($trackedFiles.Count) tracked files)"
    } else {
        Write-Host "G1 (hygiene): FAIL ($($g1Errors.Count) issue(s))"
        $g1Errors | ForEach-Object { Write-Host "  $_"; $failures.Add($_) }
    }

    # --- G2: Docs and tasks (front matter & relative markdown links) ---
    $g2Errors = [System.Collections.Generic.List[string]]::new()
    $mdFiles = @($trackedFiles | Where-Object { $_ -match '\.md$' -and (Test-Path -LiteralPath $_ -PathType Leaf) })
    $taskFiles = @($mdFiles | Where-Object { $_ -match '^docs/tasks/[^/]+/[^/]+\.md$' -and $_ -notmatch '/(README|template)\.md$' })
    $requiredKeys = @('id', 'title', 'track', 'stage', 'status', 'issue', 'blocked_by', 'repo', 'files', 'profile')

    foreach ($taskFile in $taskFiles) {
        $raw = Get-Content -LiteralPath $taskFile -Raw
        if ($raw -notmatch '(?s)^---\r?\n(.*?)\r?\n---') {
            $g2Errors.Add("G2: missing YAML front matter in '$taskFile'")
            continue
        }
        $fm = $Matches[1]
        foreach ($key in $requiredKeys) {
            if ($fm -notmatch "(?m)^${key}\s*:") {
                $g2Errors.Add("G2: missing front-matter key '$key' in '$taskFile'")
            }
        }
    }

    $linkRegex = [regex]'\[[^\]]+\]\(([^)\s]+)\)'
    foreach ($mdFile in $mdFiles) {
        $dir = [System.IO.Path]::GetDirectoryName($mdFile)
        $lines = Get-Content -LiteralPath $mdFile
        $inCodeBlock = $false
        for ($i = 0; $i -lt $lines.Count; $i++) {
            $line = $lines[$i]
            if ($line -match '^\s*```') {
                $inCodeBlock = -not $inCodeBlock
                continue
            }
            if ($inCodeBlock) { continue }

            foreach ($m in $linkRegex.Matches($line)) {
                $target = $m.Groups[1].Value
                if ($target -match '^(https?://|mailto:|#)') { continue }

                $cleanTarget = ($target -split '#', 2)[0]
                if ([string]::IsNullOrWhiteSpace($cleanTarget)) { continue }

                $resolved = if ($dir) { Join-Path $dir $cleanTarget } else { $cleanTarget }
                if (-not (Test-Path -LiteralPath $resolved)) {
                    $g2Errors.Add("G2: broken link '$target' in '${mdFile}:$($i + 1)'")
                }
            }
        }
    }

    if ($g2Errors.Count -eq 0) {
        Write-Host "G2 (docs-and-tasks): PASS ($($mdFiles.Count) markdown files, $($taskFiles.Count) task files)"
    } else {
        Write-Host "G2 (docs-and-tasks): FAIL ($($g2Errors.Count) issue(s))"
        $g2Errors | ForEach-Object { Write-Host "  $_"; $failures.Add($_) }
    }

    # --- G3: PowerShell script syntax ---
    $g3Errors = [System.Collections.Generic.List[string]]::new()
    $psFiles = @($trackedFiles | Where-Object { $_ -match '^tools/.*\.ps1$' -and (Test-Path -LiteralPath $_ -PathType Leaf) })

    foreach ($psFile in $psFiles) {
        $tokens = $null
        $parseErrors = $null
        $fullPath = (Resolve-Path -LiteralPath $psFile).Path
        [void][System.Management.Automation.Language.Parser]::ParseFile($fullPath, [ref]$tokens, [ref]$parseErrors)
        foreach ($err in $parseErrors) {
            $g3Errors.Add("G3: syntax error in '${psFile}:$($err.Extent.StartLineNumber)': $($err.Message)")
        }
    }

    if ($g3Errors.Count -eq 0) {
        Write-Host "G3 (scripts): PASS ($($psFiles.Count) script(s))"
    } else {
        Write-Host "G3 (scripts): FAIL ($($g3Errors.Count) issue(s))"
        $g3Errors | ForEach-Object { Write-Host "  $_"; $failures.Add($_) }
    }

    if ($failures.Count -gt 0) {
        exit 1
    }
} finally {
    Pop-Location
}
