<#
.SYNOPSIS
  Samples NVIDIA GPU + LivingFrontier process memory to CSV during a rendered run.

.DESCRIPTION
  Read-only performance instrumentation for the visual-overhaul W6 pass (mission section 17).
  Pair it with a rendered session, e.g. in one terminal start:
    powershell -File Tools\build-tools\multiplayer_harness.ps1 -ClientCount 1 -RunSeconds 150 -Rendered
  and in another:
    powershell -File Documentation\VISUAL_OVERHAUL\tools\sample_gpu.ps1 -DurationSeconds 150

  Run on AC power (the 2026-12-31 audit showed battery power alone moved client frame times
  from ~7-10 ms to 40-70 ms). This script records machine state only; frame-time / p95 /
  >33 ms counts come from the rendered harness report and `stat unit` / Unreal Insights.

.PARAMETER ProcessName
  Process to sample (default LivingFrontier). The largest matching process is recorded.

.PARAMETER IntervalSeconds
  Sample interval (default 2 s).

.PARAMETER DurationSeconds
  How long to sample (default 180 s).

.PARAMETER OutCsv
  Output CSV path. Defaults to gallery/perf/gpu_sample_<timestamp>.csv.
#>
[CmdletBinding()]
param(
    [string]$ProcessName = 'LivingFrontier',
    [int]$IntervalSeconds = 2,
    [int]$DurationSeconds = 180,
    [string]$OutCsv = ''
)

$ErrorActionPreference = 'SilentlyContinue'

if (-not $OutCsv) {
    $stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
    $OutCsv = Join-Path $PSScriptRoot ("..\gallery\perf\gpu_sample_{0}.csv" -f $stamp)
}
$OutCsv = [System.IO.Path]::GetFullPath($OutCsv)
New-Item -ItemType Directory -Force -Path (Split-Path $OutCsv) | Out-Null

' time,gpu_util_pct,mem_used_mb,mem_total_mb,power_w,sm_clock_mhz,temp_c,game_ws_mb,game_private_mb' |
    Set-Content -Path $OutCsv -Encoding ascii

$end = (Get-Date).AddSeconds($DurationSeconds)
while ((Get-Date) -lt $end) {
    $query = & nvidia-smi --query-gpu=utilization.gpu,memory.used,memory.total,power.draw,clocks.sm,temperature.gpu `
        --format=csv,noheader,nounits 2>$null
    $p = if ($query) { ($query -split ',') | ForEach-Object { $_.Trim() } } else { @('','','','','','') }

    $proc = Get-Process -Name $ProcessName -ErrorAction SilentlyContinue |
        Sort-Object WorkingSet64 -Descending | Select-Object -First 1
    $ws  = if ($proc) { [int]($proc.WorkingSet64 / 1MB) } else { 0 }
    $priv = if ($proc) { [int]($proc.PrivateMemorySize64 / 1MB) } else { 0 }

    $row = '{0},{1},{2},{3},{4},{5},{6},{7},{8}' -f `
        (Get-Date -Format 'HH:mm:ss'), $p[0], $p[1], $p[2], $p[3], $p[4], $p[5], $ws, $priv
    Add-Content -Path $OutCsv -Value $row

    Start-Sleep -Seconds $IntervalSeconds
}

Write-Output ("GPU sample written: {0}" -f $OutCsv)
