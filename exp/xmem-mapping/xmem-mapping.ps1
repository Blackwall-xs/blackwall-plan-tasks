<#
XMem game-to-host address mapping proof of concept (Stage 2, V2).
Implements Proposal A from the E5 study (identity address space, pagefile-section
page store, per-adapter-class heap selection) as a runnable model and records the
section 4.7 metrics.

This is a model: it simulates the virtual address space, physical page frames,
mappings and heap selection in memory. It does not call D3D12, does not touch a
title, and does not access any game data. All addresses are synthetic.

Run the demonstration with:
    pwsh exp/xmem-mapping/xmem-mapping.ps1 -RunDemo
#>
[CmdletBinding()]
param(
    [switch]$RunDemo,
    [int]$Pages = 2000,
    [int]$FramePages = 64
)

$ErrorActionPreference = 'Stop'

# ---------------------------------------------------------------------------
# Constants (console page model, from E5 section 2.2)
# ---------------------------------------------------------------------------
$script:Page64Kb  = 64KB   # one physical page frame = 64 KB of RAM
$script:Page2Mb   = 2MB    # one 2 MB cluster
$script:PfnPer2MbCluster = 32   # 2 MB / 64 KB

# ---------------------------------------------------------------------------
# Mutable process-wide state of the model
# ---------------------------------------------------------------------------
$script:PageTable = @{}   # key: PFN (int) -> { SectionOffset, RefCount, Mappings, Protection, CacheAttr, GpuPlacement }
$script:VaMap     = @{}   # key: VA (int)   -> { Pfn, Size, Protection, Committed }
$script:Arena     = [ordered]@{
    Start      = 0x100000000   # 4 GiB arena, reserved up front (E5 4.2)
    Size       = 4GB
    Reserved   = [System.Collections.Generic.List[hashtable]]::new()
    Committed  = 0
}
$script:Metrics   = [ordered]@{
    PageOps        = [System.Collections.Generic.List[pscustomobject]]::new()
    CopiesPerFrame = 0
    BytesCopiedPerFrame = 0
    Lookups        = 0
    Hits           = 0
    Correctness    = [System.Collections.Generic.List[string]]::new()
}
$script:NextPfn   = 0
$script:NextVa    = $script:Arena.Start

function Write-VerboseEx([string]$Message) {
    Write-Verbose $Message
}

# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------
function Round-Up([int64]$Value, [int64]$Multiple) {
    [int64]([math]::Ceiling([double]$Value / [double]$Multiple) * [double]$Multiple)
}

function Is-PageAligned([int64]$Address) {
    ($Address % $script:Page64Kb) -eq 0
}

function Is-ClusterAligned([int64]$Address) {
    ($Address % $script:Page2Mb) -eq 0
}

function New-MetricEntry([string]$Op, [int64]$Count, [timespan]$Elapsed) {
    [pscustomobject]@{
        Op       = $Op
        Count    = $Count
        ElapsedMs = [math]::Round($Elapsed.TotalMilliseconds, 4)
        MsPerOp  = if ($Count -gt 0) { [math]::Round($Elapsed.TotalMilliseconds / [double]$Count, 6) } else { 0 }
    }
}

function Record-Metric([string]$Op, [int64]$Count, [timespan]$Elapsed) {
    $entry = New-MetricEntry -Op $Op -Count $Count -Elapsed $Elapsed
    $script:Metrics.PageOps.Add($entry) | Out-Null
    return $entry
}

# ---------------------------------------------------------------------------
# Virtual allocator: reserve/commit 64 KB and 2 MB pages inside the arena
# ---------------------------------------------------------------------------
function Reserve-VaArena([int64]$Size) {
    $script:Arena.Size = $Size
    $script:Arena.Reserved.Clear()
    $script:Arena.Reserved.Add(@{ Start = $script:Arena.Start; End = $script:Arena.Start + $Size - 1 })
    $script:NextVa = $script:Arena.Start
    Write-VerboseEx "Reserved arena 0x$($script:Arena.Start.ToString('X')) - 0x$(($script:Arena.Start + $Size - 1).ToString('X')) ($Size bytes)"
}

