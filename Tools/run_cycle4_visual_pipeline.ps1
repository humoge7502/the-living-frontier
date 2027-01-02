<#
.SYNOPSIS
    Runs the Unreal Engine 5.7 stages of the Cycle 4 Visual Overhaul pipeline:
    1) Import 20 FBX meshes + 24 PBR textures (import_assets.py)
    2) Rebuild /Game/Maps/LandingBasin with 4-layer M_Terrain, WPO wind, water, distant mountains (make_landing_basin.py)
    3) Cook Windows content
    4) Run LivingFrontier.exe -lfartqa capture with nvidia-smi GPU/VRAM sampling and archive screenshots
#>
[CmdletBinding()]
param(
    [string]$EngineDir = 'C:\Users\shubh\Epic Games\UE_5.7',
    [string]$GalleryName = '06_world_overhaul_20261231'
)

$ErrorActionPreference = 'Stop'
$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$uproject = Join-Path $repoRoot 'Game\LivingFrontier.uproject'
$ueCmd = Join-Path $EngineDir 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$gameExe = Join-Path $repoRoot 'Game\Binaries\Win64\LivingFrontier.exe'
$importScript = (Join-Path $repoRoot 'Art\Source\import_assets.py') -replace '\\', '/'
$levelScript = Join-Path $repoRoot 'Tools\world-generator\make_landing_basin.py'
$galleryDir = Join-Path $repoRoot "Documentation\VISUAL_OVERHAUL\gallery\$GalleryName"
$logDir = Join-Path $repoRoot '.git'

if (-not (Test-Path $ueCmd)) { throw "UnrealEditor-Cmd.exe not found at $ueCmd" }
if (-not (Test-Path $gameExe)) { throw "LivingFrontier.exe not found at $gameExe" }

Write-Host "=== [1/4] Importing 20 FBX meshes + 24 PBR textures into UE 5.7 ===" -ForegroundColor Cyan
& $ueCmd $uproject "-ExecutePythonScript=$importScript" -unattended -nop4 -nosplash -nullrhi -stdout -FullStdOutLogOutput
if ($LASTEXITCODE -ne 0) { throw "import_assets.py failed with exit code $LASTEXITCODE" }

Write-Host "=== [2/4] Rebuilding /Game/Maps/LandingBasin (materials, lighting, distant mountains, pond) ===" -ForegroundColor Cyan
& $ueCmd $uproject -run=pythonscript "-script=$levelScript" -unattended -nullrhi -NoSound -stdout -FullStdOutLogOutput
if ($LASTEXITCODE -ne 0) { throw "make_landing_basin.py failed with exit code $LASTEXITCODE" }

Write-Host "=== [3/4] Cooking Windows content ===" -ForegroundColor Cyan
& $ueCmd $uproject -run=Cook -TargetPlatform=Windows -unattended -nullrhi -NoSound -stdout -FullStdOutLogOutput
if ($LASTEXITCODE -ne 0) { throw "Cook failed with exit code $LASTEXITCODE" }

Write-Host "=== [4/4] Capturing 10 -lfartqa screenshots + GPU/VRAM telemetry ===" -ForegroundColor Cyan
New-Item -ItemType Directory -Force -Path $galleryDir | Out-Null
$lfartLog = Join-Path $logDir 'lfart_cycle4.log'
$gpuCsv = Join-Path $galleryDir 'gpu_telemetry.csv'
Remove-Item -Force -ErrorAction SilentlyContinue $lfartLog, $gpuCsv

$gpuJob = Start-Job -ScriptBlock {
    param($outCsv)
    "timestamp,gpu_util_pct,mem_used_mib,mem_total_mib,temp_c" | Out-File -FilePath $outCsv -Encoding utf8
    while ($true) {
        $line = & nvidia-smi --query-gpu=timestamp,utilization.gpu,memory.used,memory.total,temperature.gpu --format=csv,noheader,nounits 2>$null
        if ($line) { $line | Out-File -FilePath $outCsv -Append -Encoding utf8 }
        Start-Sleep -Milliseconds 500
    }
} -ArgumentList $gpuCsv

try {
    $proc = Start-Process -FilePath $gameExe -ArgumentList '/Game/Maps/LandingBasin', '-lfartqa', '-windowed', '-ResX=1280', '-ResY=720', '-unattended', '-nosplash', '-nop4', '-d3d12', "-abslog=$lfartLog" -Wait -PassThru
    if ($proc.ExitCode -ne 0) { throw "LivingFrontier.exe -lfartqa exited with code $($proc.ExitCode)" }
} finally {
    Stop-Job $gpuJob -ErrorAction SilentlyContinue
    Remove-Job $gpuJob -Force -ErrorAction SilentlyContinue
}

$shotDirs = @(
    (Join-Path $repoRoot 'Game\Saved\Cooked\Windows\LivingFrontier\Saved\Screenshots\Windows'),
    (Join-Path $repoRoot 'Game\Saved\Screenshots\Windows')
)
$copied = 0
foreach ($d in $shotDirs) {
    if (Test-Path $d) {
        Get-ChildItem -Path $d -Filter 'LFART_*.png' | ForEach-Object {
            Copy-Item -Path $_.FullName -Destination (Join-Path $galleryDir $_.Name) -Force
            $copied++
        }
    }
}

Write-Host "=== COMPLETE: $copied screenshots archived to $galleryDir ===" -ForegroundColor Green
Write-Host "GPU telemetry: $gpuCsv"
Write-Host "Capture log:   $lfartLog"
