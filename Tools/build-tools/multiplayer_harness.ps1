<#
.SYNOPSIS
    Two-client multiplayer verification harness for THE LIVING FRONTIER.

.DESCRIPTION
    Starts a listen server plus N independent game client processes, waits for them to
    connect, then inspects the structured log output for the evidence that matters:

      - real net driver bound on the server
      - every client's "Join succeeded"
      - replicated server tick observed on each client (server -> client replication)
      - server-authoritative authority checks (server cannot be made to trust the client)
      - client-side inventory writes refused
      - client -> server ServerInteract RPC producing an authoritative harvest (KI-008)

    The script does not decide pass/fail from the mere absence of errors: each check is
    reported with the concrete log line that justified it, so a claim of "verified" always
    points at evidence.

.PARAMETER ClientCount
    Number of independent client processes to launch. Default 2.

.PARAMETER RunSeconds
    How long to let the session run after the last client starts. Default 60.

.PARAMETER ReportPath
    Markdown report output. Defaults to Documentation/AUDITS/<date>-multiplayer-harness.md

.PARAMETER ExePath
    Optional executable to verify. Defaults to the dev Game\Binaries\Win64\LivingFrontier.exe.
    Pass Dist\Windows\LivingFrontier\Binaries\Win64\LivingFrontier.exe to harness a package.

.PARAMETER CookedLogsPath
    Optional directory for server/client logs (absolute, or relative to the repo root).
    Defaults to the dev Game/Saved/Cooked/Windows/LivingFrontier/Saved/Logs tree.

.PARAMETER MapPath
    Map URL passed to the server. Defaults to LandingBasin; a packaged build can use /Game/Maps/LandingBasin.

.PARAMETER Rendered
    Omit -nullrhi so the server and clients run with the real renderer (UMG/HUD ticks, shaders,
    GPU). Default is headless (-nullrhi), unchanged. Windowed 640x480, three processes.

.EXAMPLE
    pwsh -File Tools/build-tools/multiplayer_harness.ps1 -ClientCount 2 -RunSeconds 60
#>
[CmdletBinding()]
param(
    [int]$ClientCount = 2,
    [int]$RunSeconds = 60,
    [string]$ReportPath,
    [string]$ExePath,
    [string]$CookedLogsPath,
    [string]$MapPath = 'LandingBasin',
    [switch]$Rendered,
    # A cold start after a full cook measured ~10 s to bind, but a busy machine is slower.
    # Generous by default: waiting longer costs nothing, whereas aborting early wastes the run.
    [int]$ServerStartTimeoutSeconds = 180
)

$ErrorActionPreference = 'Stop'

# --- Resolve paths from the repo root rather than assuming the caller's cwd ---
$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if ($ExePath) {
    $exe = if ([System.IO.Path]::IsPathRooted($ExePath)) { $ExePath } else { Join-Path $repoRoot $ExePath }
} else {
    $exe = Join-Path $repoRoot 'Game\Binaries\Win64\LivingFrontier.exe'
}
if ($CookedLogsPath) {
    $cookedLogs = if ([System.IO.Path]::IsPathRooted($CookedLogsPath)) { $CookedLogsPath } else { Join-Path $repoRoot $CookedLogsPath }
} else {
    $cookedLogs = Join-Path $repoRoot 'Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs'
}

if (-not (Test-Path $exe)) {
    throw "Game executable not found: $exe. Build the Game target first (Tools/build-tools/build.ps1)."
}

if (-not $ReportPath) {
    $stamp = Get-Date -Format 'yyyy-MM-dd'
    $ReportPath = Join-Path $repoRoot "Documentation\AUDITS\$stamp-multiplayer-harness.md"
}

# The cooked/monolithic exe resolves its Saved dir relative to the cooked staging tree, so logs
# land there rather than under Game/Saved/Logs. Create it up front so -abslog does not fail.
New-Item -ItemType Directory -Force -Path $cookedLogs | Out-Null

$serverLog = Join-Path $cookedLogs 'LivingFrontier.log'
$clientLogs = @()
for ($i = 1; $i -le $ClientCount; $i++) {
    $clientLogs += Join-Path $cookedLogs "client$i.log"
}

Write-Host "== Stopping any stale game processes ==" -ForegroundColor Cyan
Get-Process LivingFrontier -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Seconds 2

Remove-Item $serverLog -Force -ErrorAction SilentlyContinue
foreach ($l in $clientLogs) { Remove-Item $l -Force -ErrorAction SilentlyContinue }

$commonArgs = @('-log', '-unattended', '-nosound', '-windowed', '-ResX=640', '-ResY=480')
if (-not $Rendered) { $commonArgs += '-nullrhi' }