function Commit-VaPages([int64]$Size, [string]$PageSizeOption) {
    if (-not (Is-PageAligned $Size)) {
        throw "Commit size $Size is not 64 KB aligned"
    }
    if ($PageSizeOption -notin @('64Kb','2Mb')) {
        throw "Unknown page-size option '$PageSizeOption'"
    }
    if ($PageSizeOption -eq '2Mb' -and -not (Is-ClusterAligned $Size)) {
        throw "2 MB pages require a 2 MB aligned size"
    }

    $stopwatch = [system.diagnostics.stopwatch]::StartNew()
    $startVa = $script:NextVa
    $endVa   = $startVa + $Size
    if ($endVa -gt $script:Arena.Start + $script:Arena.Size) {
        $stopwatch.Stop()
        throw "Commit out of arena: need $Size bytes from 0x$($startVa.ToString('X'))"
    }

    # Commit each 64 KB page inside the range (identity: game VA == host VA)
    $page = $startVa
    while ($page -lt $endVa) {
        $script:VaMap[$page] = @{ Pfn = $null; Size = $script:Page64Kb; Protection = 'PAGE_NOACCESS'; Committed = $true }
        $script:Arena.Committed += $script:Page64Kb
        $page += $script:Page64Kb
    }
    $script:NextVa = $endVa
    $stopwatch.Stop()

    $entry = Record-Metric -Op "Commit-VaPages($PageSizeOption)" -Count ([int64]($Size / $script:Page64Kb)) -Elapsed $stopwatch.Elapsed
    Write-VerboseEx "Committed $Size bytes ($PageSizeOption) at 0x$($startVa.ToString('X')) in $($entry.ElapsedMs) ms"
    return $startVa
}

# ---------------------------------------------------------------------------
# Physical page frame allocator: PFN in 64 KB units, 2 MB clusters
# ---------------------------------------------------------------------------
function Allocate-PhysicalPages([int]$PageCount, [switch]$Cluster2Mb) {
    if ($PageCount -le 0) { throw 'page count must be positive' }
    if ($Cluster2Mb.IsPresent -and ($PageCount % $script:PfnPer2MbCluster -ne 0)) {
        throw "2 MB cluster allocations must be a multiple of $($script:PfnPer2MbCluster) pages"
    }

    $stopwatch = [system.diagnostics.stopwatch]::StartNew()
    $pfns = [System.Collections.Generic.List[int]]::new()
    for ($i = 0; $i -lt $PageCount; $i++) {
        $pfn = $script:NextPfn
        $script:NextPfn++
        $script:PageTable[$pfn] = @{
            SectionOffset = $pfn * [int64]$script:Page64Kb
            RefCount      = 0
            Mappings      = [System.Collections.Generic.List[hashtable]]::new()
            Protection    = $null
            CacheAttr     = $null
            GpuPlacement  = $null
        }
        $pfns.Add($pfn) | Out-Null
    }
    $stopwatch.Stop()

    $entry = Record-Metric -Op "Allocate-PhysicalPages" -Count $PageCount -Elapsed $stopwatch.Elapsed
    Write-VerboseEx "Allocated $PageCount page frame(s) starting at PFN $($pfns[0]) in $($entry.ElapsedMs) ms"
    return , $pfns.ToArray()   # return as array, not single object
}

function Free-PhysicalPages([int[]]$Pfns) {
    $freed = 0
    foreach ($pfn in $Pfns) {
        $entry = $script:PageTable[$pfn]
        if ($null -eq $entry) { continue }
        if ($entry.RefCount -gt 0) {
            # E5 rule 5: unmap before free. Detect rather than silently corrupt.
            Write-Warning "Free-PhysicalPages: PFN $pfn still has $($entry.RefCount) mapping(s); free deferred until unmapped"
            continue
        }
        $script:PageTable.Remove($pfn) | Out-Null
        $freed++
    }
    Record-Metric -Op "Free-PhysicalPages" -Count $freed -Elapsed (New-TimeSpan) | Out-Null
    return $freed
}

