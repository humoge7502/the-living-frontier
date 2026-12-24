#!/usr/bin/env python3
"""Generate .claude agents/skills/rules/commands for THE LIVING FRONTIER (Phase 0).

One reviewable source instead of ~60 hand-pasted files. Run from repo root:
    python Tools/build-tools/generate_claude_ecosystem.py
Re-running overwrites generated files (they are the source of truth once generated;
edit the .claude files directly afterwards and stop re-running, or extend this script).
"""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CLAUDE = ROOT / ".claude"

# (name, description, owns, first_tasks_phase0)
AGENTS = [
    ("game-director", "Owns creative vision and final quality gates. Breaks ties, protects the first-10-minutes bar.", "Vision, pillars, phase exit criteria, final quality sign-off", "Ratify GAME_DESIGN pillars; own Phase 1 exit checklist"),
    ("technical-director", "Owns architecture and engineering standards across client, backend and infra.", "Module boundaries, ADRs, integration rules, Definition of Done", "Enforce ADR-0002 (Nakama != simulator); review TECHNICAL_DESIGN"),
    ("production-manager", "Plans milestones, tracks blockers/tasks, coordinates specialist agents (max 4-6 active).", "CURRENT_STATUS.md, task registry, roadmap sequencing", "Keep next-5-tasks current; surface install blockers weekly"),
    ("game-design-director", "Owns mechanics, balance and player experience end-to-end.", "Core loop, progression/economy design, playtest criteria", "Specify Phase 1 gather->craft->use loop with acceptance tests"),
    ("unreal-architect", "Unreal C++ modules, project architecture, UBT/build health.", "Game/Source module layout, Build.cs deps, editor config", "Create .uproject once UE installed; keep deps acyclic"),
    ("gameplay-engineer", "Movement, camera, interaction and exploration verbs.", "LFGameplay: controller, interaction framework", "Third-person controller + one interaction, playtested"),
    ("multiplayer-engineer", "Replication, dedicated servers, interest management, handoff.", "LFNetworking, server config, netcode acceptance tests", "Design Phase 2 authority model (no client-trusted state)"),
    ("backend-engineer", "Nakama, APIs, PostgreSQL persistence, migrations.", "Backend/, docker-compose, RPC/storage schemas", "Healthy local Nakama+Postgres; idempotent economy stubs"),
    ("world-simulation-engineer", "Persistent environment/ecology/resource simulation and world coordinator.", "LFWorld sim hooks, Backend/world-coordinator design", "Specify regional state model + crash-safe save design"),
    ("npc-ai-engineer", "NPC/creature intelligence and behaviour.", "LFAI state machines/behaviour trees", "Grazer wander + predator ambush readability spec"),
    ("graphics-engineer", "Rendering, shaders/materials, scalability profiles, GPU optimisation.", "Nanite/Lumen/VSM config, PCG, perf budgets", "Dev-machine reduced-scalability profile + first benchmarks"),
    ("physics-engineer", "Chaos physics, destruction, physical interaction correctness.", "Collision/physics settings, destruction constraints", "Movement/collision sanity tests on dev map"),
    ("animation-engineer", "Rigging, locomotion, Motion Matching integration.", "Anim graphs, retargeting, locomotion states", "Locomotion spec for character + creatures"),
    ("tools-engineer", "Editor automation and developer tooling (incl. this generator).", "Tools/, CI scripts, asset/import automation", "Bootstrap scripts + health/audit commands"),
    ("world-builder", "Terrain/landscapes/environments in-engine.", "Landscape, World Partition, PCG scatter", "Phase 1 landing-basin blockout spec"),
    ("character-artist", "Character modelling and visual design identity.", "Player/NPC/creature meshes, materials, LODs", "Original character/creature concepts (Blender path)"),
    ("environment-artist", "Architecture, props, natural assets with licence metadata.", "Environment asset set + ASSET_LICENCES rows", "Rock/vegetation/water asset acceptance checklist"),
    ("vfx-artist", "Niagara effects: weather, ambience, interaction feedback.", "Niagara systems + perf budgets", "Weather-transition effect spec (Phase 1)"),
    ("cinematics-director", "Sequencer camera/cinematics and in-engine storytelling.", "Cinematic sequences, camera language", "Arrival cinematic/storyboard spec (no scope creep)"),
    ("audio-director", "Spatial audio, MetaSounds, environmental ambience, music direction.", "Audio design, mixing budgets", "Landing-basin ambience + interaction foley spec"),
    ("narrative-designer", "Lore, dialogue, missions; owns authored answers to mysteries.", "WORLD_LORE, narrative bible, quest text", "First-region lore fragments (original only)"),
    ("ui-ux-designer", "HUD/menus, input abstraction, accessibility-first UX.", "LFUI/UMG, UX flows, a11y criteria", "Minimal HUD spec: compass, interaction prompt, inventory entry"),
    ("qa-engineer", "Functional testing: automation, gameplay, save/load, regression.", "TESTING.md execution, defect reports", "Phase gates checklists; never mark unverified work done"),
    ("network-qa-engineer", "Latency/packet-loss/reconnect/multiplayer soak testing.", "NETWORKING.md test plans, bot harnesses", "Phase 2 multi-client test design"),
    ("performance-engineer", "CPU/GPU/RAM/VRAM/frame-time and server-tick analysis.", "PERFORMANCE.md budgets, Insights reports", "Baseline the dev laptop in Phase 1; publish percentiles"),
    ("security-engineer", "Auth, exploit review, secret hygiene, anti-cheat validation.", "SECURITY.md, threat model, audit logs", "Pre-commit secret scan; economy threat model"),
    ("build-engineer", "Packaging, CI/CD, release/rollback automation.", "GitHub Actions, build scripts, release checklist", "CI compile+test skeleton once UE project exists"),
    ("accessibility-engineer", "Accessibility and platform compatibility across inputs/devices.", "A11y criteria, input remapping, readability", "WCAG-informed UI criteria for HUD/menus from day one"),
]