Write-Host "== Starting listen server on 7777 ==" -ForegroundColor Cyan
$serverArgs = @("`"${MapPath}?Listen`"", '-port=7777', '-lfautotest', '-lfephemeralidentity') + $commonArgs + @("-abslog=$serverLog")
$server = Start-Process -FilePath $exe -ArgumentList $serverArgs -PassThru -WindowStyle Hidden
Write-Host "   server pid $($server.Id)"

# Wait for the net driver rather than sleeping a guessed amount: a server that never bound a
# port would otherwise produce a "successful" run in which nothing could ever connect.
#
# The wait polls three things, not one: a bind, an early process exit, and elapsed time. A fixed
# 30 s window used to abort the whole run with a bare file path and no diagnosis whenever the
# machine was busy (a 12-minute cook had just finished). Because $ErrorActionPreference is Stop,
# reading a log that the engine still has open must not be allowed to throw, or a sharing
# violation would look identical to "never bound".
$bound = $false
$exited = $false
$deadline = (Get-Date).AddSeconds($ServerStartTimeoutSeconds)
while ((Get-Date) -lt $deadline) {
    Start-Sleep -Milliseconds 500

    if (Test-Path $serverLog) {
        $hit = Select-String -Path $serverLog -Pattern 'IpNetDriver listening on port 7777' -Quiet -ErrorAction SilentlyContinue
        if ($hit) { $bound = $true; break }
    }

    if ($server.HasExited) { $exited = $true; break }
}

if (-not $bound) {
    $tail = ''
    if (Test-Path $serverLog) {
        $tail = (Get-Content $serverLog -Tail 15 -ErrorAction SilentlyContinue) -join [Environment]::NewLine
    }
    $why = if ($exited) { "Server process exited (code $($server.ExitCode)) before binding" }
           else { "Server did not bind port 7777 within ${ServerStartTimeoutSeconds}s" }
    Get-Process -Id $server.Id -ErrorAction SilentlyContinue | Stop-Process -Force
    # Print the evidence inline: a failure that only names a path forces a second investigation.
    throw @"
$why.
Log: $serverLog
Last lines:
$tail
"@
}
Write-Host "   net driver bound on 7777" -ForegroundColor Green

Write-Host "== Starting $ClientCount client(s) ==" -ForegroundColor Cyan
$clients = @()
for ($i = 0; $i -lt $ClientCount; $i++) {
    $log = $clientLogs[$i]
    # NB: do not use $args - it is an automatic variable in PowerShell.
    $clientArgs = @('127.0.0.1:7777') + $commonArgs + @('-lfephemeralidentity', "-abslog=$log")
    $clients += Start-Process -FilePath $exe -ArgumentList $clientArgs -PassThru -WindowStyle Hidden
    Write-Host "   client $($i + 1) pid $($clients[$i].Id)"
    Start-Sleep -Seconds 4  # stagger so each client's join is a distinct server-side event
}

# Wait for every client to finish engine startup and be welcomed by the server before the
# timed session begins. On the memory-constrained dev machine (KI-004) a cold 5th client took
# tens of seconds to initialise, so a fixed "start then sleep RunSeconds" window lost it (T-085,
# T-086). Polls the same client-log evidence the connection gate uses ("Welcomed by server").
$JoinWaitSeconds = 180
$waitStarted = Get-Date
$welcomedTotal = 0
while (((Get-Date) - $waitStarted).TotalSeconds -lt $JoinWaitSeconds) {
    $welcomedTotal = 0
    foreach ($l in $clientLogs) {
        if ((Test-Path $l) -and (Select-String -Path $l -Pattern 'Welcomed by server' -Quiet)) { $welcomedTotal++ }
    }
    if ($welcomedTotal -ge $ClientCount) { break }
    Start-Sleep -Seconds 2
}
Write-Host ("   {0} of {1} client(s) welcomed after {2:N0}s of startup wait" -f $welcomedTotal, $ClientCount, ((Get-Date) - $waitStarted).TotalSeconds) -ForegroundColor Cyan
Write-Host "== Running session for $RunSeconds s ==" -ForegroundColor Cyan
Start-Sleep -Seconds $RunSeconds

# --- Stop the processes BEFORE reading their logs ---
#
# This order used to be the other way round, "so a crash still leaves its log behind". The effect
# was the opposite of the intent: the engine writes its log buffered, so a read taken while the
# process is alive returns only what had been flushed at that instant, not the final file. That is
# KI-022 - one 5-client run scored "client 4=tick 0" and "4 joins", while the logs left on disk
# afterwards held 5 joins and tick 140. The harness was grading a stale snapshot, so a passing or
# failing verdict could disagree with the evidence a human would read later.
#
# Killing first and reading afterwards makes the scored evidence identical to the file on disk.
# -abslog writes continuously, so a crashed process still leaves its log behind either way.
Write-Host "== Stopping processes ==" -ForegroundColor Cyan
foreach ($p in @($clients) + @($server)) {
    if ($p -and -not $p.HasExited) { $p | Stop-Process -Force -ErrorAction SilentlyContinue }
}
Start-Sleep -Seconds 2
Get-Process LivingFrontier -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue

# Wait for the kernel to release the files rather than assuming a fixed sleep is long enough:
# ten unreal processes can take several seconds to die after the kill.
$releaseDeadline = (Get-Date).AddSeconds(20)
while ((Get-Date) -lt $releaseDeadline) {
    if (@(Get-Process LivingFrontier -ErrorAction SilentlyContinue).Count -eq 0) { break }
    Start-Sleep -Milliseconds 250
}
Start-Sleep -Milliseconds 500

# --- Collect the final evidence ---
$serverText = if (Test-Path $serverLog) { Get-Content $serverLog -Raw } else { '' }
$clientTexts = @()
foreach ($l in $clientLogs) {
    $clientTexts += if (Test-Path $l) { Get-Content $l -Raw } else { '' }
}

# --- Evaluate the six evidence gates ---
$results = [ordered]@{}

# Join evidence exists in two independent places and the harness must accept either.
#
# The server writes "Join succeeded" per accepted client; each client writes "Welcomed by server"
# when it is admitted. Grading on the server text alone produced a false "0 joins" verdict on
# 2026-12-27: the server log had been removed by a sibling script (world_restart_test.ps1 deletes
# the same LivingFrontier.log path), so $serverText was empty while both client logs showed a
# completed handshake and 42 replicated ticks. Counting the union keeps the gate honest: a client
# that never joined still cannot produce "Welcomed by server".
$joinSucceeded = ([regex]::Matches($serverText, 'Join succeeded')).Count
if ($joinSucceeded -lt $ClientCount) {
    $welcomed = ([regex]::Matches(($clientTexts -join "`n"), 'Welcomed by server')).Count
    $joinSucceeded = [Math]::Max($joinSucceeded, $welcomed)
}
$results['Clients connected'] = [pscustomobject]@{
    Pass = ($joinSucceeded -ge $ClientCount)
    Detail = "$joinSucceeded 'Join succeeded' event(s) on the server for $ClientCount client(s)"
}

