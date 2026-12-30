# THE LIVING FRONTIER — project instructions (DeepSeek Harness)

Read first: `CURRENT_STATUS.md`, `Documentation/GAME_DESIGN.md`, `Documentation/TECHNICAL_DESIGN.md`, `Documentation/PRODUCTION_ROADMAP.md`.

## Non-negotiables
- Server-authoritative for inventory/currency/progression/world changes (Documentation/SECURITY.md, NETWORKING.md).
- No secrets in git; no unlicensed assets (Documentation/ASSET_LICENCES.md); no direct commits to `main`.
- Nothing is "done" without compile + relevant tests + evidence. Never disable tests to go green.
- Modular monolith first; Nakama is control plane, not the world simulator (ADR-0002).
- Paid services / prod deploys / destructive ops need explicit owner approval.

## Phase discipline
Follow PRODUCTION_ROADMAP.md in order. Phase 1 = polished PC vertical slice before MMO scale (ADR-0003).

## Team
28 specialists are defined in `.claude/agents/` (accessibility-engineer, animation-engineer, audio-director,
backend-engineer, build-engineer, character-artist, cinematics-director, environment-artist,
game-design-director, game-director, gameplay-engineer, graphics-engineer, multiplayer-engineer,
narrative-designer, network-qa-engineer, npc-ai-engineer, performance-engineer, physics-engineer,
production-manager, qa-engineer, security-engineer, technical-director, tools-engineer, ui-ux-designer,
unreal-architect, vfx-artist, world-builder, world-simulation-engineer), coordinated by
game-director / technical-director / production-manager. Max 4-6 active at once; never parallel-edit
the same files.

DeepSeek Harness does not register Claude Code agent files as native subagents. When a task matches a
specialist: (1) read `.claude/agents/<name>.md` and follow its Owns/Working rules as role guidance;
(2) load the matching project skill(s) from `.agents/skills/`; (3) if delegating with the DSH subagent
tool, include the role guidance, skill, acceptance criteria, and files not to edit in the task prompt.

## Skills
- Project skills (18) are mirrored in `.agents/skills/` from `.claude/skills/`: animation, asset-validation,
  audio, blueprints, cross-platform, game-design, materials-and-shaders, multiplayer, npc-ai, performance,
  photorealistic-art, procedural-generation, release, security, server-authority, testing, unreal-cpp,
  worldbuilding. `.claude/skills/` is the Claude Code source; keep the `.agents/skills/` mirror in sync
  when either changes.
- Global Godot/Blender skills are also available from `~/.dsh/skills/`: `godot-patterns`, `godot-testing`,
  `blender-motion-state-inspection`.
- Unreal plugin skills mirrored in `.agents/skills/` from the Claude Code plugin
  `unreal-engine-skills-for-claude-code` v3.1.2: `create-toolset` (author/extend ToolsetRegistry
  toolsets), `unreal-mcp` (drive a live Unreal Editor via MCP — only when actually connected, see below),
  `unreal-skill` (author in-editor Unreal Agent Skills; distinct from harness skills).

## Rules
Read the relevant rule in `.claude/rules/` before working: architecture, asset-standards,
blueprint-standards, cpp-standards, networking, performance, security, testing.

## Workflows
DeepSeek Harness does not load Claude Code slash commands from `.claude/commands/*.md`. When the user
asks for one, read that file and follow it: `/build-feature` (one feature end-to-end), `/game-audit`,
`/game-plan`, `/network-test`, `/performance-audit`, `/release-check`, `/visual-review`.

## Permissions and safety (mirroring `.claude/settings.json`)
- Never read or edit `.env`; use `.env.example`. No secrets in git, logs, or commits.
- No `git push --force`, no `git reset --hard`, and no direct commits to `main` without explicit owner approval.
- Unreal MCP is localhost-only — never expose `:8000`.

## Unreal MCP status
The Unreal skills above are present, but a live editor MCP connection is **not** configured yet: there
is no `.mcp.json`, and the engine `ModelContextProtocol` / `AllToolsets` plugins are absent from the
installed UE 5.7.4 binary (see `CURRENT_STATUS.md` / `CHANGELOG.md`). Do not claim editor MCP tools are
available. When an engine build ships them: enable `Unreal MCP` + `All Toolsets` in UE, restart, run
`ModelContextProtocol.GenerateClientConfig ClaudeCode` in the editor console, then register the
localhost server in the DSH profile patch and verify `tools/list` before using `unreal-mcp`.
