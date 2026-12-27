# Multiplayer/world restart harness: proves structures survive a server restart.
#
# Run 1: server starts with -lfautotest, whose authority check 7 builds a real structure through
#        the production build transaction. That triggers a debounced world save.
# Then:  the server is killed and a fresh process starts against the same backend.
# Run 2: the fresh server loads the world document and rebuilds the structure.
#
# Pass condition: run 2's log contains "LF World: restored <n> structure(s)" with n >= 1.
$ErrorActionPreference = 'Stop'

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$exe = Join-Path $repoRoot 'Game\Binaries\Win64\LivingFrontier.exe'
$cookedLogs = Join-Path $repoRoot 'Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs'
$serverLog = Join-Path $cookedLogs 'LivingFrontier.log'

New-Item -ItemType Directory -Force -Path $cookedLogs | Out-Null
Get-Process LivingFrontier -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Seconds 2
Remove-Item $serverLog -Force -ErrorAction SilentlyContinue

$commonArgs = @('-log', '-nullrhi', '-unattended', '-nosound', '-windowed', '-ResX=640', '-ResY=480')

function Start-Server([string]$tag) {
    $log = Join-Path $cookedLogs "$tag.log"
    Remove-Item $log -Force -ErrorAction SilentlyContinue
    $args = @('"LandingBasin?Listen"', '-port=7777', '-lfautotest') + $commonArgs + @("-abslog=$log")
    $p = Start-Process -FilePath $exe -ArgumentList $args -PassThru -WindowStyle Hidden
    Write-Host "   $tag pid $($p.Id)"
    return [pscustomobject]@{ Proc = $p; Log = $log }
}

Write-Host "== RUN 1: build a structure, let it save ==" -ForegroundColor Cyan
$run1 = Start-Server 'world_run1'

# Wait for the build check to pass, then for the 2 s debounce plus the RPC to complete.
$deadline = (Get-Date).AddSeconds(180)
$built = $false
while ((Get-Date) -lt $deadline) {
    Start-Sleep -Seconds 2
    if ((Test-Path $run1.Log) -and
        (Select-String -Path $run1.Log -Pattern 'authority check 7 pass' -Quiet -ErrorAction SilentlyContinue)) {
        $built = $true
        break
    }
    if ($run1.Proc.HasExited) { break }
}
Write-Host "   structure built: $built"

if (-not $built) {
    $tail = if (Test-Path $run1.Log) { (Get-Content $run1.Log -Tail 12) -join [Environment]::NewLine } else { '(no log)' }
    $run1.Proc | Stop-Process -Force -ErrorAction SilentlyContinue
    throw "Run 1 never built a structure, so there is nothing to persist.`nLast lines:`n$tail"
}

# Give the debounced save time to fire and the RPC to round-trip before killing.
Write-Host "   waiting for the debounced world save..."
Start-Sleep -Seconds 12
$savedLine = Select-String -Path $run1.Log -Pattern 'LF World: saved' -ErrorAction SilentlyContinue | Select-Object -Last 1
if ($savedLine) { Write-Host "   save: $($savedLine.Line.Substring($savedLine.Line.IndexOf('LF World')))" -ForegroundColor Green }
else { Write-Host "   no save line in run 1" -ForegroundColor Yellow }

$run1.Proc | Stop-Process -Force -ErrorAction SilentlyContinue
Start-Sleep -Seconds 3
Get-Process LivingFrontier -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Seconds 2

Write-Host "== RUN 2: fresh server must restore it ==" -ForegroundColor Cyan
$run2 = Start-Server 'world_run2'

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
Get-Process LivingFrontier -ErrorAction SilentlyContinue | Stop-Process -Force

$restoredCount = -1
if ($restoreLine) {
    $line = $restoreLine.Line
    $m = [regex]::Match($line, 'restored (\d+) structure')
    if ($m.Success) { $restoredCount = [int]$m.Groups[1].Value }
    Write-Host "   $($line.Substring($line.IndexOf('LF World')))" -ForegroundColor Green
} else {
    Write-Host "   no restore line in run 2" -ForegroundColor Red
    if (Test-Path $run2.Log) {
        (Get-Content $run2.Log -Tail 12) | ForEach-Object { "   | $_" }
    }
}

Write-Host ""
Write-Host "== RESULT ==" -ForegroundColor Cyan
if ($restoredCount -ge 1) {
    Write-Host "  [PASS] Structures survived a server restart: $restoredCount restored." -ForegroundColor Green
    exit 0
}
Write-Host "  [FAIL] A restart did not restore the structure (restored=$restoredCount)." -ForegroundColor Red
exit 1