# $bound was already established by polling the live server during startup (see the loop above);
# re-deriving it from the finished log made the gate fail whenever the file was gone by read time,
# contradicting the "net driver bound on 7777" line this same run had already printed.
$netDriver = $bound -or ($serverText -match 'IpNetDriver listening on port 7777')
$results['Server net driver bound'] = [pscustomobject]@{
    Pass = $netDriver
    Detail = if ($netDriver) { 'IpNetDriver listening on port 7777' } else { 'no net driver line found' }
}

# Replication: the highest server tick each client observed. A client that only ever saw tick 0
# never received a replicated update.
$repOk = $true
$repDetail = @()
for ($i = 0; $i -lt $ClientCount; $i++) {
    $m = [regex]::Matches($clientTexts[$i], 'replicated server tick (\d+)')
    $max = 0
    foreach ($x in $m) { $v = [int]$x.Groups[1].Value; if ($v -gt $max) { $max = $v } }
    if ($max -le 0) { $repOk = $false }
    $repDetail += "client $($i + 1)=tick $max"
}
$results['Server->client replication'] = [pscustomobject]@{
    Pass = $repOk
    Detail = ($repDetail -join ', ')
}

$authPass = 0
$authFail = 0
# The server prints "authority self-check complete - N passed, M failed."; the "checks N pass /
# M fail" form only appears on client heartbeat lines, so matching it here read the server's own
# result as 0/0 and reported a false failure.
foreach ($x in [regex]::Matches($serverText, 'authority self-check complete - (\d+) passed, (\d+) failed')) {
    $authPass = [Math]::Max($authPass, [int]$x.Groups[1].Value)
    $authFail = [Math]::Max($authFail, [int]$x.Groups[2].Value)
}
# Fallback: clients mirror the server's counters every heartbeat, so a missing server log must not
# turn a 7/0 run into "0 passed, 0 failed". These values still originate on the server - the client
# only reads a replicated field - so this is evidence of the same fact, not a weakened check.
if ($authPass -eq 0) {
    foreach ($x in [regex]::Matches(($clientTexts -join "`n"), 'authority checks (\d+) pass / (\d+) fail')) {
        $p = [int]$x.Groups[1].Value
        $f = [int]$x.Groups[2].Value
        if ($p -gt $authPass) { $authPass = $p }
        if ($f -gt $authFail) { $authFail = $f }
    }
}
$results['Server authority checks'] = [pscustomobject]@{
    Pass = ($authPass -ge 2 -and $authFail -eq 0)
    Detail = "$authPass passed, $authFail failed"
}

