"""Remove the tiled mineral-dot lattice from terrain surface textures.

The terrain material uses world-aligned UVs with one texture tile every ~7 m.
generate_textures.shade_regolith / shade_damp_soil bake discrete pale pebbles into
BOTH base colour and height. At grazing camera angles those repeated dots read as a
regular field of raised/light specks (gallery 16 LFQA_03). A normal-only or global
FFT pass is insufficient because sparse albedo dots also contain low-frequency
energy.

This post-processor deliberately does NOT edit generate_textures.py, which another
lane may be modifying. It calls the current shader functions, then:

* detects compact positive local-contrast spikes (mineral dots);
* dilates each mask over the whole dot footprint;
* inpaints those pixels from surrounding texture with periodic diffusion;
* flattens the matching height bumps and low-passes the height field;
* writes the same *_BC.png / *_N.png filenames expected by the UE importer.

Originals are copied once to *.prespeck_bak. Python 3.12 + numpy only.
"""
from __future__ import annotations

import os
import shutil
import struct
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import generate_textures as gt  # noqa: E402

# name, fallback size, shader, normal strength, pebble-mask kind
JOBS = [
    ("T_Regolith", 1024, gt.shade_regolith, 7.2, "regolith"),
    ("T_Rock", 2048, gt.shade_rock, 8.5, None),
    ("T_Moss", 1024, gt.shade_moss, 7.0, None),
    ("T_DampSoil", 1024, gt.shade_damp_soil, 7.2, "damp"),
]

HEIGHT_PASS = 18.0
HEIGHT_FADE = 34.0
HEIGHT_MIX = 0.92


def png_size(path: str, fallback: int) -> int:
    try:
        with open(path, "rb") as f:
            head = f.read(24)
        if head[:8] == b"\x89PNG\r\n\x1a\n":
            w, h = struct.unpack(">II", head[16:24])
            if w == h and w >= 256:
                return int(w)
    except OSError:
        pass
    return fallback


def soft_lowpass(data: np.ndarray, pass_cycles: float, fade_cycles: float) -> np.ndarray:
    h, w = data.shape
    fy = np.fft.fftfreq(h)[:, None]
    fx = np.fft.fftfreq(w)[None, :]
    freq = np.sqrt(fx * fx + fy * fy) * min(h, w)
    keep = np.ones_like(freq, dtype=np.float32)
    band = (freq > pass_cycles) & (freq < fade_cycles)
    t = (freq[band] - pass_cycles) / (fade_cycles - pass_cycles)
    keep[band] = 0.5 * (1.0 + np.cos(np.pi * t))
    keep[freq >= fade_cycles] = 0.0
    return np.real(np.fft.ifft2(np.fft.fft2(data.astype(np.float32)) * keep)).astype(np.float32)


def box_mean(data: np.ndarray, radius: int) -> np.ndarray:
    """Periodic square-box mean using an integral image."""
    r = int(radius)
    padded = np.pad(data.astype(np.float64), r, mode="wrap")
    integral = np.zeros((padded.shape[0] + 1, padded.shape[1] + 1), dtype=np.float64)
    integral[1:, 1:] = np.cumsum(np.cumsum(padded, axis=0), axis=1)

    h, w = data.shape
    yy, xx = np.mgrid[0:h, 0:w]
    y0, x0 = yy, xx
    y1, x1 = yy + 2 * r + 1, xx + 2 * r + 1
    total = (
        integral[y1, x1]
        - integral[y0, x1]
        - integral[y1, x0]
        + integral[y0, x0]
    )
    return (total / float((2 * r + 1) ** 2)).astype(np.float32)


def dilate_mask(mask: np.ndarray, radius: int) -> np.ndarray:
    out = mask.copy()
    for _ in range(int(radius)):
        out = (
            out
            | np.roll(out, 1, axis=0)
            | np.roll(out, -1, axis=0)
            | np.roll(out, 1, axis=1)
            | np.roll(out, -1, axis=1)
        )
    return out


def procedural_pebble_mask(x: np.ndarray, y: np.ndarray, kind: str) -> np.ndarray:
    """Reproduce the generator's exact sparse pebble footprint without editing it.

    The colour/height shaders mix these same ``pebble`` fields into the surface, so
    masking the generated field is far more selective than thresholding noisy pixels.
    """
    if kind == "regolith":
        cells = 48
        threshold = 0.87
        falloff = 5.0
        jitter = 0.48
        seed_cell, seed_jx, seed_jy = 509, 511, 523
        cutoff = 0.04
        dilate = 2
    elif kind == "damp":
        cells = 36
        threshold = 0.74
        falloff = 4.4
        jitter = 0.45
        seed_cell, seed_jx, seed_jy = 683, 691, 701
        cutoff = 0.04
        dilate = 2
    else:
        raise ValueError(kind)

    cx = np.floor(x * cells).astype(np.int64)
    cy = np.floor(y * cells).astype(np.int64)
    cell = gt._np_hash(cx, cy, cells, cells, seed_cell)
    fx = (x * cells - cx) - 0.5
    fy = (y * cells - cy) - 0.5
    jx = (gt._np_hash(cx, cy, cells, cells, seed_jx) - 0.5) * jitter
    jy = (gt._np_hash(cx, cy, cells, cells, seed_jy) - 0.5) * jitter
    d = np.hypot(fx - jx, fy - jy)
    pebble = np.where(cell > threshold, np.clip(1.0 - d * falloff, 0.0, 1.0), 0.0)
    return dilate_mask(pebble > cutoff, dilate)


