# Phase 0 installer — run from repo root. Logs to install-phase0.log.
# Order matters: Blender (fast) -> VS2022 C++ workloads (large) -> Epic Launcher -> Claude extras.
$ErrorActionPreference = 'Continue'
$log = Join-Path $PSScriptRoot 'install-phase0.log'
function Log($m) { "$(Get-Date -Format o) $m" | Tee-Object -FilePath $log -Append }

Log '=== START Phase 0 installs ==='
Log '--- Blender ---'
winget install --id BlenderFoundation.Blender -e --accept-package-agreements --accept-source-agreements 2>&1 | ForEach-Object { Log $_ }
Log "Blender exit: $LASTEXITCODE"
blender --version 2>&1 | ForEach-Object { Log $_ }

Log '--- Visual Studio 2022 Community (NativeDesktop + NativeGame workloads) ---'
$vsArgs = '--passive --norestart --add Microsoft.VisualStudio.Workload.NativeDesktop --add Microsoft.VisualStudio.Workload.NativeGame --includeRecommended'
winget install --id Microsoft.VisualStudio.2022.Community -e --accept-package-agreements --accept-source-agreements --override $vsArgs 2>&1 | ForEach-Object { Log $_ }
Log "VS exit: $LASTEXITCODE"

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

Log '=== DONE Phase 0 installs ==='
Log '--- verification ---'
foreach ($t in @('blender','claude')) {
  $c = Get-Command $t -ErrorAction SilentlyContinue
  if ($c) { Log "$t FOUND $c.Source" } else { Log "$t MISSING" }
}
Log "VS2022 exists: $(Test-Path 'C:\Program Files\Microsoft Visual Studio\2022')"
Log "Epic launcher exists: $(Test-Path 'C:\Program Files (x86)\Epic Games\Launcher')"