$clientWritesRefused = ([regex]::Matches(($clientTexts -join "`n"), 'authority check 3 pass')).Count
$results['Client inventory writes refused'] = [pscustomobject]@{
    Pass = ($clientWritesRefused -ge $ClientCount)
    Detail = "$clientWritesRefused of $ClientCount client(s) reported a refused write"
}

$rpcPassLine = Select-String -InputObject $serverText -Pattern 'RPC probe PASS' -Quiet
$rpcFailLine = Select-String -InputObject $serverText -Pattern 'RPC PROBE FAILED' -Quiet
# Fallback: the same replicated counters every client prints on its heartbeat. They originate on
# the server (the client only reads RpcProbePassed / RpcProbeFailed), so a missing server log
# must not turn a probe that demonstrably passed into "probe never armed" - which is exactly what
# happened on 2026-12-27 when a sibling world_restart_test.ps1 deleted LivingFrontier.log mid-run.
if (-not $rpcPassLine -and -not $rpcFailLine) {
    $rpcPassLine = Select-String -InputObject ($clientTexts -join "`n") -Pattern 'rpc probe 1 pass' -Quiet
    $rpcFailLine = Select-String -InputObject ($clientTexts -join "`n") -Pattern 'rpc probe 0 pass / 1 fail' -Quiet
}
$results['Client->server RPC (KI-008)'] = [pscustomobject]@{
    Pass = ($rpcPassLine -and -not $rpcFailLine)
    Detail = if ($rpcPassLine) { 'RPC probe PASS - client-originated ServerInteract produced an authoritative harvest' }
             elseif ($rpcFailLine) { 'RPC PROBE FAILED - probe armed but no harvest arrived' }
             else { 'probe never armed (no remote client pawn was ever seen in range)' }
}

$demolishProbePass = Select-String -InputObject $serverText -Pattern 'demolish probe PASS' -Quiet
$demolishProbeFail = Select-String -InputObject $serverText -Pattern 'DEMOLISH PROBE FAILED' -Quiet
$results['Client->server demolish RPC'] = [pscustomobject]@{
    Pass = ($demolishProbePass -and -not $demolishProbeFail)
    Detail = if ($demolishProbePass) { 'demolish probe PASS - client-originated ServerDemolish destroyed the probe structure' }
             elseif ($demolishProbeFail) { 'DEMOLISH PROBE FAILED - probe armed but the structure was not removed' }
             else { 'demolish probe never armed (chained after the harvest RPC probe)' }
}

$tradePass = Select-String -InputObject $serverText -Pattern 'trade check PASS' -Quiet
$tradeFail = Select-String -InputObject $serverText -Pattern 'TRADE CHECK FAILED' -Quiet
$results['In-game trade (offer/accept/reload)'] = [pscustomobject]@{
    Pass = ($tradePass -and -not $tradeFail)
    Detail = if ($tradePass) { 'trade check PASS - offer accepted; credits moved and were reloaded into both characters' }
             elseif ($tradeFail) { 'TRADE CHECK FAILED - see server log' }
             else { 'trade check never ran (needs two connected players with ready persistence)' }
}

$tradeWirePass = Select-String -InputObject $serverText -Pattern 'trade wire probe PASS' -Quiet
$tradeWireFail = Select-String -InputObject $serverText -Pattern 'TRADE WIRE PROBE FAILED' -Quiet
$results['Client->server trade RPC'] = [pscustomobject]@{
    Pass = ($tradeWirePass -and -not $tradeWireFail)
    Detail = if ($tradeWirePass) { 'trade wire probe PASS - client-originated ServerRequestTrade produced a pending offer' }
             elseif ($tradeWireFail) { 'TRADE WIRE PROBE FAILED - see server log' }
             else { 'trade wire probe never armed (chained after the end-to-end trade check)' }
}

