<#
.SYNOPSIS
    Package the Windows client (Development) from the current source tree.

.DESCRIPTION
    Wraps the BuildCookRun invocation that produced and verified the 2026-12-27 candidate
    (see Documentation/AUDITS/2026-12-27-packaged-candidate.md):

        RunUAT.bat BuildCookRun -project=... -noP4 -platform=Win64 -clientconfig=Development
                    -cook -stage -pak -archive -archivedirectory=<ArchiveDir>
                    -map=/Game/Maps/LandingBasin -nocompileeditor -unattended -utf8output

    No -build step is run by default: the Game target is expected to be built first
    (Build.bat LivingFrontier Win64 Development ... -WaitMutex -NoHotReload), so the
    package stages the binary that was just built and tested. Pass -Build to let
    UAT rebuild the binary as part of the run (it will fail on LNK1104 if any
    LivingFrontier.exe is still running).

    The output is a ~830 MB staged Windows package: LivingFrontier.exe + Paks
    (pak/ucas/utoc) + Engine runtime. It is staged under <ArchiveDir> directly
    (Engine/, LivingFrontier/, LivingFrontier.exe, Manifest_*.txt).

    The candidate was verified by launching <ArchiveDir>\LivingFrontier.exe:
        /Game/Maps/LandingBasin -nullrhi -unattended -nosplash -nosound -nop4 -lfautotest
        /Game/Maps/LandingBasin -lfvisualqa -windowed -unattended -nosplash
    (headless self-check PASS; 5 screenshots captured; clean exit 0).

.PARAMETER ArchiveDir
    Output directory. Default: <repo>\Dist\Windows

.PARAMETER EngineDir
    Unreal Engine root. Default: C:\Users\shubh\Epic Games\UE_5.7

.PARAMETER Build
    Let UAT run the build step as well (default: stage the already-built binary).

.EXAMPLE
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File Tools\build-tools\package_windows.ps1
#>
param(
    [string]$ArchiveDir = '',
    [string]$EngineDir = 'C:\Users\shubh\Epic Games\UE_5.7',
    [switch]$Build
)

$ErrorActionPreference = 'Stop'
$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if ([string]::IsNullOrEmpty($ArchiveDir)) { $ArchiveDir = Join-Path $repoRoot 'Dist\Windows' }
$project = Join-Path $repoRoot 'Game\LivingFrontier.uproject'
$uat = Join-Path $EngineDir 'Engine\Build\BatchFiles\RunUAT.bat'

if (-not (Test-Path $uat)) { Write-Error "RunUAT.bat not found at $uat"; exit 2 }
if (-not (Test-Path $project)) { Write-Error "Project not found at $project"; exit 2 }

$running = Get-Process LivingFrontier -ErrorAction SilentlyContinue
if ($running) {
    Write-Host "Warning: LivingFrontier.exe is running (pid $($running.Id -join ',')). A -Build run would fail to link; the default no-build run only cooks/stages."
}

$uatArgs = @(
    'BuildCookRun',
    "-project=$project",
    '-noP4',
    '-platform=Win64',
    '-clientconfig=Development',
    '-cook',
    '-stage',
    '-pak',
    '-archive',
    "-archivedirectory=$ArchiveDir",
    '-map=/Game/Maps/LandingBasin',
    '-nocompileeditor',
    '-unattended',
    '-utf8output'
)
if ($Build) { $uatArgs += '-build' }

$logFile = Join-Path $repoRoot 'uat_package.log'
Write-Host "Packaging to: $ArchiveDir"
& $uat @uatArgs *> $logFile
$code = $LASTEXITCODE
$result = Select-String -Path $logFile -Pattern 'BUILD SUCCESSFUL|BUILD FAILED|AutomationTool exiting' -ErrorAction SilentlyContinue |
    Select-Object -Last 3 | ForEach-Object { $_.Line.Trim() }
$result | ForEach-Object { Write-Host $_ }
if ($code -ne 0) { Write-Host "UAT failed (exit $code). See $logFile"; exit $code }
Write-Host "Packaged: $ArchiveDir"
exit 0