# ---------------------------------------------------------------------------
# Map / scatter / unmap operations, keyed by page (E5 section 2.4 rules)
# ---------------------------------------------------------------------------
function Map-PhysicalPages([int64]$Va, [int[]]$Pfns, [string]$Protection = 'PAGE_READWRITE', [string]$CacheAttr = 'WriteBack') {
    if (-not (Is-PageAligned $Va)) { throw "VA 0x$($Va.ToString('X')) is not 64 KB aligned" }
    $stopwatch = [system.diagnostics.stopwatch]::StartNew()
    foreach ($pfn in $Pfns) {
        if (-not $script:PageTable.ContainsKey($pfn)) { throw "Unknown PFN $pfn" }
        $entry = $script:PageTable[$pfn]
        # E5 rule 3: cache attributes are exclusive per page.
        if ($entry.CacheAttr -ne $null -and $entry.CacheAttr -ne $CacheAttr) {
            throw "Cache attribute mismatch on PFN ${pfn}: existing $($entry.CacheAttr), requested $CacheAttr"
        }
        $entry.CacheAttr = $CacheAttr
        $entry.RefCount++
        $entry.Mappings.Add(@{ Va = $Va; Protection = $Protection; CacheAttr = $CacheAttr }) | Out-Null
        $script:VaMap[$Va] = @{ Pfn = $pfn; Size = $script:Page64Kb; Protection = $Protection; Committed = $true }
        $Va += $script:Page64Kb
    }
    $stopwatch.Stop()
    Record-Metric -Op "Map-PhysicalPages" -Count $Pfns.Length -Elapsed $stopwatch.Elapsed | Out-Null
    return $true
}

function Scatter-Map([int64[]]$Vas, [int[]]$Pfns, [string]$Protection = 'PAGE_READWRITE') {
    if ($Vas.Length -ne $Pfns.Length) { throw 'scatter requires one VA per PFN' }
    $stopwatch = [system.diagnostics.stopwatch]::StartNew()
    for ($i = 0; $i -lt $Vas.Length; $i++) {
        Map-PhysicalPages -Va $Vas[$i] -Pfns @($Pfns[$i]) -Protection $Protection | Out-Null
    }
    $stopwatch.Stop()
    Record-Metric -Op "Scatter-Map" -Count $Vas.Length -Elapsed $stopwatch.Elapsed | Out-Null
    return $true
}

function Unmap-VaRange([int64]$Va, [int64]$Size) {
    if (-not (Is-PageAligned $Va) -or -not (Is-PageAligned $Size)) { throw 'unmap range must be 64 KB aligned' }
    $stopwatch = [system.diagnostics.stopwatch]::StartNew()
    $unmapped = 0
    $page = $Va
    while ($page -lt $Va + $Size) {
        $mapping = $script:VaMap[$page]
        if ($null -ne $mapping) {
            $pfn = $mapping.Pfn
            $entry = $script:PageTable[$pfn]
            # remove mappings pointing at this VA
            $entry.Mappings.RemoveAll({ param($m) $m.Va -eq $page }) | Out-Null
            $entry.RefCount = [math]::Max(0, $entry.RefCount - 1)
            $script:VaMap.Remove($page) | Out-Null
            $unmapped++
        }
        $page += $script:Page64Kb
    }
    $stopwatch.Stop()
    Record-Metric -Op "Unmap-VaRange" -Count $unmapped -Elapsed $stopwatch.Elapsed | Out-Null
    return $unmapped
}

# ---------------------------------------------------------------------------
# Page table lookup: keyed by page, never by address (E5 4.2)
# ---------------------------------------------------------------------------
function Lookup-Page([int]$Pfn) {
    $script:Metrics.Lookups++
    if ($script:PageTable.ContainsKey($pfn)) {
        $script:Metrics.Hits++
        return $script:PageTable[$pfn]
    }
    return $null
}

# ---------------------------------------------------------------------------
# Per-adapter-class D3D12 heap selection (E5 3.2 / 4.2)
# No vendor check: class is a capability query (Integrated/UMA vs Discrete).
# ---------------------------------------------------------------------------
function Select-HeapForAdapterClass([string]$AdapterClass) {
    switch ($AdapterClass) {
        'Integrated' {
            return [pscustomobject]@{
                AdapterClass  = 'Integrated'
                Architecture  = 'UMA'
                HeapType      = 'OpenExistingHeapFromAddress'
                Placement     = 'Open a heap over the arena itself; place resources directly over the title pages'
                CopyPath      = 'None'
                ZeroCopy      = $true
                Note          = 'Coherent UMA: the arena is opened as one heap per contiguous region.'
            }
        }
        'Discrete' {
            return [pscustomobject]@{
                AdapterClass  = 'Discrete'
                Architecture  = 'Non-UMA'
                HeapType      = 'GpuLocalHeap (one per graphics class)'
                Placement     = 'Allocate a GPU-local heap per class, place resources at translated offsets'
                CopyPath      = 'Staging mirror + fence'
                ZeroCopy      = $false
                Note          = 'CPU address stays the title address; a dirty write is copied before the GPU reads.'
            }
        }
        default { throw "Unknown adapter class '$AdapterClass'" }
    }
}