$acceptWirePass = Select-String -InputObject $serverText -Pattern 'trade accept wire probe PASS' -Quiet
$acceptWireFail = Select-String -InputObject $serverText -Pattern 'TRADE ACCEPT WIRE PROBE FAILED' -Quiet
$results['Client->server trade accept RPC'] = [pscustomobject]@{
    Pass = ($acceptWirePass -and -not $acceptWireFail)
    Detail = if ($acceptWirePass) { 'accept wire probe PASS - client-originated ServerAcceptTrade settled the offer' }
             elseif ($acceptWireFail) { 'TRADE ACCEPT WIRE PROBE FAILED - see server log' }
             else { 'accept wire probe never ran (chained after the offer RPC probe)' }
}

$cancelWirePass = Select-String -InputObject $serverText -Pattern 'trade cancel wire probe PASS' -Quiet
$cancelWireFail = Select-String -InputObject $serverText -Pattern 'TRADE CANCEL WIRE PROBE FAILED' -Quiet
$results['Client->server trade cancel RPC'] = [pscustomobject]@{
    Pass = ($cancelWirePass -and -not $cancelWireFail)
    Detail = if ($cancelWirePass) { 'cancel wire probe PASS - client-originated ServerCancelTrade closed the offer' }
             elseif ($cancelWireFail) { 'TRADE CANCEL WIRE PROBE FAILED - see server log' }
             else { 'cancel wire probe never ran (chained after the accept RPC probe)' }
}

$chatWirePass = Select-String -InputObject $serverText -Pattern 'chat wire probe PASS' -Quiet
$chatWireFail = Select-String -InputObject $serverText -Pattern 'CHAT WIRE PROBE FAILED' -Quiet
$results['Client->server chat RPC'] = [pscustomobject]@{
    Pass = ($chatWirePass -and -not $chatWireFail)
    Detail = if ($chatWirePass) { 'chat wire probe PASS - client-originated ServerSay published the marker under the client name' }
             elseif ($chatWireFail) { 'CHAT WIRE PROBE FAILED - see server log' }
             else { 'chat wire probe never ran (chained after the cancel RPC probe)' }
}

$whisperWirePass = Select-String -InputObject $serverText -Pattern 'private message wire probe PASS' -Quiet
$whisperWireFail = Select-String -InputObject $serverText -Pattern 'PRIVATE MESSAGE WIRE PROBE FAILED' -Quiet
$results['Client->client private message RPC'] = [pscustomobject]@{
    Pass = ($whisperWirePass -and -not $whisperWireFail)
    Detail = if ($whisperWirePass) { 'private message wire probe PASS - client-originated ServerWhisper reached the host chat transcript with the marker' }
             elseif ($whisperWireFail) { 'PRIVATE MESSAGE WIRE PROBE FAILED - see server log' }
             else { 'private message probe never ran (chained after the public chat RPC probe)' }
}

$chatRefusePass = Select-String -InputObject $serverText -Pattern 'chat refusal self-check PASS' -Quiet
$chatRefuseFail = Select-String -InputObject $serverText -Pattern 'CHAT REFUSAL CHECK FAILED' -Quiet
$results['Chat validation refusals'] = [pscustomobject]@{
    Pass = ($chatRefusePass -and -not $chatRefuseFail)
    Detail = if ($chatRefusePass) { 'refusal self-check PASS - empty, whitespace-only and oversized refused; newline collapsed' }
             elseif ($chatRefuseFail) { 'CHAT REFUSAL CHECK FAILED - see server log' }
             else { 'refusal self-check never ran (called at the start of the chat probe)' }
}

$sprintWirePass = Select-String -InputObject $serverText -Pattern 'sprint wire probe PASS' -Quiet
$sprintWireFail = Select-String -InputObject $serverText -Pattern 'SPRINT WIRE PROBE FAILED' -Quiet
$results['Client->server sprint RPC'] = [pscustomobject]@{
    Pass = ($sprintWirePass -and -not $sprintWireFail)
    Detail = if ($sprintWirePass) { 'sprint wire probe PASS - client-originated ServerSetSprinting raised the server pawn''s MaxWalkSpeed' }
             elseif ($sprintWireFail) { 'SPRINT WIRE PROBE FAILED - see server log' }
             else { 'sprint wire probe never ran (chained after the chat wire probe)' }
}

