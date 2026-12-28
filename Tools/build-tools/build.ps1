<#
.SYNOPSIS
    One-command Unreal build helper for THE LIVING FRONTIER.

.DESCRIPTION
    Builds the UnrealEditor target and/or the Game (monolithic listen-server) target
    for Win64 Development and writes each build's output to .git\build_<target>.log.

    The Game target (LivingFrontier) is the executable the multiplayer harness and the
    packaged game run. The Editor target (LivingFrontierEditor) is used for PIE and for
    packaging (cook/stage). Unreal holds a lock on LivingFrontier.exe while it runs, so the
    script refuses to build while the game is running unless -AllowWhileRunning is passed.

    This install has no Win64 Server target (KI-007); there is no dedicated-server build here.

.PARAMETER Target
    Editor, Game, or Both (default Both).

.PARAMETER EngineDir
    Unreal Engine root. Defaults to the engine installed on this machine.

.PARAMETER AllowWhileRunning
    Build even if LivingFrontier/UnrealEditor-Cmd/cl/link processes are present. Use only when
    you know a concurrent build or harness will not touch the same binaries.

.PARAMETER TimeoutSeconds
    Per-target timeout. Defaults to 1200.

.EXAMPLE
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File Tools\build-tools\build.ps1

.EXAMPLE
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File Tools\build-tools\build.ps1 -Target Game
#>
[CmdletBinding()]
param(
    [ValidateSet('Editor', 'Game', 'Both')]
    [string]$Target = 'Both',
    [string]$EngineDir = 'C:\Users\shubh\Epic Games\UE_5.7',
    [switch]$AllowWhileRunning,
    [int]$TimeoutSeconds = 1200
)

$ErrorActionPreference = 'Stop'

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$project = Join-Path $repoRoot 'Game\LivingFrontier.uproject'
$buildBat = Join-Path $EngineDir 'Engine\Build\BatchFiles\Build.bat'
$gameExe = Join-Path $repoRoot 'Game\Binaries\Win64\LivingFrontier.exe'

if (-not (Test-Path -LiteralPath $project)) {
    throw "Unreal project not found: $project"
}
if (-not (Test-Path -LiteralPath $buildBat)) {
    throw "Unreal Build.bat not found: $buildBat (pass -EngineDir <your UE root>)"
}

# Build logs live next to the repository metadata; fall back to Saved\BuildLogs outside git.
$logDir = Join-Path $repoRoot '.git'
if (-not (Test-Path -LiteralPath $logDir)) {
    $logDir = Join-Path $repoRoot 'Saved\BuildLogs'
    New-Item -ItemType Directory -Force -Path $logDir | Out-Null
}

if (-not $AllowWhileRunning) {
    $blocking = @(Get-Process -Name LivingFrontier, UnrealEditor-Cmd, cl, link -ErrorAction SilentlyContinue)
    if ($blocking.Count -gt 0) {
        $names = ($blocking | Group-Object Name | ForEach-Object { "$($_.Name) x$($_.Count)" }) -join ', '
        Write-Host "Build skipped: processes are running ($names). Close the game / wait for the other build to finish, or pass -AllowWhileRunning."
        exit 2
    }
}

switch ($Target) {
    'Editor' { $targets = @('LivingFrontierEditor') }
    'Game' { $targets = @('LivingFrontier') }
    default { $targets = @('LivingFrontierEditor', 'LivingFrontier') }
}

$failed = $false
foreach ($t in $targets) {
    $log = Join-Path $logDir ("build_{0}.log" -f $t)
    Write-Host ("=== Building {0} Win64 Development (log: {1}) ===" -f $t, $log)

    # cmd.exe mangles nested quotes when passed through Start-Process, so write a tiny batch
    # shim next to the log and run that. This keeps paths with spaces (the engine install) intact.
    $shim = Join-Path $logDir ("build_{0}.cmd" -f $t)
    $exitFile = Join-Path $logDir ("build_{0}.exit" -f $t)
    Remove-Item -LiteralPath $exitFile -Force -ErrorAction SilentlyContinue
    $shimLines = @(
        '@echo off',
        ('call "{0}" {1} Win64 Development -Project="{2}" -WaitMutex -NoHotReload > "{3}" 2>&1' -f $buildBat, $t, $project, $log),
        'set LF_EXIT=%ERRORLEVEL%',
        ('echo %LF_EXIT% > "{0}"' -f $exitFile),
        'exit /b %LF_EXIT%'
    )
    [IO.File]::WriteAllLines($shim, $shimLines, (New-Object System.Text.UTF8Encoding($false)))

    $proc = Start-Process -FilePath 'cmd.exe' -ArgumentList '/c', $shim -NoNewWindow -PassThru
    $timedOut = -not $proc.WaitForExit($TimeoutSeconds * 1000)
    if ($timedOut) {
        try { $proc.Kill() } catch { }
        Write-Host ("{0}: FAILED (timed out after {1} s; see {2})" -f $t, $TimeoutSeconds, $log)
        $failed = $true
        continue
    }
    # Start-Process -PassThru does not reliably expose ExitCode in Windows PowerShell 5.1, so the
    # shim records it in a file. Fall back to the process object if that file is missing.
    $code = $null
    if (Test-Path -LiteralPath $exitFile) {
        $codeText = (Get-Content -LiteralPath $exitFile -Raw -ErrorAction SilentlyContinue)
        if ($null -ne $codeText) {
            [int]$parsed = 0
            if ([int]::TryParse($codeText.Trim(), [ref]$parsed)) { $code = $parsed }
        }
    }
    if ($null -eq $code) { $code = $proc.ExitCode }
    if ($null -eq $code) {
        Write-Host ("{0}: FAILED (could not read an exit code; inspect {1})" -f $t, $log)
        $failed = $true
        continue
    }

    if (Test-Path -LiteralPath $log) {
        $summary = @(Select-String -Path $log -Pattern 'error C|error LNK|fatal error|Result:|Total execution time|Target is up to date' -ErrorAction SilentlyContinue |
            Select-Object -Last 4 | ForEach-Object { $_.Line.Trim() })
        foreach ($line in $summary) { Write-Host "  $line" }
    }

    if ($code -ne 0) {
        Write-Host ("{0}: FAILED (exit {1}; full log: {2})" -f $t, $code, $log)
        $failed = $true
        continue
    }
    Write-Host ("{0}: OK (exit 0)" -f $t)
}

if (Test-Path -LiteralPath $gameExe) {
    $exeTime = (Get-Item -LiteralPath $gameExe).LastWriteTime
    Write-Host ("Game exe: {0} (last written {1})" -f $gameExe, $exeTime.ToString('yyyy-MM-dd HH:mm:ss'))
} else {
    Write-Host "Game exe not found yet: $gameExe"
}

if ($failed) { exit 1 }
exit 0
