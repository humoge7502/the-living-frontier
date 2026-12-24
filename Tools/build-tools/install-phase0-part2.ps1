# Phase 0 installs part 2 — runs detached after VS installer exits.
# Waits for the orphaned VS install (parent shell was timed out), then: Epic Launcher, Context7, Playwright MCP, Unreal plugin.
$ErrorActionPreference = 'Continue'
$log = Join-Path $PSScriptRoot 'install-phase0.log'
function Log($m) { "$(Get-Date -Format o) $m" | Out-File -FilePath $log -Append -Encoding utf8 }

Log '--- part2 watcher started (waiting for VS installer to exit) ---'
while (Get-Process -Name vs_Community, winget -ErrorAction SilentlyContinue) { Start-Sleep -Seconds 20 }
Start-Sleep -Seconds 10
Log '--- VS installer exited; verifying VS ---'
$vsWhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (Test-Path $vsWhere) {
  & $vsWhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>&1 | ForEach-Object { Log "vswhere: $_" }
} else { Log 'vswhere NOT FOUND' }

Log '--- Epic Games Launcher ---'
winget install --id EpicGames.EpicGamesLauncher -e --accept-package-agreements --accept-source-agreements 2>&1 | ForEach-Object { Log $_ }
Log "Epic exit: $LASTEXITCODE"

Log '--- Context7 (Claude Code setup) ---'
npx -y ctx7 setup --claude 2>&1 | ForEach-Object { Log $_ }
Log "ctx7 exit: $LASTEXITCODE"

Log '--- Playwright MCP (Claude Code) ---'
claude mcp add playwright npx @playwright/mcp@latest 2>&1 | ForEach-Object { Log $_ }
Log "playwright mcp exit: $LASTEXITCODE"

Log '--- Unreal Engine Claude plugin ---'
claude plugin install unreal-engine-skills-for-claude-code@claude-plugins-official 2>&1 | ForEach-Object { Log $_ }
Log "plugin exit: $LASTEXITCODE"

Log '--- final verification ---'
Log "Blender exe: $(Test-Path 'C:\Program Files\Blender Foundation\Blender 5.3\blender.exe')"
Log "VS2022 dir: $(Test-Path 'C:\Program Files\Microsoft Visual Studio\2022')"
Log "Epic launcher exe: $(Test-Path 'C:\Program Files (x86)\Epic Games\Launcher\Portal\Binaries\Win64\EpicGamesLauncher.exe')"
Log '=== part2 DONE ==='
New-Item -ItemType File -Force -Path (Join-Path $PSScriptRoot 'install-phase0.done') | Out-Null