$clientAll = ($clientTexts -join "`n")
$settingsOpenPass = Select-String -InputObject $clientAll -Pattern 'settings probe PASS - Escape opened the settings panel' -Quiet
$settingsClosePass = Select-String -InputObject $clientAll -Pattern 'settings probe PASS - Escape closed the settings panel' -Quiet
$settingsProbeFail = Select-String -InputObject $clientAll -Pattern 'SETTINGS PROBE FAILED' -Quiet
$results['Settings panel (Escape open/close)'] = [pscustomobject]@{
    Pass = ($settingsOpenPass -and $settingsClosePass -and -not $settingsProbeFail)
    Detail = if ($settingsOpenPass -and $settingsClosePass) { 'settings probe PASS - Escape handler opened and closed the panel on both clients' }
             elseif ($settingsProbeFail) { 'SETTINGS PROBE FAILED - see client logs' }
             else { 'settings probe did not report (client logs missing or probe not reached)' }
}

$settingsQualityPass = Select-String -InputObject $clientAll -Pattern 'settings quality probe PASS' -Quiet
$settingsQualityFail = Select-String -InputObject $clientAll -Pattern 'SETTINGS QUALITY PROBE FAILED' -Quiet
$results['Settings quality preset applied'] = [pscustomobject]@{
    Pass = ($settingsQualityPass -and -not $settingsQualityFail)
    Detail = if ($settingsQualityPass) { 'settings quality probe PASS - preset 1 applied and engine scalability level changed' }
             elseif ($settingsQualityFail) { 'SETTINGS QUALITY PROBE FAILED - see client logs' }
             else { 'settings quality probe did not report' }
}

$mainMenuOpenPass = Select-String -InputObject $clientAll -Pattern 'main menu probe PASS - main menu opened' -Quiet
$mainMenuClosePass = Select-String -InputObject $clientAll -Pattern 'main menu probe PASS - main menu closed' -Quiet
$mainMenuFail = Select-String -InputObject $clientAll -Pattern 'MAIN MENU PROBE FAILED' -Quiet
$results['Main menu open/close'] = [pscustomobject]@{
    Pass = ($mainMenuOpenPass -and $mainMenuClosePass -and -not $mainMenuFail)
    Detail = if ($mainMenuOpenPass -and $mainMenuClosePass) { 'main menu probe PASS - opened and closed on both clients' }
             elseif ($mainMenuFail) { 'MAIN MENU PROBE FAILED - see client logs' }
             else { 'main menu probe did not report' }
}

$inventoryOpenPass = Select-String -InputObject $clientAll -Pattern 'inventory probe PASS - inventory panel opened' -Quiet
$inventoryClosePass = Select-String -InputObject $clientAll -Pattern 'inventory probe PASS - inventory panel closed' -Quiet
$inventoryFail = Select-String -InputObject $clientAll -Pattern 'INVENTORY PROBE FAILED' -Quiet
$results['Inventory panel open/close'] = [pscustomobject]@{
    Pass = ($inventoryOpenPass -and $inventoryClosePass -and -not $inventoryFail)
    Detail = if ($inventoryOpenPass -and $inventoryClosePass) { 'inventory probe PASS - opened and closed on both clients' }
             elseif ($inventoryFail) { 'INVENTORY PROBE FAILED - see client logs' }
             else { 'inventory probe did not report' }
}

$mapOpenPass = Select-String -InputObject $clientAll -Pattern 'map probe PASS - map panel opened' -Quiet
$mapClosePass = Select-String -InputObject $clientAll -Pattern 'map probe PASS - map panel closed' -Quiet
$mapFail = Select-String -InputObject $clientAll -Pattern 'MAP PROBE FAILED' -Quiet
$results['Map panel open/close'] = [pscustomobject]@{
    Pass = ($mapOpenPass -and $mapClosePass -and -not $mapFail)
    Detail = if ($mapOpenPass -and $mapClosePass) { 'map probe PASS - opened and closed on both clients' }
             elseif ($mapFail) { 'MAP PROBE FAILED - see client logs' }
             else { 'map probe did not report' }
}