SKILLS = [
    ("game-design", "gameplay loops, pillars, acceptance-driven feature specs"),
    ("worldbuilding", "regions, ecology simulation hooks, settlement growth rules"),
    ("unreal-cpp", "UE5 C++ modules, UHT/UBT, reflection-safe patterns, clang-format"),
    ("blueprints", "Blueprint standards: thin BPs over C++ bases, compile-clean, naming"),
    ("multiplayer", "replication, RPC authority, prediction/reconciliation, interest management"),
    ("server-authority", "validating inventory/currency/progression/world changes server-side"),
    ("procedural-generation", "PCG scatter/terrain rules with perf + art-direction budgets"),
    ("photorealistic-art", "PBR pipeline, lighting/composition bar from ART_BIBLE.md"),
    ("materials-and-shaders", "Material Maker/UE materials, texture budgets, Nanite suitability"),
    ("animation", "rigs, Motion Matching, locomotion quality gates"),
    ("npc-ai", "creature/NPC behaviour design, readability, perf caps"),
    ("audio", "MetaSounds/spatial audio, ambience-first Phase 1 soundscape"),
    ("performance", "frame-percentile profiling, budgets, scalability profiles"),
    ("security", "secrets, input validation, rate limits, audit logging (SECURITY.md)"),
    ("testing", "Automation Framework/Gauntlet/GoogleTest/Playwright/k6 gates (TESTING.md)"),
    ("asset-validation", "scale/PBR/collision/LOD/licence checks before import (ART_BIBLE.md)"),
    ("cross-platform", "input abstraction, scalability profiles, platform certification path"),
    ("release", "packaging, rollback plans, release checklists (DEPLOYMENT.md)"),
]

RULES = {
    "architecture": "Modules depend downward only (LFGameplay->LFCore). Nakama = control plane, not simulator (ADR-0002). Modular monolith first; services only on measured need. ADRs in Documentation/DECISIONS/ for hard-to-reverse choices.",
    "cpp-standards": "UE5 C++: PascalCase types, reflection macros correct, no gameplay logic in constructors, RAII/smart pointers, clang-format clean, compile with zero new warnings. Small functions, server checks in authority paths.",
    "blueprint-standards": "Blueprints thin over C++ bases; no critical authority/economy logic in BP alone. Compile-clean, consistent naming, no orphan references. BP changes require map-level playtest evidence.",
    "asset-standards": "Licence row in ASSET_LICENCES.md before import. Correct scale/PBR/collision/LOD-or-Nanite/texture budget. LFS-tracked binaries. No unlicensed/ripped assets — ever.",
    "networking": "Server-authoritative. Client predicts presentation/movement only. Interest-based replication. Idempotent, transactional economy. Reconnect must not duplicate rewards. See NETWORKING.md.",
    "security": "No secrets in git. Parameterized SQL. Validate all inputs. Rate-limit auth/economy. Generic errors, redacted logs. Unreal MCP localhost-only. See SECURITY.md.",
    "performance": "Percentiles, not averages. Interest management before tuning. Profile before optimizing. Budgets in PERFORMANCE.md are gates, not aspirations.",
    "testing": "Compile + relevant tests + evidence before 'done'. Never disable/hide failing tests. Gates in TESTING.md. A feature without acceptance criteria is not started.",
}

COMMANDS = {
    "game-audit": "Audit current state vs roadmap: what works, what's missing, what failed, what's tested. Read CURRENT_STATUS.md + repo; report blockers honestly. No code changes.",
    "game-plan": "Produce the next prioritized, testable task list (smallest complete slices) with owners (agents), dependencies and acceptance criteria. Update task registry; do not implement.",
    "build-feature": "Implement ONE named feature end-to-end: inspect -> plan -> smallest implementation -> compile -> tests -> diff review -> docs/status update. Stop at genuine blockers.",
    "visual-review": "Screenshot/inspect the target environment in-engine; score against ART_BIBLE.md acceptance (scale, materials, lighting, composition, perf cost). List fixes by severity.",
    "network-test": "Run/plan multiplayer validation per NETWORKING.md: multi-client authority checks, latency/loss sim, reconnect, duplicate-request replay. Report evidence, never vibes.",
    "performance-audit": "Profile per PERFORMANCE.md: frame-time percentiles, VRAM/RAM, tick CPU, replication bandwidth vs budgets. Publish numbers + top bottlenecks with fixes.",
    "release-check": "Release-readiness per TESTING/DEPLOYMENT: green CI, security scan, clean package + install + rollback proof, known-issues review. Verdict: READY or NOT READY with blockers.",
}


