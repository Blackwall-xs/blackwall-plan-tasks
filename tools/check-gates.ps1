<#
check-gates.ps1 - Local and CI gate checks for blackwall-plan-tasks.

Gates:
  G1 (hygiene)        : No personal or external-machine paths, and no
                        binary/game-asset files, in git.
  G2 (docs-and-tasks) : Valid task front matter (keys, values, file name
                        against the ID, track against the folder, and the
                        issue number a title carries against the issue
                        field) and resolving relative markdown links.
  G3 (scripts)        : PowerShell AST syntax check for every tracked *.ps1.

Exit code 0 only when every gate passes. The gate IDs, the PASS/FAIL lines
and the "  <error>" lines are the contract with CI and with the "Local gates"
section of the PR template; do not change their shape.
#>
[CmdletBinding()]
param(
    # Files exempt from G1's path scan: they either quote a personal path on
    # purpose (AGENTS.md shows what must never be committed) or hold the
    # patterns themselves (this file).
    [string[]]$PathExclusions = @('AGENTS.md', 'tools/check-gates.ps1')
)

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

    # --- G1: Hygiene (personal/external paths & binary/game extensions) ---
    $g1Errors = [System.Collections.Generic.List[string]]::new()
    # Personal-path rules. Each file is matched against every rule, and the
    # rule name goes into the message so a failure says what kind of path it
    # was. Kept in single quotes on purpose: PowerShell must not consume the
    # backslashes, so what the regex engine sees is exactly this text. Every
    # '\\' below is one regex escape for one literal backslash, and '[\\/]'
    # accepts either separator so 'E:\Workspace\...' and 'E:/Workspace/...'
    # both match.
    #
    # The first three are the paths the owner and the other maintainers
    # actually use; the rest catch the same information written any other
    # way (a project root on another drive, a UNC share, a WSL mount, a
    # %USERPROFILE% variable). A path is personal because it is absolute and
    # tied to one machine, not because of one particular drive letter.
    $pathRules = @(
        @{ Name = 'windows-user-profile'; Pattern = '(?i)[A-Z]:[\\/]Users[\\/]' }
        @{ Name = 'posix-home';           Pattern = '(?i)/(?:Users|home)/[A-Za-z0-9._-]+/' }
        @{ Name = 'windows-workspace';    Pattern = '(?i)[A-Z]:[\\/]Workspace(?:[\\/]|$)' }
        @{ Name = 'windows-project-root'; Pattern = '(?i)[A-Z]:[\\/](?:dev|src|code|projects|repos|git|work|scratch|games)[\\/][A-Za-z0-9._-]+' }
        @{ Name = 'unc-share';            Pattern = '(?i)\\\\[A-Za-z0-9._-]+\\[A-Za-z0-9$._-]+' }
        @{ Name = 'profile-variable';     Pattern = '(?i)%(?:USERPROFILE|HOMEPATH)%|\$env:(?:USERPROFILE|HOME)\b' }
        @{ Name = 'wsl-mount';            Pattern = '(?i)/mnt/[a-z]/' }
    )
    $forbiddenExts = @(
        '.exe', '.dll', '.pdb', '.xex', '.xvd', '.wic', '.xvc', '.msi',
        '.bin', '.pak', '.iso', '.zip', '.7z', '.rar', '.tar', '.gz',
        '.mp4', '.mkv', '.webm', '.wav'
    )

    # How much of the matched text to quote back. Enough to fix it, short
    # enough not to paste a whole line of someone's directory into CI logs.
    $matchExcerptLength = 64

    foreach ($relPath in $trackedFiles) {
        if (-not (Test-Path -LiteralPath $relPath -PathType Leaf)) { continue }

        $ext = [System.IO.Path]::GetExtension($relPath).ToLowerInvariant()
        if ($forbiddenExts -contains $ext) {
            $g1Errors.Add("G1: forbidden binary/game-asset extension in '$relPath'")
            continue
        }

        if ($PathExclusions -contains $relPath) { continue }
        # @() is load-bearing: Get-Content returns a bare string for a
        # one-line file, and indexing a bare string yields a character, so
        # without it only the first character of every one-line file was ever
        # scanned.
        $lines = @(Get-Content -LiteralPath $relPath -ErrorAction SilentlyContinue)
        if ($lines.Count -eq 0 -or $null -eq $lines[0]) { continue }
        for ($i = 0; $i -lt $lines.Count; $i++) {
            foreach ($rule in $pathRules) {
                $hit = [regex]::Match($lines[$i], $rule.Pattern)
                if (-not $hit.Success) { continue }
                $excerpt = $hit.Value
                if ($excerpt.Length -gt $matchExcerptLength) {
                    $excerpt = $excerpt.Substring(0, $matchExcerptLength) + '...'
                }
                $g1Errors.Add("G1: personal path match in '${relPath}:$($i + 1)' (rule: $($rule.Name)): $excerpt")
                break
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
    # The only values docs/tasks/README.md allows. 'in progress' or 'Ready'
    # here is live state written into scope, which the two-half split forbids.
    $statusValues = @('open', 'done', 'dropped')
    # Track name -> folder under docs/tasks/. Two of them are not the same
    # word, so this cannot be a string comparison of track and folder.
    $trackFolders = @{ 'bench' = 'bench'; 'study' = 'studies'; 'poc' = 'pocs'; 'core' = 'core' }

    # Zero padding is a file-name convention only (E01-... vs E1), so both
    # sides of the file-name/ID comparison are normalised first.
    function Normalize-TaskId([string]$TaskId) {
        return ($TaskId.Trim().ToUpperInvariant() -replace '^([A-Z])0+([0-9])', '$1$2')
    }

    function Get-FrontMatterValue([string]$FrontMatter, [string]$Key) {
        $m = [regex]::Match($FrontMatter, "(?m)^$([regex]::Escape($Key))\s*:\s*(.*)$")
        if (-not $m.Success) { return $null }
        return ($m.Groups[1].Value -replace '\s+#.*$', '').Trim()
    }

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

        $status = Get-FrontMatterValue $fm 'status'
        if ($status -and ($statusValues -notcontains $status)) {
            $g2Errors.Add("G2: front-matter status '$status' in '$taskFile' is not one of $($statusValues -join '|')")
        }

        $declaredId = Get-FrontMatterValue $fm 'id'
        $fileNameId = ([System.IO.Path]::GetFileNameWithoutExtension($taskFile) -split '-', 2)[0]
        if ($declaredId -and $fileNameId -and ((Normalize-TaskId $declaredId) -ne (Normalize-TaskId $fileNameId))) {
            $g2Errors.Add("G2: front-matter id '$declaredId' does not match the file name '$([System.IO.Path]::GetFileName($taskFile))' in '$taskFile'")
        }

        $track = Get-FrontMatterValue $fm 'track'
        $folder = Split-Path -Leaf (Split-Path -Parent $taskFile)
        if ($track) {
            if (-not $trackFolders.ContainsKey($track)) {
                $g2Errors.Add("G2: front-matter track '$track' in '$taskFile' is not one of $($trackFolders.Keys -join '|')")
            } elseif ($trackFolders[$track] -ne $folder) {
                $g2Errors.Add("G2: front-matter track '$track' belongs in 'docs/tasks/$($trackFolders[$track])/', but the file is in 'docs/tasks/$folder/'")
            }
        }

        # A title may carry its issue number as a trailing '#<number>'
        # ("... console vtable #11"), and it may carry none at all: when six
        # titles held stale numbers they were removed rather than rewritten,
        # so both shapes are in use and a title with no number passes. When a
        # number is there it must equal the issue: field, because that number
        # is what a reader follows. A stale one pointed at issues that did not
        # exist, and E01's '#1' pointed at a real but unrelated issue, which is
        # worse; nothing caught it.
        #
        # Only the trailing number counts. That is the convention the task
        # files actually use, and a '#' anywhere else in a title is prose
        # ("C#", "D3D12 #1 heap"), not a claim about which issue this is.
        #
        # The title is read raw instead of through Get-FrontMatterValue on
        # purpose: that helper strips a trailing ' #<number>' as if it were a
        # YAML comment, which is exactly the text this check has to see.
        $titleLine = [regex]::Match($fm, '(?m)^title\s*:\s*(.*)$')
        # YAML allows a title to be quoted ('title: "..."' or 'title: ''...'''),
        # and a quoted value ends in its closing quote, so matching the number at
        # the very end of the raw text would never see it and the number would
        # drift uncaught. A value that really is a complete quoted scalar - an
        # opening quote, the text, a closing quote and then nothing but
        # whitespace or a comment - is unwrapped first, which is the title as a
        # reader sees it and also copes with a comment after the closing quote.
        # Unwrapping is preferred to matching before a trailing quote because it
        # is one rule for both quote characters and for the unquoted shape.
        #
        # Only a closed value is unwrapped. A title that merely starts with a
        # quote character (an unbalanced quote, or a plain scalar such as
        # "'Tis a console's vtable #99") is left as it is, so the number at its
        # end is still read instead of being cut off at a later apostrophe.
        $titleText = if ($titleLine.Success) { $titleLine.Groups[1].Value.Trim() } else { '' }
        $quotedTitle = [regex]::Match($titleText, '^(["''])(.*)\1\s*(?:#.*)?$')
        if ($quotedTitle.Success) {
            $titleText = $quotedTitle.Groups[2].Value.Trim()
        }
        # '(?<![\w#])' keeps a '#' glued to a word ("C#12") from reading as a
        # number, and requiring a trailing position keeps a bare number
        # ("XMem memory mapping integration") from doing so.
        $titleIssue = if ($titleLine.Success) {
            [regex]::Match($titleText, '(?<![\w#])#(\d+)\s*$')
        }
        # issue: 0 is the template's placeholder and means "no issue declared
        # yet", so it skips the comparison instead of failing on it.
        #
        # Both sides are read as 64-bit integers and compared only once both
        # parse. A title can carry a number too large for [int] ('#99999999999'
        # made the cast throw, which ended the run before G2 and G3 printed),
        # and a number the gate cannot parse is a number it cannot check, so it
        # is reported as a finding rather than skipped in silence.
        $issueValue = Get-FrontMatterValue $fm 'issue'
        if ($titleIssue.Success) {
            $titleNumberText = $titleIssue.Groups[1].Value
            $titleNumber = [long]0
            $issueNumber = [long]0
            $titleIsNumber = [long]::TryParse($titleNumberText, [ref]$titleNumber)
            $issueIsNumber = [bool]($issueValue -and [long]::TryParse($issueValue, [ref]$issueNumber))
            if ($issueIsNumber -and $issueNumber -eq 0) {
                # The template's placeholder: no issue declared yet.
            } elseif (-not ($titleIsNumber -and $issueIsNumber)) {
                $g2Errors.Add("G2: title issue number '#$titleNumberText' in '$taskFile' cannot be compared with the front-matter issue '$issueValue'")
            } elseif ($titleNumber -ne $issueNumber) {
                $g2Errors.Add("G2: title issue number '#$titleNumber' in '$taskFile' does not match the front-matter issue '$issueNumber'")
            }
        }
    }

    # A link may carry a title after the target ("[x](a.md \"the a file\")"),
    # and a target may be wrapped in angle brackets. Both used to make the
    # whole link invisible to this gate, so the link was never checked.
    $linkRegex = [regex]'!?\[[^\]]*\]\(\s*<?([^)>\s]+)>?(?:\s+(?:"[^"]*"|''[^'']*''))?\s*\)'
    # Inline code is not markdown, so a link-looking thing inside backticks is
    # not checked (and must not be).
    $inlineCodeRegex = [regex]'`[^`]*`'

    foreach ($mdFile in $mdFiles) {
        $dir = [System.IO.Path]::GetDirectoryName($mdFile)
        # @() for the same reason as in G1: a one-line file must still be read
        # as one line, not as its first character.
        $lines = @(Get-Content -LiteralPath $mdFile)
        if ($lines.Count -eq 0 -or $null -eq $lines[0]) { continue }
        $inCodeBlock = $false
        for ($i = 0; $i -lt $lines.Count; $i++) {
            $line = $lines[$i]
            if ($line -match '^\s*```') {
                $inCodeBlock = -not $inCodeBlock
                continue
            }
            if ($inCodeBlock) { continue }

            $scanLine = $inlineCodeRegex.Replace($line, '')
            foreach ($m in $linkRegex.Matches($scanLine)) {
                $target = $m.Groups[1].Value
                if ($target -match '^(https?://|mailto:|tel:|#)') { continue }
                # Template placeholders and other substitutions are not paths.
                if ($target -match '[{}<>]') { continue }

                $cleanTarget = ($target -split '#', 2)[0]
                if ([string]::IsNullOrWhiteSpace($cleanTarget)) { continue }
                try { $cleanTarget = [System.Uri]::UnescapeDataString($cleanTarget) } catch { }

                # A leading slash means repo root, not "next to this file".
                $resolved = if ($cleanTarget -match '^[/\\]') {
                    Join-Path $RepoRoot ($cleanTarget -replace '^[/\\]+', '')
                } elseif ($dir) {
                    Join-Path $dir $cleanTarget
                } else {
                    $cleanTarget
                }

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
    # Every tracked script, not only tools/*.ps1: a demo or a helper under
    # exp/ breaks CI just as hard when it does not parse.
    $g3Errors = [System.Collections.Generic.List[string]]::new()
    $psFiles = @($trackedFiles | Where-Object { $_ -match '\.ps1$' -and (Test-Path -LiteralPath $_ -PathType Leaf) })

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