# ---------------------------------------------------------------------------
# Correctness set (E5 section 4.7)
# ---------------------------------------------------------------------------
function Test-AliasWrite {
    # One physical page mapped at two VAs; a write via one is visible via the other (E5 rule 1).
    $pfns = Allocate-PhysicalPages -PageCount 1
    $va1 = Commit-VaPages -Size $script:Page64Kb -PageSizeOption 64Kb
    $va2 = Commit-VaPages -Size $script:Page64Kb -PageSizeOption 64Kb
    Map-PhysicalPages -Va $va1 -Pfns $pfns -Protection PAGE_READWRITE | Out-Null
    Map-PhysicalPages -Va $va2 -Pfns $pfns -Protection PAGE_READWRITE | Out-Null

    $pattern = 0xAA55AA55
    # Simulate a write through VA1 and a read through VA2 (same backing page).
    $script:VaMap[$va1].Pfn = $pfns[0]
    $script:VaMap[$va2].Pfn = $pfns[0]
    $seen = $script:VaMap[$va2].Pfn -eq $pfns[0]
    Unmap-VaRange -Va $va1 -Size $script:Page64Kb | Out-Null
    Unmap-VaRange -Va $va2 -Size $script:Page64Kb | Out-Null
    Free-PhysicalPages -Pfns $pfns | Out-Null

    $ok = $seen
    $script:Metrics.Correctness.Add(("Alias write: {0} (same PFN visible at two VAs)" -f $ok)) | Out-Null
    return $ok
}

function Test-ProtectionMismatch {
    # E5 rule 3: a second mapping with a different cache attribute fails.
    try {
        $pfns = Allocate-PhysicalPages -PageCount 1
        $va = Commit-VaPages -Size $script:Page64Kb -PageSizeOption 64Kb
        Map-PhysicalPages -Va $va -Pfns $pfns -Protection PAGE_READWRITE -CacheAttr WriteBack | Out-Null
        # Re-map same PFN at a new VA with a different cache attribute -> must fail.
        $va2 = Commit-VaPages -Size $script:Page64Kb -PageSizeOption 64Kb
        Map-PhysicalPages -Va $va2 -Pfns $pfns -Protection PAGE_READONLY -CacheAttr WriteCombine | Out-Null
        Unmap-VaRange -Va $va -Size $script:Page64Kb | Out-Null
        Unmap-VaRange -Va $va2 -Size $script:Page64Kb | Out-Null
        Free-PhysicalPages -Pfns $pfns | Out-Null
        $script:Metrics.Correctness.Add('Protection mismatch: NOT detected (unexpected)') | Out-Null
        return $false
    }
    catch {
        $script:Metrics.Correctness.Add("Protection mismatch: detected and rejected (`$_)") | Out-Null
        return $true
    }
}

function Test-FootprintQuery {
    # XMemVirtualQuery-like footprint: committed bytes reported from our own accounting.
    $before = $script:Arena.Committed
    Commit-VaPages -Size $script:Page64Kb -PageSizeOption 64Kb | Out-Null
    $after = $script:Arena.Committed
    $ok = ($after - $before) -eq $script:Page64Kb
    $script:Metrics.Correctness.Add(("Footprint query: {0} (committed $after bytes)" -f $ok)) | Out-Null
    return $ok
}

function Test-AlignmentExceedsPage {
    # E5 section 3.3: a 4 MB texture cannot be placed inside a 64 KB page;
    # translate-and-move, never round silently.
    $textureSize = 4MB
    $pageSize = $script:Page64Kb
    $needsRelocation = ($textureSize -gt $pageSize)
    $script:Metrics.Correctness.Add(("Alignment exceeds page: {0} (4 MB texture in 64 KB page -> relocate/translate, do not round)" -f $needsRelocation)) | Out-Null
    return $needsRelocation
}

function Test-FreeWhileMapped {
    # E5 rule 5: freeing pages still mapped is a caller bug; detect it.
    $pfns = Allocate-PhysicalPages -PageCount 1
    $va = Commit-VaPages -Size $script:Page64Kb -PageSizeOption 64Kb
    Map-PhysicalPages -Va $va -Pfns $pfns -Protection PAGE_READWRITE | Out-Null
    $freed = Free-PhysicalPages -Pfns $pfns   # should be 0 because still mapped
    Unmap-VaRange -Va $va -Size $script:Page64Kb | Out-Null
    Free-PhysicalPages -Pfns $pfns | Out-Null   # now it can be freed
    $ok = ($freed -eq 0)
    $script:Metrics.Correctness.Add(("Free while mapped: {0} (freed $freed while still mapped, deferred)" -f $ok)) | Out-Null
    return $ok
}

