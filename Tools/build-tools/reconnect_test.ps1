# Reconnect probe: what actually happens when a client leaves and comes back.
#
# Gate C asks "Disconnect and reconnect work / Reconnection restores valid player state". Until now
# nothing exercised it. This script:
#   1. starts a listen server (-lfautotest) on 7777
#   2. starts a client the normal way (127.0.0.1:7777) and records the identity the engine gives it
#      (the server log's "Join succeeded: <name>") plus its first persistence load
#   3. kills the client process (disconnect)
#   4. starts a fresh client process (reconnect) and records the identity it gets this time
#   5. reports whether the identity is the same and, if so, whether the profile was loaded from the
#      backend ("Persistence ready ... (loaded seq N)") instead of created anew ("new character")
#
# Why we do not pass ?Name=: an earlier version of this script put ?Name=ReconnectProbe1 in the
# client's travel URL; the engine ignored it and the server logged a machine-generated
# "Name=<ComputerName>-<guid>" login instead (2026-12-28). The identity a client actually gets is
# therefore the thing to observe, not something the script can force.
#
# Usage: powershell -NoProfile -ExecutionPolicy Bypass -File Tools\build-tools\reconnect_test.ps1 [-ReportPath ...]

param(
    [string]$ReportPath = '',
    [int]$StepTimeoutSeconds = 180
)
$ErrorActionPreference = 'Stop'

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$exe = Join-Path $repoRoot 'Game\Binaries\Win64\LivingFrontier.exe'
$cookedLogs = Join-Path $repoRoot 'Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs'
$serverLog = Join-Path $cookedLogs 'LivingFrontier.log'
$clientLog = Join-Path $cookedLogs 'reconnect_client.log'

New-Item -ItemType Directory -Force -Path $cookedLogs | Out-Null
Get-Process LivingFrontier -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Seconds 2
Remove-Item $serverLog -Force -ErrorAction SilentlyContinue
Remove-Item $clientLog -Force -ErrorAction SilentlyContinue

$commonArgs = @('-log', '-nullrhi', '-unattended', '-nosound', '-windowed', '-ResX=640', '-ResY=480')

function Wait-Until([scriptblock]$condition, [int]$seconds, [System.Diagnostics.Process]$proc) {
    $deadline = (Get-Date).AddSeconds($seconds)
    while ((Get-Date) -lt $deadline) {
        Start-Sleep -Milliseconds 700
        if (& $condition) { return $true }
        if ($proc -and $proc.HasExited) { return $false }
    }
    return $false
}

function Get-JoinNames {
    if (-not (Test-Path $serverLog)) { return @() }
    return @(Select-String -Path $serverLog -Pattern 'Join succeeded: (\S+)' -ErrorAction SilentlyContinue |
        ForEach-Object { $_.Matches[0].Groups[1].Value })
}

function Get-FirstJoinName {
    $names = @(Get-JoinNames | Where-Object { $_.Length -ge 10 })
    if ($names.Count -ge 1) { return $names[0] }
    return ''
}

$report = New-Object System.Collections.Generic.List[string]
$report.Add("# Reconnect probe - $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')")
$report.Add('')
$report.Add("- Server log: ``$serverLog``")
$report.Add("- Client log: ``$clientLog``")
$report.Add('')

$server = $null
$client1 = $null
$client2 = $null
$checks = New-Object System.Collections.Generic.List[object]
function Add-Check([string]$Name, [bool]$Pass, [string]$Detail) {
    $checks.Add([pscustomobject]@{ Name = $Name; Pass = $Pass; Detail = $Detail })
    $tag = if ($Pass) { 'PASS' } else { 'FAIL' }
    Write-Host "[$tag] $Name - $Detail"
}