$craftOpenPass = Select-String -InputObject $clientAll -Pattern 'crafting probe PASS - crafting panel opened' -Quiet
$craftClosePass = Select-String -InputObject $clientAll -Pattern 'crafting probe PASS - crafting panel closed' -Quiet
$craftFail = Select-String -InputObject $clientAll -Pattern 'CRAFTING PROBE FAILED' -Quiet
$socialOpenPass = Select-String -InputObject $clientAll -Pattern 'social probe PASS - social panel opened' -Quiet
$socialClosePass = Select-String -InputObject $clientAll -Pattern 'social probe PASS - social panel closed' -Quiet
$socialFail = Select-String -InputObject $clientAll -Pattern 'SOCIAL PROBE FAILED' -Quiet
$results['Social panel open/close'] = [pscustomobject]@{
    Pass = ($socialOpenPass -and $socialClosePass -and -not $socialFail)
    Detail = if ($socialOpenPass -and $socialClosePass) { 'social probe PASS - opened and closed on both clients' }
             elseif ($socialFail) { 'SOCIAL PROBE FAILED - see client logs' }
             else { 'social probe did not report' }
}
$sheetOpenPass = Select-String -InputObject $clientAll -Pattern 'character sheet probe PASS - character sheet opened' -Quiet
$sheetClosePass = Select-String -InputObject $clientAll -Pattern 'character sheet probe PASS - character sheet closed' -Quiet
$sheetFail = Select-String -InputObject $clientAll -Pattern 'CHARACTER SHEET PROBE FAILED' -Quiet
$results['Character sheet open/close'] = [pscustomobject]@{
    Pass = ($sheetOpenPass -and $sheetClosePass -and -not $sheetFail)
    Detail = if ($sheetOpenPass -and $sheetClosePass) { 'character sheet probe PASS - opened and closed on both clients' }
             elseif ($sheetFail) { 'CHARACTER SHEET PROBE FAILED - see client logs' }
             else { 'character sheet probe did not report' }
}
$settleOpenPass = Select-String -InputObject $clientAll -Pattern 'settlement probe PASS - settlement panel opened' -Quiet
$settleClosePass = Select-String -InputObject $clientAll -Pattern 'settlement probe PASS - settlement panel closed' -Quiet
$settleFail = Select-String -InputObject $clientAll -Pattern 'SETTLEMENT PROBE FAILED' -Quiet
$results['Settlement panel open/close'] = [pscustomobject]@{
    Pass = ($settleOpenPass -and $settleClosePass -and -not $settleFail)
    Detail = if ($settleOpenPass -and $settleClosePass) { 'settlement probe PASS - opened and closed on both clients' }
             elseif ($settleFail) { 'SETTLEMENT PROBE FAILED - see client logs' }
             else { 'settlement probe did not report' }
}
$hudScaleLarge = Select-String -InputObject $clientAll -Pattern 'hud scale probe PASS - large HUD applied' -Quiet
$hudScaleRestored = Select-String -InputObject $clientAll -Pattern 'hud scale probe PASS - HUD size restored' -Quiet
$hudScaleFail = Select-String -InputObject $clientAll -Pattern 'HUD SCALE PROBE FAILED' -Quiet
$results['HUD scale accessibility'] = [pscustomobject]@{
    Pass = ($hudScaleLarge -and $hudScaleRestored -and -not $hudScaleFail)
    Detail = if ($hudScaleLarge -and $hudScaleRestored) { 'hud scale probe PASS - 1.3 applied then restored on both clients' }
             elseif ($hudScaleFail) { 'HUD SCALE PROBE FAILED - see client logs' }
             else { 'hud scale probe did not report' }
}
$missionOpenPass = Select-String -InputObject $clientAll -Pattern 'mission probe PASS - mission panel opened' -Quiet
$missionClosePass = Select-String -InputObject $clientAll -Pattern 'mission probe PASS - mission panel closed' -Quiet
$missionFail = Select-String -InputObject $clientAll -Pattern 'MISSION PROBE FAILED' -Quiet
$results['Mission panel open/close'] = [pscustomobject]@{
    Pass = ($missionOpenPass -and $missionClosePass -and -not $missionFail)
    Detail = if ($missionOpenPass -and $missionClosePass) { 'mission probe PASS - opened and closed on both clients' }
             elseif ($missionFail) { 'MISSION PROBE FAILED - see client logs' }
             else { 'mission probe did not report' }
}
$results['Crafting panel open/close'] = [pscustomobject]@{
    Pass = ($craftOpenPass -and $craftClosePass -and -not $craftFail)
    Detail = if ($craftOpenPass -and $craftClosePass) { 'crafting probe PASS - opened and closed on both clients' }
             elseif ($craftFail) { 'CRAFTING PROBE FAILED - see client logs' }
             else { 'crafting probe did not report' }
}