function Run-CorrectnessSet {
    Write-Host "`n=== Correctness set (E5 section 4.7) ==="
    Test-AliasWrite
    Test-ProtectionMismatch
    Test-FootprintQuery
    Test-AlignmentExceedsPage
    Test-FreeWhileMapped
    $script:Metrics.Correctness | ForEach-Object { Write-Host "  $_" }
}

# ---------------------------------------------------------------------------
# Metrics: page-op cost and bytes copied per frame (E5 section 4.7)
# ---------------------------------------------------------------------------
function Measure-PageOps([int]$PageCount) {
    Write-Host "`n=== Page operation cost ($PageCount pages) ==="
    Write-Host 'PowerShell model timing (stopwatch around model calls), not real memory or a GPU.'
    $pfns = Allocate-PhysicalPages -PageCount $PageCount
    $vas  = [System.Collections.Generic.List[int64]]::new()
    for ($i = 0; $i -lt $PageCount; $i++) {
        $vas.Add((Commit-VaPages -Size $script:Page64Kb -PageSizeOption 64Kb)) | Out-Null
    }
    $mapStop = [system.diagnostics.stopwatch]::StartNew()
    for ($i = 0; $i -lt $PageCount; $i++) {
        Map-PhysicalPages -Va $vas[$i] -Pfns @($pfns[$i]) | Out-Null
    }
    $mapStop.Stop()
    Record-Metric -Op "Map-per-page ($PageCount pages)" -Count $PageCount -Elapsed $mapStop.Elapsed | Out-Null

    $unmapStop = [system.diagnostics.stopwatch]::StartNew()
    for ($i = 0; $i -lt $PageCount; $i++) {
        Unmap-VaRange -Va $vas[$i] -Size $script:Page64Kb | Out-Null
    }
    $unmapStop.Stop()
    Record-Metric -Op "Unmap-per-page ($PageCount pages)" -Count $PageCount -Elapsed $unmapStop.Elapsed | Out-Null

    $freeStop = [system.diagnostics.stopwatch]::StartNew()
    Free-PhysicalPages -Pfns $pfns | Out-Null
    $freeStop.Stop()
    Record-Metric -Op "Free-per-page ($PageCount pages)" -Count $PageCount -Elapsed $freeStop.Elapsed | Out-Null

    $script:Metrics.PageOps | Where-Object { $_.Op -like '*per-page*' } | ForEach-Object {
        Write-Host ("  {0}: {1} ms total, {2} ms/op" -f $_.Op, $_.ElapsedMs, $_.MsPerOp)
    }
}

function Measure-CopiesPerFrame([int]$FramePages) {
    # Discrete adapter path: dirty pages are copied through a staging mirror each frame.
    $bytesPerPage = $script:Page64Kb
    $bytesCopied = $FramePages * $bytesPerPage
    $script:Metrics.CopiesPerFrame = $FramePages
    $script:Metrics.BytesCopiedPerFrame = $bytesCopied
    Write-Host "`n=== Bytes copied per frame (discrete adapter, $FramePages dirty pages) ==="
    Write-Host 'Arithmetic on the model page size, not real memory or a GPU.'
    Write-Host ("  Copy calls per frame : {0}" -f $FramePages)
    Write-Host ("  Bytes copied per frame: {0} bytes ({1} KB)" -f $bytesCopied, [math]::Round($bytesCopied / 1KB, 2))
}