try {
    $serverArgs = @('"LandingBasin?Listen"', '-port=7777', '-lfautotest') + $commonArgs + @("-abslog=$serverLog")
    $server = Start-Process -FilePath $exe -ArgumentList $serverArgs -PassThru -WindowStyle Hidden
    $bound = Wait-Until { (Test-Path $serverLog) -and (Select-String -Path $serverLog -Pattern 'IpNetDriver listening on port 7777' -Quiet -ErrorAction SilentlyContinue) } $StepTimeoutSeconds $server
    Add-Check 'Server bound port 7777' $bound 'IpNetDriver listening on port 7777'

    $clientArgs = @('127.0.0.1:7777') + $commonArgs + @('-lfautotest', "-abslog=$clientLog")
    $client1 = Start-Process -FilePath $exe -ArgumentList $clientArgs -PassThru -WindowStyle Hidden
    # The log is flushed while it is read, so a half-written "Join succeeded: K" can be visible for a
    # while (observed 2026-12-28). Wait for a complete identity (length >= 10) instead of the first hit.
    $joined1 = Wait-Until { (Get-FirstJoinName) -ne '' } $StepTimeoutSeconds $client1
    $name1 = Get-FirstJoinName
    Add-Check 'First client joined' $joined1 "identity = $name1"
    $ready1 = Wait-Until { Select-String -Path $serverLog -Pattern "Persistence ready for char_$name1 \(" -Quiet -ErrorAction SilentlyContinue } 60 $null
    $readyLine1 = if ($ready1) { (Select-String -Path $serverLog -Pattern "Persistence ready for char_$name1 \(" | Select-Object -First 1).Line.Trim() } else { '' }
    Add-Check 'First join reached persistence ready' $ready1 $readyLine1

    # let the initial save land (debounce 2 s after the load marks a new character dirty)
    Start-Sleep -Seconds 6
    $saved1 = Select-String -Path $serverLog -Pattern "Save OK for char_$name1" -ErrorAction SilentlyContinue | Select-Object -First 1
    Add-Check 'First character saved' ([bool]$saved1) $(if ($saved1) { $saved1.Line.Trim() } else { 'no Save OK line' })

    # disconnect
    if ($client1 -and -not $client1.HasExited) { $client1 | Stop-Process -Force -ErrorAction SilentlyContinue }
    Start-Sleep -Seconds 4
    $left = Get-Process -Id $client1.Id -ErrorAction SilentlyContinue
    Add-Check 'Client process gone (disconnect)' (-not [bool]$left) 'client1 process stopped'

    # reconnect: fresh process, same command line
    $joinedBefore = (Get-JoinNames).Count
    $client2 = Start-Process -FilePath $exe -ArgumentList $clientArgs -PassThru -WindowStyle Hidden
    $joined2 = Wait-Until { @(Get-JoinNames | Where-Object { $_.Length -ge 10 }).Count -gt $joinedBefore } $StepTimeoutSeconds $client2
    Start-Sleep -Seconds 1
    $names2 = Get-JoinNames
    $name2 = if ($names2.Count -gt $joinedBefore) { $names2[$joinedBefore] } else { '' }
    Add-Check 'Reconnected client joined' $joined2 "identity = $name2"

    $sameIdentity = ($name1 -ne '' -and $name2 -eq $name1)
    Add-Check 'Client identity survives a reconnect' $sameIdentity "$name1 -> $name2"

    if ($sameIdentity) {
        $loaded2 = Wait-Until { Select-String -Path $serverLog -Pattern "Persistence ready for char_$name1 \(loaded seq" -Quiet -ErrorAction SilentlyContinue } 60 $null
        $line2 = if ($loaded2) { (Select-String -Path $serverLog -Pattern "Persistence ready for char_$name1 \(loaded seq" | Select-Object -Last 1).Line.Trim() } else { '' }
        Add-Check 'Reconnect loaded the existing character' $loaded2 $line2
    } else {
        $new2 = Select-String -Path $serverLog -Pattern "Persistence ready for char_$name2 \(new character\)" -ErrorAction SilentlyContinue | Select-Object -First 1
        Add-Check 'Character state survived the reconnect' $false ("engine gave the reconnecting client a different identity; it was treated as: " + $(if ($new2) { $new2.Line.Trim() } else { 'no persistence line found' }))
    }

    $report.Add('Join identities seen in order: ' + ($names2 -join ', '))
}
finally {
    foreach ($p in @($client1, $client2, $server)) {
        if ($p -and -not $p.HasExited) { $p | Stop-Process -Force -ErrorAction SilentlyContinue }
    }
    Start-Sleep -Seconds 2
    Get-Process LivingFrontier -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
}

$report.Add('')
$report.Add('| Check | Result | Detail |')
$report.Add('|---|---|---|')
foreach ($c in $checks) {
    $r = if ($c.Pass) { 'PASS' } else { 'FAIL' }
    $report.Add("| $($c.Name) | $r | $($c.Detail -replace '\|', '/') |")
}
$failed = @($checks | Where-Object { -not $_.Pass }).Count
$report.Add('')
if ($failed -eq 0) { $report.Add('**Verdict: reconnect restores the same character - PASS.**') }
else { $report.Add("**Verdict: $failed check(s) failed - reconnect NOT proven.**") }

if ($ReportPath) {
    $dir = Split-Path -Parent $ReportPath
    if ($dir -and -not (Test-Path $dir)) { New-Item -ItemType Directory -Force -Path $dir | Out-Null }
    $report | Set-Content -Path $ReportPath -Encoding UTF8
    Write-Host "Report written to $ReportPath"
} else {
    $report | ForEach-Object { Write-Host $_ }
}
exit $(if ($failed -eq 0) { 0 } else { 1 })
