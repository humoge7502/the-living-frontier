"""De-grid the tiled surface NORMAL maps for the 4-layer terrain material.

The material samples each layer normal at dense world-UV scale; the original generators
bake sharp Voronoi pebbles / cracks / clumps whose repetition reads as a regular field of
raised dots in close terrain shots (visual QC gallery/11 LFQA_03). Regolith was refined by
refine_regolith_normal.py; this applies the same periodic low-pass to Rock / Moss /
DampSoil. Albedo (_BC) is untouched. Originals are backed up once.

Python 3.12 + numpy only (the generator has its own PNG writer).
"""
import os
import shutil
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import generate_textures as gt  # noqa: E402

# name, size, shade_fn, original normal strength (from main())
JOBS = [
    ("T_Rock", 1024, gt.shade_rock, 17.0),
    ("T_Moss", 768, gt.shade_moss, 13.0),
    ("T_DampSoil", 768, gt.shade_damp_soil, 14.0),
]

PASS_CYCLES = 15.0
FADE_CYCLES = 24.0
LOWPASS_MIX = 0.90
STRENGTH_SCALE = 0.55


def soft_lowpass(height: np.ndarray) -> np.ndarray:
    h, w = height.shape
    fy = np.fft.fftfreq(h)[:, None]
    fx = np.fft.fftfreq(w)[None, :]
    freq = np.sqrt(fx * fx + fy * fy) * min(h, w)
    keep = np.ones_like(freq, dtype=np.float32)
    band = (freq > PASS_CYCLES) & (freq < FADE_CYCLES)
    t = (freq[band] - PASS_CYCLES) / (FADE_CYCLES - PASS_CYCLES)
    keep[band] = 0.5 * (1.0 + np.cos(np.pi * t))
    keep[freq >= FADE_CYCLES] = 0.0
    return np.real(np.fft.ifft2(np.fft.fft2(height) * keep)).astype(np.float32)


def main():
    for name, size, shade_fn, orig_strength in JOBS:
        out_n = os.path.join(gt.OUT_DIR, name + "_N.png")
        backup = os.path.join(gt.OUT_DIR, name + "_N.png.dotgrid_bak")
        if os.path.exists(out_n) and not os.path.exists(backup):
            shutil.copy2(out_n, backup)
        ys = np.arange(size, dtype=np.float32) / size
        xs = np.arange(size, dtype=np.float32) / size
        x, y = np.meshgrid(xs, ys)
        px, py = np.meshgrid(np.arange(size, dtype=np.int64),
                             np.arange(size, dtype=np.int64))
        _rgb, height = shade_fn(x, y, px, py)
        height = height.astype(np.float32)
        low = soft_lowpass(height)
        refined = height * (1.0 - LOWPASS_MIX) + low * LOWPASS_MIX
        strength = max(4.0, orig_strength * STRENGTH_SCALE)
        n_arr = gt.normal_from_heights_np(refined, strength)
        gt.write_png_array(out_n, n_arr)
        print(f"refined {name}_N {size}px strength {strength:.1f}")


if __name__ == "__main__":
    main()