def diffuse_inpaint(values: np.ndarray, mask: np.ndarray, iterations: int = 180) -> np.ndarray:
    """Fill masked samples from their 4-neighbours while keeping known pixels."""
    out = values.astype(np.float32).copy()
    if not np.any(mask):
        return out

    for _ in range(iterations):
        if out.ndim == 3:
            avg = (
                np.roll(out, 1, axis=0)
                + np.roll(out, -1, axis=0)
                + np.roll(out, 1, axis=1)
                + np.roll(out, -1, axis=1)
            ) * 0.25
            out[mask] = avg[mask]
        else:
            avg = (
                np.roll(out, 1, axis=0)
                + np.roll(out, -1, axis=0)
                + np.roll(out, 1, axis=1)
                + np.roll(out, -1, axis=1)
            ) * 0.25
            out[mask] = avg[mask]
    return out


def clean_color(rgb: np.ndarray, mask: np.ndarray | None) -> np.ndarray:
    rgb_f = rgb.astype(np.float32)
    if mask is None:
        # For non-pebble layers, only suppress the finest sensor-like grain.
        cleaned = rgb_f.copy()
        for c in range(3):
            broad = soft_lowpass(cleaned[..., c], 70.0, 120.0)
            cleaned[..., c] = broad + (cleaned[..., c] - broad) * 0.78
        return np.clip(cleaned + 0.5, 0, 255).astype(np.uint8)

    cleaned = diffuse_inpaint(rgb_f, mask, iterations=220)

    # Re-add a very small amount of periodic grain inside repaired holes so they do
    # not become visibly smoother than their surroundings.
    rng = np.random.default_rng(9137)
    grain = rng.normal(0.0, 2.2, size=rgb_f.shape[:2]).astype(np.float32)
    cleaned[mask] += grain[mask, None]

    # Gentle fine-grain roll-off everywhere; the dot holes are already inpainted.
    for c in range(3):
        broad = soft_lowpass(cleaned[..., c], 80.0, 140.0)
        cleaned[..., c] = broad + (cleaned[..., c] - broad) * 0.82

    return np.clip(cleaned + 0.5, 0, 255).astype(np.uint8)


def clean_height(height: np.ndarray, mask: np.ndarray | None) -> np.ndarray:
    h = height.astype(np.float32)
    if mask is not None and np.any(mask):
        h = diffuse_inpaint(h, mask, iterations=160)
    low = soft_lowpass(h, HEIGHT_PASS, HEIGHT_FADE)
    return h * (1.0 - HEIGHT_MIX) + low * HEIGHT_MIX


def backup_once(path: str) -> None:
    bak = path + ".prespeck_bak"
    if os.path.exists(path) and not os.path.exists(bak):
        shutil.copy2(path, bak)


def main() -> None:
    out_dir = gt.OUT_DIR
    os.makedirs(out_dir, exist_ok=True)

    for name, fallback_size, shader, normal_strength, pebble_kind in JOBS:
        bc_path = os.path.join(out_dir, name + "_BC.png")
        n_path = os.path.join(out_dir, name + "_N.png")
        size = png_size(bc_path, fallback_size)

        backup_once(bc_path)
        backup_once(n_path)

        ys = np.arange(size, dtype=np.float32) / size
        xs = np.arange(size, dtype=np.float32) / size
        x, y = np.meshgrid(xs, ys)
        px, py = np.meshgrid(np.arange(size, dtype=np.int64),
                             np.arange(size, dtype=np.int64))

        rgb, height = shader(x, y, px, py)
        mask = procedural_pebble_mask(x, y, pebble_kind) if pebble_kind else None
        bc = clean_color(rgb, mask)
        h_smooth = clean_height(height, mask)
        normal = gt.normal_from_heights_np(h_smooth, normal_strength)

        gt.write_png_array(bc_path, bc)
        gt.write_png_array(n_path, normal)

        coverage = 0.0 if mask is None else float(np.count_nonzero(mask)) / mask.size * 100.0
        print(f"{name}: {size}px BC+N cleaned; pebble mask coverage={coverage:.3f}%")


if __name__ == "__main__":
    main()
