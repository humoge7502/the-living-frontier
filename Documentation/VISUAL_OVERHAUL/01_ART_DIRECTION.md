# Art Direction Bible — THE LIVING FRONTIER

**Version:** 1.0 (2026-12-31, visual-transformation W1)
**Owner lane:** Art Direction / Rendering. This is the single visual target for the
whole overhaul so parallel agents and imported assets converge on one look instead
of becoming a marketplace collage.

---

## 1. One-line identity

> **A lived-in survey frontier on a living, mineral-rich alien basin — grounded
> sci-fi realism with restrained bioluminescent wonder.**

The player is a survey pilot on a frontier world that is simultaneously:

- **alive** — dense, ecologically coherent alien vegetation, moisture-driven biomes;
- **ancient** — half-buried basalt-and-gold ruins older than the colony;
- **valuable** — ferrite and resonant crystal geology that glows only where special;
- **frontier industry** — practical white/grey survey gear, kiosks, beacons, habitats.

The mood is **wonder through realism**, not cartoon fantasy and not a neon rave.

### What we take from the four reference images (and what we do not copy)

| Reference | Take | Do not copy |
|---|---|---|
| Dense alien jungle stream (Avatar-like) | Layered density, giant rooted trunks, fern/broadleaf variety, clear water with reflections, green atmospheric depth, scale via a small figure | A pure rainforest palette/biome — our basin mixes dry regolith flats, mossy hollows and mineral ridges |
| Misty snow mountains (Horizon/Jedi-like) | Layered ridge silhouettes, cloud-sea valleys, aerial perspective, enormous scale | Snow everywhere — reserve pale caps for the highest distant peaks; the basin itself is ochre/teal |
| Dark ruined badlands at dusk | Basalt spires, weathered gold ancient architecture, valley fog, dramatic dusk sky, environmental storytelling | A dead/barren world — ours is lush in the hollows and mineral-rich, not lifeless |
| Orange-hazed crystal concept | A **signature giant crystal spire landmark**, warm dust haze vs cool emissive crystal, armored surveyors/vehicles for scale | Making every small node a blinding neon beam — ordinary ferrite clusters stay geological and subtle |

---

## 2. Visual pillars (every asset/lighting decision is judged against these)

1. **Physical plausibility first.** Real-scale proportions, PBR response, contact
   shadows, weight, erosion, wear. If it looks like a toy, it fails.
2. **Ecology over scatter.** Placement follows elevation, slope, moisture and
   region — clusters, clearings, tree lines and transitions, never uniform random.
3. **Restrained wonder.** Bioluminescence and crystal emission are accents and
   landmarks, not the default material of every prop.
4. **Frontier vs ancient.** Clean practical colony tech against weathered,
   monumental alien ruins; the contrast tells the story.
5. **Readability and performance.** Beauty must keep the player, resources and
   threats readable at gameplay camera distance and hold the frame budget.

---

## 3. Color system (art-director tokens)

### Environment palette

| Role | Hex range | Notes |
|---|---|---|
| Dry regolith base | `#8A6A45` / `#6E5236`, highlight `#B08D5F` | Ochre-brown, not flat orange; macro variation |
| Damp / organic soil | `#4A3826` | Low hollows, under canopy |
| Moss / ground cover | `#4C6B3A`, `#5F7D43`, deep `#2F4527` | Moisture zones |
| Foliage green | `#3F7A3A` → `#6FAE4E` | Main canopy |
| Alien foliage accent | teal `#2F8F7A`, rust-frond `#B4553F` | **Sparingly** — one or two families per region |
| Rock / basalt / strata | `#5B5148`, rust `#7A5A44`, dark `#3E3833` | Layered sediment + fracture |
| Ferrite crystal violet | body `#9B6BFF`, core `#C9A7FF` | Emissive low on small nodes |
| Ferrite crystal cyan | `#57E6FF` | Resonant/rare variant |
| Rare warm crystal | `#FFB35C` | Landmark/event only |
| Day sky | zenith `#6FA8D8` → horizon warm haze `#D8C3A5` | Alien warmth near horizon |
| Golden hour | key `#FFD9A0`, haze `#F2A65A`, shadow `#5A4A6A` | Long warm rim + cool shadows |
| Sunset | `#F2A65A` / `#C65D3B` / upper `#3A2B4A` | Cinematic hero shots |
| Night | sky `#0B1026` → `#1B2A4A`; ambient teal `#27405A` | Never uniformly bright; pools of crystal/bioluminescent light |
| Valley fog | day dust `#CDB79A`; morning/mist `#AEBFC4`; night `#141A2E` | Drives aerial perspective |

### UI palette (HUD restyle target, W5)