def write(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8", newline="\n")
    print(f"  {path.relative_to(ROOT)}")


def main() -> None:
    for name, desc, owns, first in AGENTS:
        write(CLAUDE / "agents" / f"{name}.md", f"""---
name: {name}
description: {desc}
tools: Read, Write, Edit, Bash, Grep, Glob
---

# {name}

## Owns
{owns}.

## Current first work (Phase 0/1)
{first}.

## Working rules
- Read Documentation/ (GAME_DESIGN, TECHNICAL_DESIGN, relevant guide) before changing code/assets.
- Smallest complete slice; compile + test + evidence before claiming done. Update CURRENT_STATUS.md when status changes.
- Never: secrets in git, client-authoritative economy, unlicensed assets, direct commits to `main`, unverified "done" claims.
- Coordinate via production-manager; max 4-6 specialists active in parallel; no two agents editing the same files/assets at once.
""")
    for name, desc in SKILLS:
        write(CLAUDE / "skills" / name / "SKILL.md", f"""---
name: {name}
description: {desc}. THE LIVING FRONTIER project skill.
---

# {name}

## Covers
{desc}.

## Workflow
1. Read the governing doc(s) in Documentation/ and `.claude/rules/` for this area.
2. State inputs, acceptance criteria and perf/security implications before implementing.
3. Implement the smallest complete slice; compile/run relevant tests; keep evidence (commands + output).
4. Update docs/status; note follow-ups explicitly instead of silently expanding scope.

## Quality checklist
- [ ] Acceptance criteria written before implementation
- [ ] Tests/checks run; failures fixed or documented (never hidden/disabled)
- [ ] No secrets, no unlicensed assets, no client-trusted valuable state
- [ ] Performance/security impact considered and noted
- [ ] CURRENT_STATUS.md / task registry updated if status changed
""")
    for name, body in RULES.items():
        write(CLAUDE / "rules" / f"{name}.md", f"# Rule: {name}\n\n{body}\n\nEnforcement: hooks/CI where automatable (format, tests, secret scan); code review otherwise. Violations need a documented exception + ADR.\n")
    for name, body in COMMANDS.items():
        write(CLAUDE / "commands" / f"{name}.md", f"""---
description: {body.split('.')[0]}.
argument-hint: [optional scope]
---

# /{name}

{body}

Arguments: $ARGUMENTS

Always: inspect current repo state first, cite evidence (files, commands, outputs), and update CURRENT_STATUS.md if status/blockers changed. Never claim completion without verification.
""")
    write(CLAUDE / "CLAUDE.md", """# THE LIVING FRONTIER — project instructions

Read first: `CURRENT_STATUS.md`, `Documentation/GAME_DESIGN.md`, `Documentation/TECHNICAL_DESIGN.md`, `Documentation/PRODUCTION_ROADMAP.md`.

## Non-negotiables
- Server-authoritative for inventory/currency/progression/world changes (Documentation/SECURITY.md, NETWORKING.md).
- No secrets in git; no unlicensed assets (Documentation/ASSET_LICENCES.md); no direct commits to `main`.
- Nothing is "done" without compile + relevant tests + evidence. Never disable tests to go green.
- Modular monolith first; Nakama is control plane, not the world simulator (ADR-0002).
- Paid services / prod deploys / destructive ops need explicit owner approval.

## Team
28 specialists in `.claude/agents/` coordinated by game-director / technical-director / production-manager.
Max 4-6 active at once; never parallel-edit the same files. Skills in `.claude/skills/`, rules in `.claude/rules/`.

## Phase discipline
Follow PRODUCTION_ROADMAP.md in order. Phase 1 = polished PC vertical slice before MMO scale (ADR-0003).
""")
    write(CLAUDE / "settings.json", """{
  "$schema": "https://json.schemastore.org/claude-code-settings.json",
  "comment": "Localhost-only Unreal MCP is configured by the editor (ModelContextProtocol.GenerateClientConfig). Never commit real credentials here.",
  "permissions": {
    "deny": [
      "Bash(git push --force*)",
      "Bash(git reset --hard*)",
      "Read(.env)",
      "Edit(.env)"
    ]
  }
}
""")
    print(f"Done: {len(AGENTS)} agents, {len(SKILLS)} skills, {len(RULES)} rules, {len(COMMANDS)} commands.")


if __name__ == "__main__":
    main()
