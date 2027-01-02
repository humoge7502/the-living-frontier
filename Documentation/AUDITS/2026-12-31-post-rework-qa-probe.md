# Post-rework QA probe — 2026-12-31 23:52 cook

After the concurrent lane's terrain/material rework and its fresh cook (cooked tree wiped and
recooked 23:52 IST, source map 22:19 IST), the `-lfvisualqa` capture was re-run on the fresh
content (00:04 IST, exe `LivingFrontier.exe` 1280x720, 20 shots).

## Run health

- `LFBlockoutGenerator: landing basin spawned (seed 1337) + ecological HISM scenery + workbench + creatures; 12 discovery sites.`
- `LFDayCycle active (sun=yes fog=yes sky=yes stars=yes rain=yes)`
- `rain shower starting` → `ending` (16 s) inside the capture window.
- `LF_PERF rendered capture: frames=8267 avg=8.48ms p50=8.02 p95=12.53 max=215.76 avgFps=117.9 | scal=-1 | drawCallsMax=328 primsMax=765717 | texMem=289.0MB | procMemUsed=1699MB peak=1699MB`

## Pixel probes (stdlib png_stats.py; 20 screenshots present)

| Shot | green-dominant | top band RGB | mid band RGB | bottom band RGB |
| --- | --- | --- | --- | --- |
| LFQA_01_spawn_ground | **51.9 %** | [185,194,202] | [96,97,71] | [82,96,56] |
| LFQA_02_basin_wide | **53.4 %** | [172,170,167] | [109,115,82] | [90,110,70] |
| LFQA_04_scenery_line | 3.0 % | [183,186,188] | [113,101,78] | [106,78,47] |
| LFQA_05_from_range | 14.5 % | — | — | — |

## Reading

- The grey / 0 %-green state from the 22:04 QA (stale cook, pre-rework vertex colours) is
  **resolved**: the fresh cook restores green foliage and brown regolith (LFQA_04 bottom
  [106,78,47]).
- Green coverage on the spawn and wide shots is now **>50 %**, well above the earlier tuned
  10-15 % level — the new grass HISM layer plus the 4-layer terrain moss channel likely
  overshoot into "green lawn" territory. Worth a visual check / density trim.
- Sky top bands are much brighter than earlier ([185,194,202] vs [134,153,173]) — pale/hazy
  daylight; check whether that is intended haze or fog/cloud settings after the rework.
- Performance is back to normal: 117.9 FPS avg, p95 12.5 ms, 328 draw calls, 765,717
  primitives, 289 MB texture memory.

## Medium preset A/B on the fresh cook (`-lfscal=1`)

The 23:29 run (stale pre-rework cook, before the 23:52 recook) had shown 31.4 FPS / 10,033
prims at scal=1. Re-measured on the fresh cook:

- `LFVisualCapture: scalability forced to 1`
- `LF_PERF: frames=10972 avg=6.39ms p50=5.81 p95=9.39 max=265.71 avgFps=156.6 | scal=1 | drawCallsMax=231 primsMax=387217 | texMem=180.9MB | procMemUsed=1649MB`

So Medium works as intended: 156.6 FPS, ~387k prims (foliage/grass culling halves the
epic-level 766k), 181 MB textures. The 31 FPS figure was a stale-cook artefact, not the
preset.

Epic re-check (`-lfscal=3`, same fresh cook, restores the canonical QA set):
`LF_PERF: frames=9070 avg=7.73ms p50=7.29 p95=10.71 max=210.47 avgFps=129.4 | scal=3 | drawCallsMax=299 primsMax=755085 | texMem=289.3MB | procMemUsed=1684MB`

Note: `-lfscal=N` persists in `GameUserSettings` — after a sweep run `-lfscal=3` to leave the
default at the full-quality preset.