| Token | Value |
|---|---|
| Panel surface | `#0E1418` at ~80% alpha, subtle vertical gradient |
| Panel stroke | `#2F6F7A` / ferrite cyan `#57E6FF` at low alpha |
| Primary text | `#E8F1F2` |
| Muted text | `#9FB6BA` |
| Accent / ferrite | `#B78BFF` |
| Info cyan | `#57E6FF` |
| Warning | `#FFB35C` |
| Danger / health | `#FF6B5E` |
| Success / stamina | `#7FE0A8` |

---

## 4. Terrain material specification

Replace the single stretched brown map with a **world-aligned, height/slope/noise
blended stack** (built in the material graph; the generator supplies a richer
heightfield and, if useful, a per-vertex moisture/region mask).

Layers (bottom → top), each with Albedo + Normal + Roughness and detail maps:

1. **Regolith base** — large-scale macro color variation + tiling detail normal;
   breaks the "one texture stretched" look.
2. **Dry dust / fine sand** — flats and paths (low slope, low noise).
3. **Gravel / small stones** — mid slopes and scatter zones.
4. **Exposed basalt / strata** — steep slopes and ridges (slope blend), with
   horizontal banding to read as geology.
5. **Moss / organic mat** — low, damp hollows and under canopies (moisture mask).
6. **Ferrite-stained mineral ground** — around crystal fields (subtle violet/cyan
   tint in albedo + slight roughness change, not glowing paint).
7. **Wet mud / shore** — around the future water body.

Requirements:

- **No visible tiling or UV seams**: use world-aligned texturing, a large macro
  variation layer, per-layer detail scale, and (optionally) runtime virtual
  texturing / a landscape-style splat map on the static mesh via vertex colors.
- Detail normals close to camera; macro normals/color for distance.
- Roughness variation: dusty areas high roughness (~0.95), mineral/crystal-adjacent
  compacted ground lower (~0.5–0.7), wet shore ~0.2.
- The playable center stays **flat and clear** for gameplay; relief rises toward
  the rim and in designated ridges/canyons.

---

## 5. Ecology and vegetation

### Biome regions (driven by elevation + slope + moisture noise, not uniform random)

- **Landing Flats (center, r ≈ 0–250 m):** packed dry regolith, sparse grass and
  small stones; maximum gameplay readability around workbench/kiosks/spawn.
- **Mossy Hollows / Green Vein:** low areas and the future watercourse; dense
  ferns, broadleaf plants, moss, root systems and the largest canopy trees.
- **Ferrite Fields:** crystal clusters on mineral-stained gravel, fewer trees,
  hardy alien shrubs.
- **Rust Ridges (outer basin slopes):** exposed rock, boulders, strata, sparse
  wind-shaped trees and dry grasses.
- **The Rim → distant ranges:** layered mountain silhouettes with atmospheric
  perspective and cloud-filled valleys (separate low-cost ridge meshes / cards).
- **Ancient sites:** distinct basalt-and-gold clearings (ruins) with controlled
  vegetation reclaiming them.

### Vegetation families (build several species, not one repeated tree)

- **Canopy giants (2–3 species):** broad "verdant crown" umbrella; tall
  frond/palm-fern; twisted moss-root giant. Trunk, branches and canopy as separate
  material slots; organic silhouettes; roots meeting the ground.
- **Mid layer:** small trees, woody shrubs, large ferns, rosette plants, climbing
  vines on ruins/trunks.
- **Ground layer:** grass tufts, moss patches, leaf litter, pebbles — via HISM and
  (where suitable) engine Foliage/Instanced Foliage.
- **Accent flora:** bioluminescent fronds / mushroom-like growths / crystal-flowers
  that read at night; emissive budget tightly limited.

### Distribution rules

- Cluster via noise + moisture/elevation/slope masks; create clearings, tree lines,
  transitions and density gradients.
- Keep interaction/resource/spawn radii clear (the generator already enforces
  gameplay positions — preserve those guarantees).
- Per-instance scale, yaw, tilt and color tint variation; avoid identical stamps.
- Material **wind** (WPO) for canopy/fronds/grass; stronger motion in storms.
- HISM/instancing + LOD + distance culling; Nanite only where it actually helps
  (hero rocks/trees), not blindly on thousands of grass cards.

---

## 6. Rocks and crystals

- **Rocks:** a family of meshes (small stones → boulders → layered outcrops → cliff
  modules) with weathered, fractured forms; layered rock material with normal
  detail, roughness variation and moss on upward faces in wet biomes.
- **Crystals:** redesign as **geological formations**, not toys:
  - matrix rock + multiple crystal sizes/shards with natural fracture;
  - internal gradient, fresnel rim, subtle refraction/translucency where cheap;
  - sparse emissive veins and a soft local light only on large clusters;
  - distinct identities: **violet ferrite**, **cyan resonant**, rare **warm**;
  - **one hero landmark**: a massive tilted crystal spire (the orange-concept
    reference) visible across the basin, with a dust/light shaft and a discovery
    site at its base. Small nodes do not get hero treatment.

