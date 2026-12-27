# Demolition persistence harness: proves a demolished structure stays gone after a restart.
#
# Run 1 starts the server with -lfautotest. The authority self-check builds one structure and the
# build-persistence self-check builds a second; after that the demolish self-check removes the
# second one through the production owner gate (check G). So run 1's live set is boot + 1.
#
# Run 2 starts a fresh process against the same backend. It must restore exactly the count run 1
# finished with (boot + 1), not boot + 2: the demolished building did not come back.
#
# This is the complement to world_restart_test.ps1 (which proves a built structure survives).
$ErrorActionPreference = 'Stop'

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$exe = Join-Path $repoRoot 'Game\Binaries\Win64\LivingFrontier.exe'
$cookedLogs = Join-Path $repoRoot 'Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs'

New-Item -ItemType Directory -Force -Path $cookedLogs | Out-Null
Get-Process LivingFrontier -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Seconds 2
Remove-Item (Join-Path $cookedLogs 'LivingFrontier.log') -Force -ErrorAction SilentlyContinue

$commonArgs = @('-log', '-nullrhi', '-unattended', '-nosound', '-windowed', '-ResX=640', '-ResY=480')

function Start-Server([string]$tag) {
    $log = Join-Path $cookedLogs "$tag.log"
    Remove-Item $log -Force -ErrorAction SilentlyContinue
    $args = @('"LandingBasin?Listen"', '-port=7777', '-lfautotest') + $commonArgs + @("-abslog=$log")
    $p = Start-Process -FilePath $exe -ArgumentList $args -PassThru -WindowStyle Hidden
    Write-Host "   $tag pid $($p.Id)"
    return [pscustomobject]@{ Proc = $p; Log = $log }
}

function Stop-Game {
    Get-Process LivingFrontier -ErrorAction SilentlyContinue | Stop-Process -Force
    Start-Sleep -Seconds 2
}

Write-Host "== RUN 1: build, let it save, then demolish a real structure ==" -ForegroundColor Cyan
$run1 = Start-Server 'demolition_run1'

$deadline = (Get-Date).AddSeconds(180)
$demolished = $false
while ((Get-Date) -lt $deadline) {
    Start-Sleep -Seconds 2
    if ((Test-Path $run1.Log) -and
        (Select-String -Path $run1.Log -Pattern 'demolish self-check complete' -Quiet -ErrorAction SilentlyContinue)) {
        $demolished = $true
        break
    }
    if ($run1.Proc.HasExited) { break }
}
Write-Host "   demolition self-check completed: $demolished"

if (-not $demolished) {
    $tail = if (Test-Path $run1.Log) { (Get-Content $run1.Log -Tail 12) -join [Environment]::NewLine } else { '(no log)' }
    Stop-Game
    throw "Run 1 never finished the demolition self-check.`nLast lines:`n$tail"
}

# Give the debounced save time to fire and the RPC to round-trip before killing.
Write-Host "   waiting for the debounced world save after the demolition..."
Start-Sleep -Seconds 10

$lines = Get-Content $run1.Log
$demolishIdx = -1
for ($i = $lines.Count - 1; $i -ge 0; $i--) {
    if ($lines[$i] -match 'demolish self-check complete') { $demolishIdx = $i; break }
}
$bootRestored = -1
foreach ($l in $lines) {
    $m = [regex]::Match($l, 'LF World: restored (\d+) structure')
    if ($m.Success) { $bootRestored = [int]$m.Groups[1].Value; break }
}
$savedAfter = -1
for ($i = $demolishIdx + 1; $i -lt $lines.Count; $i++) {
    $m = [regex]::Match($lines[$i], 'LF World: saved (\d+) structure')
    if ($m.Success) { $savedAfter = [int]$m.Groups[1].Value }
}
$gPassed = $false
for ($i = 0; $i -lt $lines.Count; $i++) {
    if ($lines[$i] -match 'demolish check G pass') { $gPassed = $true }
}
$checksLine = ($lines | Select-String -Pattern 'demolish self-check complete' | Select-Object -Last 1)
Write-Host "   boot restored: $bootRestored"
Write-Host "   demolish check G passed: $gPassed"
if ($checksLine) { Write-Host "   $($checksLine.Line.Substring($checksLine.Line.IndexOf('demolish self-check')))" }
Write-Host "   saved after demolition: $savedAfter (expected boot+1 = $($bootRestored + 1))"

Stop-Game

Write-Host "== RUN 2: a fresh server must not restore the demolished structure ==" -ForegroundColor Cyan
$run2 = Start-Server 'demolition_run2'
$restoreDeadline = (Get-Date).AddSeconds(180)
$restoreLine = $null
while ((Get-Date) -lt $restoreDeadline) {
    Start-Sleep -Seconds 2
    if (Test-Path $run2.Log) {
        $hit = Select-String -Path $run2.Log -Pattern 'LF World: restored' -ErrorAction SilentlyContinue | Select-Object -Last 1
        if ($hit) { $restoreLine = $hit; break }
    }
    if ($run2.Proc.HasExited) { break }
}
Start-Sleep -Seconds 2
Stop-Game

$restored2 = -1
if ($restoreLine) {
    $line = $restoreLine.Line
    $m = [regex]::Match($line, 'restored (\d+) structure')
    if ($m.Success) { $restored2 = [int]$m.Groups[1].Value }
    Write-Host "   $($line.Substring($line.IndexOf('LF World')))" -ForegroundColor Green
} else {
    Write-Host "   no restore line in run 2" -ForegroundColor Red
    if (Test-Path $run2.Log) {
        (Get-Content $run2.Log -Tail 12) | ForEach-Object { "   | $_" }
    }
}

Write-Host ""
Write-Host "== RESULT ==" -ForegroundColor Cyan
$expected = $bootRestored + 1
$okG = $gPassed
$okSaved = ($savedAfter -eq $expected)
$okRestore = ($restored2 -eq $expected)
if ($okG) { Write-Host "  [PASS] Owner demolished a genuinely built structure (check G)." -ForegroundColor Green }
else { Write-Host "  [FAIL] Check G did not pass - the removal it should prove never happened." -ForegroundColor Red }
if ($okSaved) { Write-Host "  [PASS] World save after demolition counted $savedAfter structure(s) (boot $bootRestored + 1)." -ForegroundColor Green }
else { Write-Host "  [FAIL] World save after demolition counted $savedAfter, expected $expected." -ForegroundColor Red }
if ($okRestore) { Write-Host "  [PASS] Fresh server restored $restored2 structure(s); the demolished building did not come back." -ForegroundColor Green }
else { Write-Host "  [FAIL] Fresh server restored $restored2 structure(s), expected $expected (boot+1)." -ForegroundColor Red }

if ($okG -and $okSaved -and $okRestore) { exit 0 }
exit 1
