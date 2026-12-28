<#
.SYNOPSIS
    Long-duration soak test for THE LIVING FRONTIER (stability, memory growth, database growth).

.DESCRIPTION
    Runs a listen server plus N synthetic clients for -Minutes and samples, every -SampleSeconds:
      * total working set of every LivingFrontier process (server + clients)
      * per-process memory and CPU
      * server and client log sizes
    At the end it records database size / row counts (via the local docker compose stack), counts
    fatal errors and ensures, detects an early process exit, and writes a Markdown report with a
    sample table and computed hourly growth.

    Unlike multiplayer_harness.ps1 this runs no gameplay probes: it is a stability measurement,
    not a regression gate. It stops every LivingFrontier process at the start and the end, so do
    not run it while another harness/build is active.

.PARAMETER Minutes
    Session length in minutes (default 10). Fractional values are allowed.

.PARAMETER ClientCount
    Synthetic clients (default 2). Each client is a real game process.

.PARAMETER SampleSeconds
    Sampling interval in seconds (default 30).

.PARAMETER ReportPath
    Markdown report path. Defaults to Documentation/AUDITS/<date>-soak-<minutes>m.md

.PARAMETER ServerStartTimeoutSeconds
    How long to wait for the listen server to bind port 7777 (default 180).

.PARAMETER SkipDb
    Skip the PostgreSQL size/row query (e.g. when the stack is not running).

.EXAMPLE
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File Tools\build-tools\soak_test.ps1 -Minutes 10

.EXAMPLE
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File Tools\build-tools\soak_test.ps1 -Minutes 3 -ClientCount 5 -SampleSeconds 15
#>
[CmdletBinding()]
param(
    [double]$Minutes = 10,
    [int]$ClientCount = 2,
    [int]$SampleSeconds = 30,
    [string]$ReportPath,
    [int]$ServerStartTimeoutSeconds = 180,
    [switch]$SkipDb
)

$ErrorActionPreference = 'Stop'

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$exe = Join-Path $repoRoot 'Game\Binaries\Win64\LivingFrontier.exe'
$cookedLogs = Join-Path $repoRoot 'Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs'
$serverLog = Join-Path $cookedLogs 'LivingFrontier.log'

if (-not (Test-Path $exe)) {
    throw "Game executable not found: $exe. Build the Game target first (Tools/build-tools/build.ps1)."
}
if ($Minutes -le 0) { throw "Minutes must be positive." }
if ($SampleSeconds -lt 5) { throw "SampleSeconds must be at least 5." }
if (-not $ReportPath) {
    $stamp = Get-Date -Format 'yyyy-MM-dd'
    $ReportPath = Join-Path $repoRoot ("Documentation\AUDITS\{0}-soak-{1}m.md" -f $stamp, $Minutes)
}
New-Item -ItemType Directory -Force -Path $cookedLogs | Out-Null
New-Item -ItemType Directory -Force -Path (Split-Path $ReportPath -Parent) | Out-Null
$csvPath = [IO.Path]::ChangeExtension($ReportPath, '.csv')

$clientLogs = @()
for ($i = 1; $i -le $ClientCount; $i++) {
    $clientLogs += Join-Path $cookedLogs "client$i.log"
}

<#
    Reads database size and a couple of row counts from the local compose stack. Returns $null
    (and a warning) rather than failing the soak when the stack is not running: a soak of the
    game is still meaningful without the backend, and a missing database must not look like a
    crash.
#>
function Get-LfDatabaseStats {
    $service = if ($env:LF_OPS_PG_SERVICE) { $env:LF_OPS_PG_SERVICE } else { 'postgres' }
    $user = if ($env:LF_OPS_PG_USER) { $env:LF_OPS_PG_USER } else { 'livingfrontier' }
    $db = if ($env:LF_OPS_PG_DB) { $env:LF_OPS_PG_DB } else { 'nakama' }
    $sql = "SELECT pg_database_size(current_database()), (SELECT count(*) FROM storage), (SELECT count(*) FROM storage WHERE collection='lf_character');"
    try {
        $out = & docker compose --project-directory $repoRoot exec -T $service psql -U $user -d $db -t -A -c $sql 2>$null
        if ($LASTEXITCODE -ne 0 -or -not $out) { throw 'psql returned no data' }
        $parts = ($out | Where-Object { $_ -match '\|' } | Select-Object -First 1) -split '\|'
        if ($parts.Count -lt 3) { throw "unexpected psql output: $out" }
        return [pscustomobject]@{
            Bytes       = [double]$parts[0]
            StorageRows = [int]$parts[1]
            Characters  = [int]$parts[2]
        }
    }
    catch {
        Write-Host "   (database stats unavailable: $($_.Exception.Message))" -ForegroundColor Yellow
        return $null
    }
}

