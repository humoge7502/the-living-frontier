"""Refine T_Regolith_N to remove the tiled 'dot grid' seen in close terrain shots.

The terrain material (make_landing_basin.py M_Terrain) samples this normal TWICE at
world-UV scale 0.004 and a 0.37x detail scale, blended 0.5. The original height bakes
discrete Voronoi pebbles + sharp crevices; under that double tiling the repeated pebble
features read as a regular field of raised dots. The albedo already carries pebble COLOUR,
so the normal does not need sharp pebble relief.

This regenerates ONLY T_Regolith_N.png from the same procedural height field:
  * soft ideal low-pass keeps broad dunes (~5-6 cycles) + wind ripples (~12 cycles),
    removes crevice octaves (24+) and the 48-cell pebble field,
  * blends a little original back for micro grain,
  * lowers normal strength 14 -> 7.
T_Regolith_BC.png is untouched. The original is backed up once.

Run: C:/Users/shubh/AppData/Local/Programs/Python/Python312/python.exe Art/Source/refine_regolith_normal.py
"""
import os
import shutil
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import generate_textures as gt  # noqa: E402

SIZE = 1024
PASS_CYCLES = 15.0     # keep dunes + 12-cycle wind ripples
FADE_CYCLES = 24.0     # fully remove pebbles (48) and fine crevice octaves (24+)
LOWPASS_MIX = 0.90
NORMAL_STRENGTH = 7.0


def soft_lowpass(height: np.ndarray) -> np.ndarray:
    h, w = height.shape
    fy = np.fft.fftfreq(h)[:, None]
    fx = np.fft.fftfreq(w)[None, :]
    freq = np.sqrt(fx * fx + fy * fy) * min(h, w)  # cycles across the tile
    keep = np.ones_like(freq, dtype=np.float32)
    band = (freq > PASS_CYCLES) & (freq < FADE_CYCLES)
    t = (freq[band] - PASS_CYCLES) / (FADE_CYCLES - PASS_CYCLES)
    keep[band] = 0.5 * (1.0 + np.cos(np.pi * t))  # smooth 1 -> 0
    keep[freq >= FADE_CYCLES] = 0.0
    spectrum = np.fft.fft2(height)
    return np.real(np.fft.ifft2(spectrum * keep)).astype(np.float32)


def main():
    out_n = os.path.join(gt.OUT_DIR, "T_Regolith_N.png")
    backup = os.path.join(gt.OUT_DIR, "T_Regolith_N.png.dotgrid_bak")
    if os.path.exists(out_n) and not os.path.exists(backup):
        shutil.copy2(out_n, backup)
        print("backup ->", backup)

    ys = np.arange(SIZE, dtype=np.float32) / SIZE
    xs = np.arange(SIZE, dtype=np.float32) / SIZE
    x, y = np.meshgrid(xs, ys)
    px, py = np.meshgrid(np.arange(SIZE, dtype=np.int64), np.arange(SIZE, dtype=np.int64))

    _rgb, height = gt.shade_regolith(x, y, px, py)
    height = height.astype(np.float32)
    low = soft_lowpass(height)
    refined = height * (1.0 - LOWPASS_MIX) + low * LOWPASS_MIX

    n_arr = gt.normal_from_heights_np(refined, NORMAL_STRENGTH)
    gt.write_png_array(out_n, n_arr)
    print(f"rewrote {out_n} ({SIZE}px, strength {NORMAL_STRENGTH}, pass<{PASS_CYCLES}, fade<{FADE_CYCLES})")


if __name__ == "__main__":
    main()
