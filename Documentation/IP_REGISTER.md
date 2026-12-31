# IP REGISTER — THE LIVING FRONTIER (working title)

Status: internal register for diligence preparation, not legal advice. Every entry is what the
repository shows on 2026-12-31; items marked **OPEN** need owner action or qualified counsel.
Companion files: `ASSET_LICENCES.md` (per-asset rows), `SECURITY.md`, `DECISIONS/ADR-0001..0003`.

## 1. Ownership

| Item | State | Evidence / gap |
|---|---|---|
| Project name | "THE LIVING FRONTIER" — working title | **OPEN**: trademark search / clearance not done (KI-006); no filings; no domain registered |
| Source code (C++, 107 files, ~26.5k lines), backend (`Backend/nakama/index.js`, ~2.5k lines), tests, tools | Original work authored for this project | Full git history in `C:\Users\shubh\game` (branch `feat/phase0-foundation`); remote `github.com/humoge7502/the-living-frontier` exists, branch not yet pushed |
| Game lore, names, creature/character/faction identities, mission text | Original work | `Documentation/WORLD_LORE.md`, `CHARACTER_BIBLE.md`, `CREATURE_BIBLE.md`, `LFMissionComponent.cpp`, `LFDiscoverySite.cpp` |
| Art assets (terrain, textures, meshes, materials) | Original — procedurally generated in-repo | `Art/Source/generate_textures.py`, `generate_assets.py`, `import_assets.py`, `Tools/world-generator/make_landing_basin.py`; no downloaded assets (see §3) |
| Audio (13 sounds/music/ambience) | Original — synthesized in-repo | `Art/Source/generate_audio.py` → `import_audio.py` → `/Game/Audio/*` |
| Documentation (docs set + 330+ audit reports) | Original | `Documentation/`, `Documentation/AUDITS/` |
| Corporate entity | **None exists** | **OPEN**: no company, no incorporation documents, no founder agreement |
| Contributor / employment / contractor agreements | **None** | **OPEN**: no agreements signed with anyone; git authorship is the only record |
| Contributor licence / assignment (inbound) | **None** | **OPEN**: if outside contributors are added, a CLA/assignment is needed |
| Trademark filings / domain names | **None** | **OPEN** |
| Privacy policy / EULA / terms of service | **None** | **OPEN** (no public build, no accounts for the public yet) |

## 2. AI-assisted asset register (honest disclosure)

| Area | How it was produced | Notes |
|---|---|---|
| Code, tests, tools, build scripts | Written by AI coding agents (Claude Code, Hermes/DeepSeek models) under the owner's direction in this repo | Human-directed, git-tracked; the owner is the only account holder on the machine and remote |
| Documentation, lore, mission copy | Same: drafted by AI agents under owner direction | Reviewed/edited in-repo |
| Art meshes / terrain / textures | Deterministic in-repo scripts (`generate_assets.py` with Blender 5.3.1 headless; stdlib Python texture generator, fixed seeds) | Not scraped or model-generated images; regenerate from source at any time |
| Audio | Deterministic stdlib Python synth (`generate_audio.py`) | Original waveforms, no samples |
| Unreal editor automation | In-repo Python scripts run through `UnrealEditor-Cmd.exe` | Rebuilds content deterministically |

**OPEN**: whether AI-tool terms affect copyrightability of AI-assisted code/text is a jurisdiction
question for counsel before a sale. No third-party generative-image/music services were used.

## 3. Third-party components (not owned, not copied into source)

Every item is used as a tool or runtime dependency — no third-party art, music, font, code or
lore is vendored into the repository. Verify exact licence terms at the stated version before
distribution (noted for counsel).

| Component | Version | Use | Licence (verify) | In build? |
|---|---|---|---|---|
| Unreal Engine | 5.7.4 (Epic Launcher install) | Engine; Game target packaged | Epic Games EULA | Yes (engine binaries in package) |
| Blender | 5.3.1 | Offline mesh generation tool | GPL-3.0 (tool only; no Blender code distributed) | No |
| Docker images: `heroiclabs/nakama` / `postgres` / `redis` | 3.24.0 / 16-alpine / 7-alpine | Local backend stack (dev); Nakama + Postgres expected in any deployment | Nakama: Apache-2.0 (check); PostgreSQL Licence; Redis tag-dependent (check) | Server-side only, via Docker |
| Node.js | 22+ | Backend test suites (`Tests/**.mjs`, built-in `fetch`, no npm packages) | MIT | No |
| Python | stdlib only | Art/texture/audio generators, world generator | PSF Licence | No |
| Engine content `/Engine/BasicShapes/*` | UE 5.7.4 | Fallback meshes | Covered by UE EULA | In engine content |

No npm/pip dependencies are declared by the project (`package.json` absent; tests import only
Node built-ins). Third-party plugins from the Claude Code environment (Context7, Playwright MCP,
unreal-engine-skills plugin) are development tooling only and are not part of the game.

## 4. Chain of title — what a buyer's counsel would still ask for

1. Corporate entity and founder/shareholder records (none yet).
2. Signed IP assignment from every human contributor (only the owner has contributed to date).
3. AI-tool terms review (see §2).
4. Trademark clearance for the title and key names, domain acquisition (KI-006).
5. Third-party licence verification at shipped versions (see §3) — UE EULA compliance for a
   packaged build is the main one; no middleware or marketplace assets are present.
6. Open-source dependency register — empty at the source level; Docker images are the only
   third-party runtime software (server side).

## 5. Provenance trail

- Every `.uasset` under `Game/Content/Art/` is regenerated by the scripts in `Art/Source/` and
  `Tools/world-generator/`; the git history shows each import/cook run in `CHANGELOG.md` and
  `Documentation/AUDITS/`.
- Synthesized audio, textures, meshes and the `LandingBasin` map have no upstream source beyond
  this repository, so there are no upstream licence terms to honour.