Write-Host "== Stopping any stale game processes ==" -ForegroundColor Cyan
Get-Process LivingFrontier -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Seconds 2
Remove-Item $serverLog -Force -ErrorAction SilentlyContinue
foreach ($l in $clientLogs) { Remove-Item $l -Force -ErrorAction SilentlyContinue }

$commonArgs = @('-log', '-nullrhi', '-unattended', '-nosound', '-windowed', '-ResX=640', '-ResY=480')
$server = $null
$clients = @()
$samples = New-Object System.Collections.Generic.List[object]
$aborted = $false
$abortReason = ''
$startedAt = Get-Date

try {
    Write-Host "== Starting listen server on 7777 ==" -ForegroundColor Cyan
    $serverArgs = @('"LandingBasin?Listen"', '-port=7777', '-lfautotest', '-lfephemeralidentity') + $commonArgs + @("-abslog=$serverLog")
    $server = Start-Process -FilePath $exe -ArgumentList $serverArgs -PassThru -WindowStyle Hidden
    Write-Host "   server pid $($server.Id)"

    $bound = $false
    $deadline = (Get-Date).AddSeconds($ServerStartTimeoutSeconds)
    while ((Get-Date) -lt $deadline) {
        Start-Sleep -Milliseconds 500
        if (Test-Path $serverLog) {
            if (Select-String -Path $serverLog -Pattern 'IpNetDriver listening on port 7777' -Quiet -ErrorAction SilentlyContinue) {
                $bound = $true; break
            }
        }
        if ($server.HasExited) { break }
    }
    if (-not $bound) {
        $tail = if (Test-Path $serverLog) { (Get-Content $serverLog -Tail 12 -ErrorAction SilentlyContinue) -join [Environment]::NewLine } else { '' }
        throw "Server did not bind port 7777 within ${ServerStartTimeoutSeconds}s. Log: $serverLog`n$tail"
    }
    Write-Host "   net driver bound on 7777" -ForegroundColor Green

    Write-Host "== Starting $ClientCount client(s) ==" -ForegroundColor Cyan
    for ($i = 0; $i -lt $ClientCount; $i++) {
        $clientArgs = @('127.0.0.1:7777') + $commonArgs + @('-lfephemeralidentity', "-abslog=$($clientLogs[$i])")
        $clients += Start-Process -FilePath $exe -ArgumentList $clientArgs -PassThru -WindowStyle Hidden
        Write-Host "   client $($i + 1) pid $($clients[$i].Id)"
        Start-Sleep -Seconds 4
    }

    # Wait for every client to be welcomed so the soak measures gameplay, not startup races.
    $waitStarted = Get-Date
    $welcomed = 0
    while (((Get-Date) - $waitStarted).TotalSeconds -lt 180) {
        $welcomed = 0
        foreach ($l in $clientLogs) {
            if ((Test-Path $l) -and (Select-String -Path $l -Pattern 'Welcomed by server' -Quiet -ErrorAction SilentlyContinue)) { $welcomed++ }
        }
        if ($welcomed -ge $ClientCount) { break }
        Start-Sleep -Seconds 2
    }
    Write-Host ("   {0} of {1} client(s) welcomed" -f $welcomed, $ClientCount) -ForegroundColor Cyan

    $dbBefore = $null
    if (-not $SkipDb) {
        $dbBefore = Get-LfDatabaseStats
    }

    Write-Host ("== Soaking for {0} minute(s), sampling every {1}s ==" -f $Minutes, $SampleSeconds) -ForegroundColor Cyan
    $endAt = (Get-Date).AddMinutes($Minutes)
    $sampleIndex = 0
    while ((Get-Date) -lt $endAt) {
        $sampleIndex++
        $procs = @(Get-Process LivingFrontier -ErrorAction SilentlyContinue)
        $totalWs = 0
        $totalPrivate = 0
        foreach ($p in $procs) {
            try {
                $totalWs += $p.WorkingSet64
                $totalPrivate += $p.PrivateMemorySize64
            } catch { }
        }
        $serverAlive = $server -and -not $server.HasExited
        $clientsAlive = @($clients | Where-Object { $_ -and -not $_.HasExited }).Count
        $srvBytes = if (Test-Path $serverLog) { (Get-Item $serverLog).Length } else { 0 }

        $sample = [pscustomobject]@{
            ElapsedSeconds = [math]::Round(((Get-Date) - $startedAt).TotalSeconds, 1)
            Processes      = $procs.Count
            ServerAlive    = $serverAlive
            ClientsAlive   = $clientsAlive
            WorkingSetMB   = [math]::Round($totalWs / 1MB, 1)
            PrivateMB      = [math]::Round($totalPrivate / 1MB, 1)
            ServerLogKB    = [math]::Round($srvBytes / 1KB, 1)
        }
        $samples.Add($sample)
        Write-Host ("   t={0,6:N0}s  procs={1}  ws={2,7:N1} MB  private={3,7:N1} MB  serverlog={4,7:N0} KB" -f `
            $sample.ElapsedSeconds, $sample.Processes, $sample.WorkingSetMB, $sample.PrivateMB, $sample.ServerLogKB)

        if (-not $serverAlive) { $aborted = $true; $abortReason = 'the listen server exited during the soak'; break }
        if ($clientsAlive -lt $ClientCount) {
            $aborted = $true; $abortReason = "$clientsAlive of $ClientCount client(s) exited during the soak"; break
        }
        Start-Sleep -Seconds $SampleSeconds
    }

    $dbAfter = $null
    if (-not $SkipDb) { $dbAfter = Get-LfDatabaseStats }
}
finally {
    Write-Host "== Stopping processes ==" -ForegroundColor Cyan
    foreach ($p in @($clients) + @($server)) {
        if ($p -and -not $p.HasExited) { $p | Stop-Process -Force -ErrorAction SilentlyContinue }
    }
    Start-Sleep -Seconds 2
    Get-Process LivingFrontier -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
    $releaseDeadline = (Get-Date).AddSeconds(20)
    while ((Get-Date) -lt $releaseDeadline) {
        if (@(Get-Process LivingFrontier -ErrorAction SilentlyContinue).Count -eq 0) { break }
        Start-Sleep -Milliseconds 250
    }
}

# --- Analyse the run ---
$serverText = if (Test-Path $serverLog) { Get-Content $serverLog -Raw } else { '' }
$fatalCount = ([regex]::Matches($serverText, 'Fatal error|LogWindows: Error|EXCEPTION_ACCESS_VIOLATION')).Count
$ensureCount = ([regex]::Matches($serverText, 'Handled ensure|Ensure condition failed')).Count
$clientFatal = 0
foreach ($l in $clientLogs) {
    if (Test-Path $l) {
        $t = Get-Content $l -Raw
        $clientFatal += ([regex]::Matches($t, 'Fatal error|LogWindows: Error|EXCEPTION_ACCESS_VIOLATION')).Count
    }
}

$first = if ($samples.Count -gt 0) { $samples[0] } else { $null }
$last = if ($samples.Count -gt 0) { $samples[$samples.Count - 1] } else { $null }
$durationSeconds = if ($last) { $last.ElapsedSeconds } else { 0 }
$growthMB = if ($first -and $last) { [math]::Round($last.WorkingSetMB - $first.WorkingSetMB, 1) } else { 0 }
$growthPerHour = if ($durationSeconds -gt 60) { [math]::Round($growthMB * (3600.0 / $durationSeconds), 1) } else { 0 }
$peakMB = if ($samples.Count -gt 0) { ($samples | Measure-Object -Property WorkingSetMB -Maximum).Maximum } else { 0 }

$dbLine = 'database stats skipped (-SkipDb)'
if ($dbBefore -and $dbAfter) {
    $dbGrowth = [math]::Round(($dbAfter.Bytes - $dbBefore.Bytes) / 1MB, 2)
    $dbLine = ("{0:N2} MB -> {1:N2} MB (+{2:N2} MB); storage rows {3} -> {4}; characters {5} -> {6}" -f `
        ($dbBefore.Bytes / 1MB), ($dbAfter.Bytes / 1MB), $dbGrowth, `
        $dbBefore.StorageRows, $dbAfter.StorageRows, $dbBefore.Characters, $dbAfter.Characters)
}

# Pass criteria: the session ran its full length, nothing crashed, no fatal error was logged.
$fullLength = -not $aborted -and $durationSeconds -ge ([math]::Max(30, ($Minutes * 60) - ($SampleSeconds * 2)))
$passed = $fullLength -and $fatalCount -eq 0 -and $clientFatal -eq 0

$status = if ($passed) { 'PASS' } else { 'FAIL' }
Write-Host ""
Write-Host ("Soak result: {0}  ({1:N0}s, {2} sample(s), growth {3} MB)" -f $status, $durationSeconds, $samples.Count, $growthMB) -ForegroundColor $(if ($passed) { 'Green' } else { 'Red' })

# --- Report ---
$sb = New-Object System.Text.StringBuilder
[void]$sb.AppendLine("# Soak test - $((Get-Date).ToString('yyyy-MM-dd HH:mm'))")
[void]$sb.AppendLine("")
[void]$sb.AppendLine("Listen server + $ClientCount client(s), ${Minutes} minute(s) requested, sampled every ${SampleSeconds}s.")
[void]$sb.AppendLine("Result: **$status**")
[void]$sb.AppendLine("")
[void]$sb.AppendLine("| Metric | Value |")
[void]$sb.AppendLine("|---|---|")
[void]$sb.AppendLine("| Duration measured | $([math]::Round($durationSeconds,0)) s |")
[void]$sb.AppendLine("| Samples | $($samples.Count) |")
[void]$sb.AppendLine("| Peak working set (all processes) | $peakMB MB |")
[void]$sb.AppendLine("| First -> last working set | $($first.WorkingSetMB) -> $($last.WorkingSetMB) MB ($growthMB MB) |")
[void]$sb.AppendLine("| Extrapolated growth | $growthPerHour MB/hour |")
[void]$sb.AppendLine("| Fatal/exception lines (server) | $fatalCount |")
[void]$sb.AppendLine("| Ensures (server) | $ensureCount |")
[void]$sb.AppendLine("| Fatal/exception lines (clients) | $clientFatal |")
[void]$sb.AppendLine("| Clients welcomed | $welcomed of $ClientCount |")
[void]$sb.AppendLine("| Database | $dbLine |")
[void]$sb.AppendLine("| Aborted early | $(if ($aborted) { $abortReason } else { 'no' }) |")
[void]$sb.AppendLine("")
[void]$sb.AppendLine("## Samples")
[void]$sb.AppendLine("")
[void]$sb.AppendLine("| t (s) | processes | server alive | clients alive | working set (MB) | private (MB) | server log (KB) |")
[void]$sb.AppendLine("|---|---|---|---|---|---|---|")
foreach ($s in $samples) {
    [void]$sb.AppendLine("| $($s.ElapsedSeconds) | $($s.Processes) | $($s.ServerAlive) | $($s.ClientsAlive) | $($s.WorkingSetMB) | $($s.PrivateMB) | $($s.ServerLogKB) |")
}
[void]$sb.AppendLine("")
[void]$sb.AppendLine("## Notes")
[void]$sb.AppendLine("")
[void]$sb.AppendLine("- This measures stability/memory only. It runs no gameplay probes and makes no multiplayer gate claim.")
[void]$sb.AppendLine("- `-nullrhi` headless processes: numbers are not representative of a GPU client's memory.")
[void]$sb.AppendLine("- Working set is sampled from outside the process; the engine's own allocator may hold freed pages.")
if ($aborted) { [void]$sb.AppendLine("- Run aborted: $abortReason") }
[void]$sb.AppendLine("- Logs: `$serverLog`, clientN.log in the same directory.")
[void]$sb.AppendLine('- CSV samples: ' + $csvPath)
[void]$sb.AppendLine("")

[IO.File]::WriteAllText($ReportPath, $sb.ToString(), (New-Object System.Text.UTF8Encoding($false)))
$samples | Export-Csv -Path $csvPath -NoTypeInformation -Encoding UTF8
Write-Host "Report: $ReportPath"
Write-Host "CSV:    $csvPath"

if (-not $passed) { exit 1 }
exit 0