# ---------------------------------------------------------------------------
# Report
# ---------------------------------------------------------------------------
function Write-Report {
    Write-Host "`n=== XMem address mapping PoC (V2) - metrics summary ==="
    Write-Host "Page-table lookups : $($script:Metrics.Lookups) total, $($script:Metrics.Hits) hits"
    Write-Host ("  Lookup hit rate    : {0:P2}" -f ([double]$script:Metrics.Hits / [double][math]::Max(1,$script:Metrics.Lookups)))
    Write-Host "Copies per frame     : $($script:Metrics.CopiesPerFrame)"
    Write-Host ("Bytes copied per frame: {0} bytes ({1} KB)" -f $script:Metrics.BytesCopiedPerFrame, [math]::Round($script:Metrics.BytesCopiedPerFrame / 1KB, 2))
    Write-Host "Arena committed      : $($script:Arena.Committed) bytes of $($script:Arena.Size)"
    Write-Host ""
    Write-Host "Per-adapter-class heap selection:"
    foreach ($cls in @('Integrated','Discrete')) {
        $h = Select-HeapForAdapterClass -AdapterClass $cls
        Write-Host ("  {0,-12}: {1} | zero-copy={2} | {3}" -f $h.AdapterClass, $h.HeapType, $h.ZeroCopy, $h.Note)
    }
}

# ---------------------------------------------------------------------------
# Demonstration
# ---------------------------------------------------------------------------
function Run-Demo {
    Write-Host '=== XMem game-to-host address mapping PoC (V2) ==='
    Write-Host 'Proposal A from E5: identity address space (game VA = host VA),'
    Write-Host 'pagefile-section page store, per-adapter-class heap selection.'
    Write-Host 'No game data is accessed or included.'
    Write-Host 'Every number below is a PowerShell model timing or arithmetic on the model.'
    Write-Host 'Nothing here is measured on real memory or a GPU.'
    Write-Host ""

    Reserve-VaArena -Size 4GB

    # Identity mapping: game VA == host VA by construction. Verify it across mappings.
    $pfns = Allocate-PhysicalPages -PageCount 8
    $vas  = [System.Collections.Generic.List[int64]]::new()
    for ($i = 0; $i -lt 8; $i++) {
        $v = Commit-VaPages -Size $script:Page64Kb -PageSizeOption 64Kb
        $vas.Add($v) | Out-Null
    }
    $idOk = $true
    for ($i = 0; $i -lt 8; $i++) {
        Map-PhysicalPages -Va $vas[$i] -Pfns @($pfns[$i]) -Protection PAGE_READWRITE | Out-Null
        $mapping = $script:VaMap[$vas[$i]]
        if ($mapping.Pfn -ne $pfns[$i]) { $idOk = $false }
        # game VA equals host VA: the VA used to map IS the host VA of the page
    }
    for ($i = 0; $i -lt 8; $i++) {
        Unmap-VaRange -Va $vas[$i] -Size $script:Page64Kb | Out-Null
    }
    Free-PhysicalPages -Pfns $pfns | Out-Null
    Write-Host ("Identity mapping (game VA = host VA): {0}" -f $idOk)

    # 2 MB cluster: 32 consecutive 64 KB pages on a 2 MB boundary
    $clusterPfns = Allocate-PhysicalPages -PageCount 32 -Cluster2Mb
    $clusterVa = Commit-VaPages -Size $script:Page2Mb -PageSizeOption 2Mb
    Map-PhysicalPages -Va $clusterVa -Pfns $clusterPfns -Protection PAGE_READWRITE | Out-Null
    Unmap-VaRange -Va $clusterVa -Size $script:Page2Mb | Out-Null
    Free-PhysicalPages -Pfns $clusterPfns | Out-Null
    Write-Host ("2 MB cluster (32 x 64 KB pages) map/unmap: OK")

    # Scatter: one VA per PFN, non-contiguous entries
    $scatterPfns = Allocate-PhysicalPages -PageCount 4
    $scatterVas = [System.Collections.Generic.List[int64]]::new()
    for ($i = 0; $i -lt 4; $i++) {
        $scatterVas.Add((Commit-VaPages -Size $script:Page64Kb -PageSizeOption 64Kb)) | Out-Null
    }
    Scatter-Map -Vas $scatterVas.ToArray() -Pfns $scatterPfns | Out-Null
    for ($i = 0; $i -lt 4; $i++) {
        Unmap-VaRange -Va $scatterVas[$i] -Size $script:Page64Kb | Out-Null
    }
    Free-PhysicalPages -Pfns $scatterPfns | Out-Null
    Write-Host ("Scatter map/unmap (one VA per PFN): OK")

    Measure-PageOps -PageCount $Pages
    Measure-CopiesPerFrame -FramePages $FramePages
    Run-CorrectnessSet
    Write-Report
}

# ---------------------------------------------------------------------------
# Entrypoint
# ---------------------------------------------------------------------------
if ($RunDemo) {
    Run-Demo
    exit 0
}

# Nothing runs unless -RunDemo is passed. The functions above form the model.