---

## 7. Sky, lighting, atmosphere, weather

- Use **Sky Atmosphere + Directional Light (atmosphere sun) + Sky Light +
  Volumetric Cloud + Exponential Height Fog (volumetric)**.
- Keep the existing `ALFDayCycle` as the time authority (it now has sun/moon); the
  art-direction layer adds grading and capture, not a competing cycle.
- **Day:** warm key, cool sky fill, Lumen GI/reflections where supported, soft
  contact/AO, readable shadows.
- **Golden hour / sunset:** long warm shadows, orange rim, hazy aerial
  perspective, cloud color.
- **Night:** cool dim moon key + low sky ambient; darkness is real — visibility
  comes from crystal/bioluminescent pools, stars and the player's tools, not a
  globally bright night.
- **Weather (W3):** clear → cloudy → wind/dust → rain; environment responds
  (wind WPO, particle dust/rain, wetness/roughness on materials, fog, water
  ripples). Niagara for particles; weather should affect ecology/gameplay where
  practical.
- Avoid: excessive bloom, overexposure, muddy shadows, flat front light, uniform
  fog that erases depth.

---

## 8. Water

Place a shallow **stream + pool chain through the Mossy Hollow** (the existing
`T_Water_N` is a start): teal-green transparent water, normal-map ripples,
shoreline opacity/foam blend, planar/screen-space reflections within budget,
depth-based color, and a bed of wet stones. Waterfalls only where relief supports
them (W3 terrain work). No flat blue planes.

---

## 9. Environmental storytelling and landmarks

- Evolve the nine existing discovery sites into **visible places**, not just logic
  actors: Sunken Spire (half-buried ribbed column), Choir Ruins (broken basalt ring
  with weathered gold inlays), Obsidian Arch, First-Lander Wreck (non-human
  survey craft), Glass Tide (fused glass sheet), Quiet Monolith, Crystal Field
  (hero spire), etc.
- Add a small number of **silhouette landmarks** (arch, spire, mesa, antenna) that
  give navigation and vista composition.
- Scatter frontier story props sparingly: abandoned survey gear, crates, path
  markers, old camp — consistent with the existing kiosk/habitat/beam tech.

---

## 10. Camera and composition

- Third-person camera should ground the explorer in the world: tune
  distance/height/FOV (~75–80) so props and terrain read at real scale; avoid the
  high orthographic "diorama" look in normal play.
- Compose vistas in layers: foreground framing (roots/rocks/fronds), midground
  gameplay basin, background ridges/atmosphere.
- The `LFART` camera set is the composition test; add hero angles for the spire,
  ruins, water and sunset.

---

## 11. HUD / UI direction (W5; preserve the existing information architecture)

- **Style:** premium survey-instrument aesthetic — deep teal-black translucent
  panels, 1 px cyan/teal strokes, rounded 8–12 px corners, subtle inner glow,
  letter-spaced uppercase section labels, thin line icons, restrained motion
  (fade/slide 120–180 ms; respect reduced motion).
- Keep every current readout and key binding; restyle surfaces, typography scale,
  color hierarchy, spacing and notifications rather than redesigning the data.
- HUD must stay unobtrusive: collapse/de-emphasize non-critical panels, keep the
  world visible, maintain the 1.0x/1.3x accessibility scale and keyboard+controller.
- Gameplay grade is clean; the stronger grain/vignette/contrast grade is reserved
  for cinematic capture/cutscenes.

---

## 12. Performance and scalability targets (RTX 5050 8 GB, AC power)

| Preset | Target (1080p unless noted) | Key settings |
|---|---|---|
| Low | 60+ fps, no GI cost | Lumen off (SSGI/off), VSM off (cascaded shadows), no volumetric cloud/fog extras, foliage density 0.5, no grain |
| Medium | 60 fps | Lumen GI low / reflections off, VSM on low, volumetric fog, foliage 0.75, TSR balanced |
| High | 60 fps target | Lumen GI+reflections, VSM, volumetric cloud/fog, foliage 1.0, TSR quality |
| Epic | 40–60 fps / cinematic | Lumen high, VSM high, dense foliage, hero Nanite, film grade; TSR/DLSS-class upscaling as available |

Budgets: gameplay frame ≤ 16.6 ms (GPU ≤ ~14 ms); VRAM < ~7.2 GB; draw calls
reduced via HISM; texture pool sized for 8 GB; foliage/effects density driven by
scalability. **All numbers must be measured** (stat unit/insights + the LFART
harness + nvidia-smi) and reported on AC power — never assumed.

---

## 13. Acceptance mapping (mission §21)

Each criterion is only "done" when an LFART/LFQA frame from the **real running
game** shows it and the gameplay/authority gates stay green. The gallery in
`gallery/` is the scoreboard; this document is the target.