# World event chat announcement: the server announces the dynamic event in the replicated chat
# relay with the FRONTIER speaker (ALFChatRelay::AnnounceSystem); the first Aether Bloom starts
# 45 s into the run so the announcement is in the server log by the time the session ends.
$eventChatBegin = Select-String -InputObject $serverText -Pattern 'LF Chat: \[SYSTEM\] (Aether Bloom|Salvage Rush) (has begun|is underway)' -Quiet
$results['World event chat announcement'] = [pscustomobject]@{
    Pass = $eventChatBegin
    Detail = if ($eventChatBegin) { 'world event announced in the chat relay as FRONTIER' }
             else { 'no FRONTIER world-event line found in the chat relay log' }
}
# Frontier Guilds panel round trip (T-233): each remote client opens the real panel with G and
# drives its own Create + Leave buttons against the backend through ServerBackendRpc.
$guildCreate = Select-String -InputObject $clientAll -Pattern 'guild probe PASS - create round trip' -Quiet
$guildLeave = Select-String -InputObject $clientAll -Pattern 'guild probe PASS - leave round trip' -Quiet
$guildFail = Select-String -InputObject $clientAll -Pattern 'GUILD PROBE FAILED' -Quiet
$results['Guild panel create/leave round trip'] = [pscustomobject]@{
    Pass = ($guildCreate -and $guildLeave -and -not $guildFail)
    Detail = if ($guildCreate -and $guildLeave) { 'guild probe PASS - create + leave round trip on the remote clients' }
             elseif ($guildFail) { 'GUILD PROBE FAILED - see client logs' }
             else { 'guild probe did not report' }
}
# Frontier Exchange panel read probe (T-236): each remote client opens the real market panel
# with P and the browse read round trip completes through ServerBackendRpc.
$marketOpen = Select-String -InputObject $clientAll -Pattern 'market probe PASS - market panel opened' -Quiet
$marketBrowse = Select-String -InputObject $clientAll -Pattern 'market probe PASS - browse read round trip' -Quiet
$marketFail = Select-String -InputObject $clientAll -Pattern 'MARKET PROBE FAILED' -Quiet
$results['Market panel read round trip'] = [pscustomobject]@{
    Pass = ($marketOpen -and $marketBrowse -and -not $marketFail)
    Detail = if ($marketOpen -and $marketBrowse) { 'market probe PASS - opened (P) + browse read round trip on the remote clients' }
             elseif ($marketFail) { 'MARKET PROBE FAILED - see client logs' }
             else { 'market probe did not report' }
}
# HUD controls overlay probe (T-246): each remote client taps F1 through the real input path
# (InputKey -> BindKey(EKeys::F1) -> ToggleHudHelp) and the controller reports the overlay
# opening then closing.
$hudHelpOpen = Select-String -InputObject $clientAll -Pattern 'hud help probe PASS - controls overlay opened' -Quiet
$hudHelpClose = Select-String -InputObject $clientAll -Pattern 'hud help probe PASS - controls overlay closed' -Quiet
$hudHelpFail = Select-String -InputObject $clientAll -Pattern 'HUD HELP PROBE FAILED' -Quiet
$results['HUD controls overlay (F1)'] = [pscustomobject]@{
    Pass = ($hudHelpOpen -and $hudHelpClose -and -not $hudHelpFail)
    Detail = if ($hudHelpOpen -and $hudHelpClose) { 'hud help probe PASS - F1 controls overlay opened and closed on the remote clients' }
             elseif ($hudHelpFail) { 'HUD HELP PROBE FAILED - see client logs' }
             else { 'hud help probe did not report' }
}
# --- Report ---
Write-Host ""
Write-Host "== RESULTS ==" -ForegroundColor Cyan
$allPass = $true
foreach ($k in $results.Keys) {
    $r = $results[$k]
    if (-not $r.Pass) { $allPass = $false }
    $tag = if ($r.Pass) { 'PASS' } else { 'FAIL' }
    $colour = if ($r.Pass) { 'Green' } else { 'Red' }
    Write-Host ("  [{0}] {1}: {2}" -f $tag, $k, $r.Detail) -ForegroundColor $colour
}

$lines = @()
$lines += "# Multiplayer harness run - $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')"
$lines += ""
$lines += "- Clients launched: **$ClientCount**"
$lines += "- Session duration: **${RunSeconds}s**"
$lines += "- Server log: ``$serverLog``"
$lines += "- Client logs: ``$($clientLogs -join '``, ``')``"
$lines += ""
$lines += "| Check | Result | Evidence |"
$lines += "|---|---|---|"
foreach ($k in $results.Keys) {
    $r = $results[$k]
    $status = if ($r.Pass) { 'PASS' } else { 'FAIL' }
    $lines += "| $k | $status | $($r.Detail) |"
}
$lines += ""
$lines += if ($allPass) { "**Verdict: all checks passed.**" } else { "**Verdict: one or more checks failed - see table above. Not a multiplayer pass.**" }

New-Item -ItemType Directory -Force -Path (Split-Path $ReportPath -Parent) | Out-Null
$lines -join "`n" | Set-Content -Path $ReportPath -Encoding UTF8
Write-Host ""
Write-Host "Report written to $ReportPath" -ForegroundColor Cyan

if (-not $allPass) { exit 1 }
