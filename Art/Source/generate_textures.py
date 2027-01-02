"""Generate THE LIVING FRONTIER's original tiling surface textures.

Run with Python 3:
    python Art/Source/generate_textures.py

Output (Art/Source/textures):
    T_Regolith_BC.png / T_Regolith_N.png   warm alien ochre regolith & pebbles (1024)
    T_Rock_BC.png     / T_Rock_N.png       stratified volcanic basalt & cliff rock (1024)
    T_Moss_BC.png     / T_Moss_N.png       lush alien emerald-teal moss cushions (768)
    T_DampSoil_BC.png / T_DampSoil_N.png   damp mineral shoreline & hollow soil (768)
    T_Bark_BC.png     / T_Bark_N.png       deeply furrowed alien tree bark (512)
    T_Leaf_CL.png                          color-bled alien leaf cluster RGBA (512)
    T_Frond_CL.png                         color-bled alien fern frond RGBA (512)
    T_Grass_CL.png                         color-bled alien grass tuft RGBA (512)
    T_Crystal_BC.png  / T_Crystal_N.png    vertical hexagonal crystal striations (512)
    T_Water_N.png                          multi-train water ripple normal map (512)
    T_Dust.png                             soft subtle dust mote RGBA (128)
    T_Stars.png                            2048x1024 pinpoint night sky & nebula
    _preview.png                           contact sheet for quick visual review

Every pixel is synthesised procedurally from periodic domain-warped noise and analytic
rasterisation - no third-party images, no licence obligations, reproducible byte-for-byte.
"""

import math
import os
import random
import struct
import zlib

import numpy as np

OUT_DIR = os.environ.get("LF_TEX_OUT") or os.path.join(
    os.path.dirname(os.path.abspath(__file__)), "textures"
)


# --------------------------------------------------------------------------- vectorized noise

def _np_hash(ix, iy, px, py, seed):
    ix = np.mod(ix, px).astype(np.uint64)
    iy = np.mod(iy, py).astype(np.uint64)
    n = (ix * np.uint64(374761393) + iy * np.uint64(668265263) + np.uint64(seed * 982451653)) & np.uint64(0xFFFFFFFF)
    n = ((n ^ (n >> np.uint64(13))) * np.uint64(1274126177)) & np.uint64(0xFFFFFFFF)
    return ((n ^ (n >> np.uint64(16))) & np.uint64(0xFFFF)).astype(np.float32) / 65535.0


def _vnoise(x, y, px, py, seed):
    gx = x * px
    gy = y * py
    ix = np.floor(gx).astype(np.int64)
    iy = np.floor(gy).astype(np.int64)
    fx = gx - ix
    fy = gy - iy
    u = fx * fx * (3.0 - 2.0 * fx)
    v = fy * fy * (3.0 - 2.0 * fy)
    a = _np_hash(ix, iy, px, py, seed)
    b = _np_hash(ix + 1, iy, px, py, seed)
    c = _np_hash(ix, iy + 1, px, py, seed)
    d = _np_hash(ix + 1, iy + 1, px, py, seed)
    return (a * (1.0 - u) + b * u) * (1.0 - v) + (c * (1.0 - u) + d * u) * v


def fbm(x, y, seed, base=(4, 4), octaves=((1, 0.34), (2, 0.26), (4, 0.20), (8, 0.13), (16, 0.07))):
    total = np.zeros_like(x, dtype=np.float32)
    norm = 0.0
    for freq, amp in octaves:
        total += amp * _vnoise(x, y, base[0] * freq, base[1] * freq, seed + freq * 13)
        norm += amp
    return total / norm


def warped(x, y, seed, base=(6, 6), warp=0.04, octaves=((1, 0.34), (2, 0.26), (4, 0.20), (8, 0.13), (16, 0.07))):
    wx = _vnoise(x, y, 6, 6, seed + 31) - 0.5
    wy = _vnoise(x + 0.5, y + 0.25, 6, 6, seed + 47) - 0.5
    return fbm(x + warp * wx, y + warp * wy, seed, base=base, octaves=octaves)


def ridged(x, y, seed, base=(5, 5), octaves=((1, 0.50), (2, 0.30), (4, 0.20))):
    total = np.zeros_like(x, dtype=np.float32)
    norm = 0.0
    for freq, amp in octaves:
        n = _vnoise(x, y, base[0] * freq, base[1] * freq, seed + freq * 17)
        r = 1.0 - np.abs(2.0 * n - 1.0)
        total += amp * r * r
        norm += amp
    return total / norm


def _smooth(t):
    t = np.clip(t, 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def _mix_rgb(a, b, t):
    t = np.clip(t, 0.0, 1.0)[..., None]
    return a * (1.0 - t) + b * t


def _clamp8_scalar(v):
    return 0 if v < 0 else 255 if v > 255 else int(v + 0.5)


def _lerp_scalar(a, b, t):
    return a + (b - a) * t


def _mix3_scalar(a, b, t):
    return (_lerp_scalar(a[0], b[0], t), _lerp_scalar(a[1], b[1], t), _lerp_scalar(a[2], b[2], t))


def write_png_array(path, arr):
    """Write HxWx3 or HxWx4 uint8 numpy array to PNG."""
    h, w, c = arr.shape
    color_type = 6 if c == 4 else 2
    # Prepend filter byte 0 to each scanline.
    raw = np.concatenate([np.zeros((h, 1), dtype=np.uint8), arr.reshape(h, w * c)], axis=1).tobytes()

    def chunk(tag, data):
        body = tag + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, color_type, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(raw, 6)))
        f.write(chunk(b"IEND", b""))


def normal_from_heights_np(heights, strength):
    """Tangent-space normal map (DirectX/UE green) from periodic 2D float32 height field."""
    dx = (np.roll(heights, -1, axis=1) - np.roll(heights, 1, axis=1)) * strength
    dy = (np.roll(heights, -1, axis=0) - np.roll(heights, 1, axis=0)) * strength
    nx = -dx
    ny = dy
    nz = np.ones_like(heights, dtype=np.float32)
    inv = 1.0 / np.sqrt(nx * nx + ny * ny + nz * nz)
    rgb = np.stack([(nx * inv * 0.5 + 0.5) * 255.0,
                    (ny * inv * 0.5 + 0.5) * 255.0,
                    (nz * inv * 0.5 + 0.5) * 255.0], axis=-1)
    return np.clip(rgb + 0.5, 0, 255).astype(np.uint8)


def _box_blur_periodic(a, radius):
    """Separable periodic box blur (numpy roll) for height/AO/roughness derivation."""
    out = a.astype(np.float32)
    n = 2 * radius + 1
    for axis in (0, 1):
        acc = np.zeros_like(out)
        for d in range(-radius, radius + 1):
            acc += np.roll(out, d, axis=axis)
        out = acc / float(n)
    return out


def _unit(a, lo_pct=2.0, hi_pct=98.0):
    """Percentile-stretch a float array onto 0..1 so rare outliers do not flatten the signal."""
    lo = float(np.percentile(a, lo_pct))
    hi = float(np.percentile(a, hi_pct))
    return np.clip((a - lo) / max(hi - lo, 1e-6), 0.0, 1.0)


def derive_mask_channels(height, rough_base=0.5, metalness=None):
    """Derive an ORM-style packed mask from the texture height field.

    R = ambient occlusion (1.0 on ridges -> ~0.38 in crevices)
    G = roughness (0..1 spread; materials map it as a centred 0.72..1.28 multiplier)
    B = height    (normalised 0..1, used for height-based terrain layer blending)
        OR, when `metalness` (float array 0..1) is supplied, B = authored metalness.
        Terrain layers (Regolith/Rock/Moss/DampSoil) keep height in B;
        non-terrain PBR sets (Metal/Suit/Chitin/Crystal/Bark) pack authored metalness in B.

    The cavity/micro signals are percentile-stretched before use. Earlier revisions
    scaled the raw (height - blurred height) difference by a fixed gain, which left
    both AO and roughness compressed into a ~0.02-wide band around their constant:
    the mask carried no usable per-pixel detail (see cycle report, defect A).
    """
    h = height.astype(np.float32)
    lo, hi = float(h.min()), float(h.max())
    hn = (h - lo) / max(hi - lo, 1e-6)
    # Cavity: 1 where a texel sits below its radius-6 neighbourhood, 0 on ridge crests.
    cav = _unit(_box_blur_periodic(hn, 6) - hn)
    micro = _unit(np.abs(hn - _box_blur_periodic(hn, 1)))
    ao = np.clip(1.0 - 0.62 * cav, 0.0, 1.0)
    # Roughness: crevices rougher (grit/occlusion), crests smoother; micro adds fine break-up.
    rough = np.clip(0.5 + (cav - 0.5) * 0.62 + (micro - 0.5) * 0.26, 0.0, 1.0)
    third = np.clip(metalness, 0.0, 1.0) if metalness is not None else hn
    out = np.stack([ao, rough, third], axis=-1)
    return np.clip(out * 255.0 + 0.5, 0, 255).astype(np.uint8)


def field_texture(name, size, shade_fn, strength=14.0, metalness_fn=None):
    ys = np.arange(size, dtype=np.float32) / size
    xs = np.arange(size, dtype=np.float32) / size
    x, y = np.meshgrid(xs, ys)
    px, py = np.meshgrid(np.arange(size, dtype=np.int64), np.arange(size, dtype=np.int64))
    rgb, height = shade_fn(x, y, px, py)
    bc_arr = np.clip(rgb + 0.5, 0, 255).astype(np.uint8)
    n_arr = normal_from_heights_np(height.astype(np.float32), strength)
    write_png_array(os.path.join(OUT_DIR, name + "_BC.png"), bc_arr)
    write_png_array(os.path.join(OUT_DIR, name + "_N.png"), n_arr)
    metal_arr = metalness_fn(x, y, px, py) if metalness_fn is not None else None
    write_png_array(os.path.join(OUT_DIR, name + "_M.png"),
                    derive_mask_channels(height, metalness=metal_arr))
    third = "AO/rough/metal" if metal_arr is not None else "AO/rough/height"
    print(f"wrote {name} {size}px BC+N+M ({third})")


# --------------------------------------------------------------------------- surface shaders

def shade_regolith(x, y, px, py):
    """Warm ochre-sienna alien regolith: wind ripples, dry silt cracks, scattered mineral pebbles."""
    h = warped(x, y, 101, base=(5, 5), warp=0.045)
    ripple = np.sin(2.0 * np.pi * (x * 12.0 + y * 5.0 + h * 1.4)) * 0.5 + 0.5
    crev = ridged(x + 0.31, y + 0.57, 211, base=(6, 6), octaves=((2, 0.42), (4, 0.33), (8, 0.25)))
    grain = _np_hash(px, py, 4096, 4096, 17) - 0.5

    cells = 48
    cx = np.floor(x * cells).astype(np.int64)
    cy = np.floor(y * cells).astype(np.int64)
    cell = _np_hash(cx, cy, cells, cells, 509)
    fx = (x * cells - cx) - 0.5
    fy = (y * cells - cy) - 0.5
    jx = _np_hash(cx, cy, cells, cells, 511) - 0.5
    jy = _np_hash(cx, cy, cells, cells, 523) - 0.5
    d = np.hypot(fx - jx * 0.48, fy - jy * 0.48)
    pebble = np.where(cell > 0.87, np.clip(1.0 - d * 5.0, 0.0, 1.0), 0.0)

    dark = np.array([72.0, 54.0, 38.0], dtype=np.float32)
    mid = np.array([124.0, 96.0, 66.0], dtype=np.float32)
    light = np.array([168.0, 138.0, 98.0], dtype=np.float32)
    pale = np.array([196.0, 176.0, 146.0], dtype=np.float32)
    rust = np.array([142.0, 86.0, 54.0], dtype=np.float32)

    col = _mix_rgb(dark, mid, _smooth((h - 0.26) / 0.46))
    col = _mix_rgb(col, light, _smooth((h - 0.56) / 0.30) * 0.58)
    col = _mix_rgb(col, rust, _smooth((ripple - 0.55) / 0.40) * 0.18)
    col = _mix_rgb(col, np.array([42.0, 32.0, 24.0], dtype=np.float32), np.clip((crev - 0.62) * 2.2, 0.0, 0.52))
    col = _mix_rgb(col, pale, pebble * 0.85)
    col += (grain * 22.0)[..., None]

    height = h * 0.46 + ripple * 0.10 + crev * 0.13 + pebble * 0.12 + (grain + 0.5) * 0.05
    return col, height


def shade_rock(x, y, px, py):
    """Stratified volcanic basalt & sedimentary cliff rock: sharp ledges, fractures, lichen."""
    grain = _np_hash(px, py, 4096, 4096, 37) - 0.5
    warp = (fbm(x, y, 401, base=(3, 3)) - 0.5) * 0.20
    sy = np.mod(y + warp, 1.0)
    band = fbm(x * 0.7, sy, 431, base=(3, 10), octaves=((1, 0.35), (2, 0.28), (4, 0.22), (8, 0.15)))
    fine_band = fbm(x, sy, 433, base=(4, 28), octaves=((1, 0.50), (2, 0.30), (4, 0.20)))
    frac = ridged(x, y, 457, base=(8, 2), octaves=((1, 0.50), (2, 0.30), (3, 0.20)))
    frac_line = _smooth((frac - 0.68) / 0.32)
    plate = ridged(x + 0.13, y + 0.41, 479, base=(7, 7), octaves=((1, 0.45), (2, 0.35), (3, 0.20)))
    plate_line = _smooth((plate - 0.76) / 0.24)
    lichen_n = fbm(x + 0.2, y + 0.7, 491, base=(8, 8))

    dark = np.array([44.0, 40.0, 38.0], dtype=np.float32)
    mid = np.array([92.0, 86.0, 80.0], dtype=np.float32)
    light = np.array([144.0, 134.0, 120.0], dtype=np.float32)
    warm = np.array([134.0, 104.0, 74.0], dtype=np.float32)
    cool = np.array([76.0, 84.0, 92.0], dtype=np.float32)
    lichen = np.array([84.0, 104.0, 72.0], dtype=np.float32)

    col = _mix_rgb(dark, mid, _smooth((band - 0.24) / 0.50))
    col = _mix_rgb(col, light, _smooth((fine_band - 0.54) / 0.34) * 0.68)
    col = _mix_rgb(col, warm, _smooth((band - 0.62) / 0.28) * 0.42)
    col = _mix_rgb(col, cool, _smooth((0.40 - band) / 0.24) * 0.42)
    col = _mix_rgb(col, lichen, _smooth((lichen_n - 0.68) / 0.18) * 0.32)
    crack = np.maximum(frac_line, plate_line)
    col = _mix_rgb(col, np.array([22.0, 20.0, 20.0], dtype=np.float32), np.clip(crack * 0.78, 0.0, 0.78))
    col += (grain * 18.0)[..., None]

    height = band * 0.44 + fine_band * 0.22 - crack * 0.34 + (grain + 0.5) * 0.05
    return col, height


def shade_moss(x, y, px, py):
    """Lush alien moss & forest floor: emerald-teal cushions over rich humus."""
    clump = warped(x, y, 601, base=(8, 8), octaves=((1, 0.30), (2, 0.28), (4, 0.24), (8, 0.18)))
    fine = fbm(x, y, 613, base=(28, 28), octaves=((1, 0.50), (2, 0.30), (4, 0.20)))
    soil = ridged(x + 0.4, y + 0.2, 631, base=(6, 6), octaves=((1, 0.45), (2, 0.33), (4, 0.22)))
    grain = _np_hash(px, py, 4096, 4096, 41) - 0.5

    dark = np.array([22.0, 44.0, 32.0], dtype=np.float32)
    mid = np.array([46.0, 86.0, 52.0], dtype=np.float32)
    light = np.array([92.0, 134.0, 74.0], dtype=np.float32)
    teal = np.array([34.0, 92.0, 78.0], dtype=np.float32)
    soilc = np.array([64.0, 52.0, 38.0], dtype=np.float32)

    col = _mix_rgb(dark, mid, _smooth((clump - 0.26) / 0.46))
    col = _mix_rgb(col, light, _smooth((fine - 0.52) / 0.34) * 0.72)
    col = _mix_rgb(col, teal, _smooth((clump - 0.64) / 0.22) * 0.35)
    dirt = _smooth((soil - 0.68) / 0.24)
    col = _mix_rgb(col, soilc, dirt * 0.65)
    col += (grain * 15.0)[..., None]

    height = clump * 0.42 + fine * 0.24 - dirt * 0.14 + (grain + 0.5) * 0.05
    return col, height


def shade_damp_soil(x, y, px, py):
    """Damp dark mineral soil, wet silt & river pebbles for shorelines and moist hollows."""
    h = warped(x, y, 661, base=(6, 6), warp=0.05)
    fine = fbm(x, y, 673, base=(24, 24), octaves=((1, 0.5), (2, 0.3), (4, 0.2)))
    grain = _np_hash(px, py, 4096, 4096, 43) - 0.5

    cells = 36
    cx = np.floor(x * cells).astype(np.int64)
    cy = np.floor(y * cells).astype(np.int64)
    cell = _np_hash(cx, cy, cells, cells, 683)
    fx = (x * cells - cx) - 0.5
    fy = (y * cells - cy) - 0.5
    jx = _np_hash(cx, cy, cells, cells, 691) - 0.5
    jy = _np_hash(cx, cy, cells, cells, 701) - 0.5
    d = np.hypot(fx - jx * 0.45, fy - jy * 0.45)
    pebble = np.where(cell > 0.74, np.clip(1.0 - d * 4.4, 0.0, 1.0), 0.0)

    dark = np.array([34.0, 29.0, 24.0], dtype=np.float32)
    mid = np.array([62.0, 54.0, 44.0], dtype=np.float32)
    mineral = np.array([54.0, 66.0, 64.0], dtype=np.float32)
    stone = np.array([98.0, 94.0, 88.0], dtype=np.float32)

    col = _mix_rgb(dark, mid, _smooth((h - 0.25) / 0.50))
    col = _mix_rgb(col, mineral, _smooth((fine - 0.55) / 0.32) * 0.35)
    col = _mix_rgb(col, stone, pebble * 0.78)
    col += (grain * 14.0)[..., None]

    height = h * 0.38 + fine * 0.16 + pebble * 0.15 + (grain + 0.5) * 0.04
    return col, height


def shade_bark(x, y, px, py):
    """Deeply furrowed fibrous alien bark with mossy fissures."""
    fibre = fbm(x, y, 701, base=(24, 3), octaves=((1, 0.36), (2, 0.28), (4, 0.20), (8, 0.16)))
    furrow = ridged(x, y, 711, base=(16, 2), octaves=((1, 0.50), (2, 0.30), (4, 0.20)))
    band = fbm(x, y, 727, base=(4, 18), octaves=((1, 0.60), (2, 0.40)))
    grain = _np_hash(px, py, 4096, 4096, 51) - 0.5

    dark = np.array([42.0, 34.0, 28.0], dtype=np.float32)
    mid = np.array([86.0, 68.0, 54.0], dtype=np.float32)
    light = np.array([134.0, 114.0, 90.0], dtype=np.float32)
    moss = np.array([48.0, 82.0, 52.0], dtype=np.float32)

    col = _mix_rgb(dark, mid, _smooth((fibre - 0.28) / 0.46))
    col = _mix_rgb(col, light, _smooth((fibre - 0.60) / 0.30) * 0.68)
    deep = _smooth((furrow - 0.54) / 0.36)
    col = _mix_rgb(col, np.array([20.0, 16.0, 14.0], dtype=np.float32), deep * 0.78)
    col = _mix_rgb(col, moss, _smooth((band - 0.70) / 0.22) * 0.58)
    col += (grain * 16.0)[..., None]

    height = fibre * 0.45 - deep * 0.44 + band * 0.14 + (grain + 0.5) * 0.06
    return col, height


def shade_crystal(x, y, px, py):
    """True vertical hexagonal crystal growth striations & internal mineral cleavage (no chevrons)."""
    # Vertical growth lines aligned with V (prism axis), plus fine horizontal growth steps.
    striation = fbm(x, y, 801, base=(28, 3), octaves=((1, 0.45), (2, 0.32), (4, 0.23)))
    step_band = fbm(x, y, 809, base=(3, 18), octaves=((1, 0.55), (2, 0.30), (4, 0.15)))
    cloud = fbm(x, y, 811, base=(4, 4))
    cleave = ridged(x, y, 823, base=(6, 4), octaves=((1, 0.50), (2, 0.30), (3, 0.20)))
    cleave_line = _smooth((cleave - 0.80) / 0.20)
    grain = _np_hash(px, py, 4096, 4096, 61) - 0.5

    base = 148.0 + 88.0 * _smooth((striation - 0.30) / 0.50)
    base = base * (0.90 + 0.16 * _smooth((step_band - 0.35) / 0.40))
    base = base + (255.0 - base) * (_smooth((cloud - 0.58) / 0.30) * 0.52)
    val = np.clip(base * (1.0 - 0.38 * cleave_line) + grain * 6.0, 0.0, 255.0)

    rgb = np.stack([val * 0.94 + 6.0, val * 0.98 + 3.0, val * 1.03], axis=-1)
    # Subtle micro-relief height so crystal facets stay crisp and mineral-like.
    height = striation * 0.45 + step_band * 0.25 - cleave_line * 0.30
    return rgb, height


def _grid_lines(x, y, cells, width):
    fx = np.mod(x * cells, 1.0)
    fy = np.mod(y * cells, 1.0)
    dx = np.minimum(fx, 1.0 - fx)
    dy = np.minimum(fy, 1.0 - fy)
    return np.clip(1.0 - np.minimum(dx, dy) / width, 0.0, 1.0)


def shade_suit(x, y, px, py):
    grime = fbm(x, y, 511, base=(5, 5))
    fine = fbm(x, y, 513, base=(24, 24), octaves=((1, 0.5), (2, 0.3), (4, 0.2)))
    seam = _grid_lines(x, y, 2, 0.035)
    scratch = ridged(x, y, 517, base=(3, 3), octaves=((1, 0.6), (2, 0.4)))
    val = (205.0 + (grime - 0.5) * 40.0 + (fine - 0.5) * 14.0) * (1.0 - 0.35 * seam) - scratch * 10.0
    col = np.stack([val * 1.00, val * 0.98, val * 0.93], axis=-1)
    col = _mix_rgb(col, np.array([120.0, 108.0, 88.0], dtype=np.float32), _smooth((grime - 0.62) / 0.20) * 0.35)
    height = -seam * 0.6 + (fine - 0.5) * 0.3 + scratch * 0.15
    return col, height


def shade_metal(x, y, px, py):
    brush = fbm(x, y, 521, base=(3, 36))
    wear = fbm(x, y, 523, base=(8, 8))
    pit = ridged(x, y, 527, base=(10, 10), octaves=((1, 0.6), (2, 0.4)))
    val = 78.0 + (brush - 0.5) * 26.0 + (wear - 0.5) * 30.0 - pit * 16.0
    col = np.stack([val * 0.94, val * 0.97, val * 1.06], axis=-1)
    col = _mix_rgb(col, np.array([128.0, 92.0, 52.0], dtype=np.float32), _smooth((wear - 0.64) / 0.20) * 0.30)
    height = (brush - 0.5) * 0.5 - pit * 0.5 + (wear - 0.5) * 0.2
    return col, height


def shade_chitin(x, y, px, py):
    plate = _grid_lines(x, y, 3, 0.05)
    flow = fbm(x, y, 531, base=(6, 3))
    fine = fbm(x, y, 533, base=(20, 20))
    val = (96.0 + (flow - 0.5) * 36.0 + (fine - 0.5) * 16.0) * (1.0 - 0.45 * plate)
    col = np.stack([val * 0.82, val * 0.90, val * 0.86], axis=-1)
    height = -plate * 0.7 + (flow - 0.5) * 0.3 + (fine - 0.5) * 0.2
    return col, height


def metalness_metal(x, y, px, py):
    """Authored metalness for T_Metal: bare brushed alloy with worn non-metal oxide patches."""
    wear = fbm(x, y, 523, base=(8, 8))
    polish = fbm(x, y, 521, base=(3, 36))
    bare = _smooth((polish - 0.30) / 0.45)
    oxide = _smooth((wear - 0.62) / 0.22)
    return np.clip(0.92 * bare * (1.0 - 0.62 * oxide) + 0.18, 0.12, 0.96)


def metalness_suit(x, y, px, py):
    """Authored metalness for T_Suit: dielectric woven fabric with metal buckles on seams."""
    seam = _grid_lines(x, y, 2, 0.035)
    return np.clip(0.02 + 0.85 * seam, 0.0, 0.88)


def metalness_chitin(x, y, px, py):
    """Authored metalness for T_Chitin: organic dielectric carapace (subtle sheen only)."""
    plate = _grid_lines(x, y, 3, 0.05)
    flow = fbm(x, y, 531, base=(6, 3))
    return np.clip(0.04 + 0.18 * (1.0 - plate) * (0.5 + flow), 0.0, 0.24)


def metalness_crystal(x, y, px, py):
    """Authored metalness for T_Crystal: faceted mineral (mostly dielectric, cleavage lines semi-metallic)."""
    cleave = ridged(x, y, 823, base=(6, 4), octaves=((1, 0.50), (2, 0.30), (3, 0.20)))
    return np.clip(0.05 + 0.25 * _smooth((0.80 - cleave) / 0.30), 0.0, 0.30)


def metalness_dielectric(x, y, px, py):
    """Authored metalness for fully dielectric organic sets (0.0).

    Not used by T_Bark any more: bark is dielectric *and* wants its mask B to stay a
    height channel so M_Bark_Tex keeps height-based crevice darkening. Kept for any
    future dielectric set that deliberately wants an explicit zero metalness channel.
    """
    return np.zeros_like(x, dtype=np.float32)


def generate_water_normal(size=512):
    ys = np.arange(size, dtype=np.float32) / size
    xs = np.arange(size, dtype=np.float32) / size
    x, y = np.meshgrid(xs, ys)
    h = (0.40 * np.sin(2.0 * np.pi * (2 * x + 1 * y) + 1.3)
         + 0.28 * np.sin(2.0 * np.pi * (3 * x - 2 * y) + 0.4)
         + 0.18 * np.sin(2.0 * np.pi * (5 * x + 3 * y) + 2.2)
         + 0.12 * np.sin(2.0 * np.pi * (7 * x - 5 * y) + 0.9)
         + 0.32 * (fbm(x, y, 901, base=(10, 10), octaves=((1, 0.4), (2, 0.35), (4, 0.25))) - 0.5))
    n_arr = normal_from_heights_np(h.astype(np.float32), 4.2)
    write_png_array(os.path.join(OUT_DIR, "T_Water_N.png"), n_arr)
    print(f"wrote T_Water_N {size}px")


# --------------------------------------------------------------------------- foliage cards with RGB bleed

class RGBAImage:
    def __init__(self, size):
        self.size = size
        self.rgb = np.zeros((size, size, 3), dtype=np.float32)
        self.a = np.zeros((size, size), dtype=np.float32)

    def blend(self, px, py, col, alpha):
        if alpha <= 0.0:
            return
        cur_a = self.a[py, px]
        if alpha >= cur_a:
            self.rgb[py, px] = col
            self.a[py, px] = alpha
        else:
            self.rgb[py, px] = self.rgb[py, px] * (1.0 - alpha) + np.array(col, dtype=np.float32) * alpha
            self.a[py, px] = max(cur_a, alpha)

    def blend_region(self, x0, y0, x1, y1, col, alpha):
        """Vectorized alpha-over blend over a clipped bbox (x0:x1, y0:y1)."""
        if x1 <= x0 or y1 <= y0:
            return
        a = np.clip(alpha, 0.0, 1.0).astype(np.float32)
        cur_a = self.a[y0:y1, x0:x1]
        cur_rgb = self.rgb[y0:y1, x0:x1]
        col_arr = np.asarray(col, dtype=np.float32)
        blend_rgb = cur_rgb * (1.0 - a[..., None]) + col_arr * a[..., None]
        over = a >= cur_a
        new_rgb = np.where(over[..., None], col_arr, blend_rgb)
        self.rgb[y0:y1, x0:x1] = new_rgb
        self.a[y0:y1, x0:x1] = np.maximum(cur_a, a)

    def bleed_and_finalize(self, alpha_cut=0.35, bleed_iters=14):
        """Dilate foreground RGB outward into transparent pixels so mipmaps never fringe black."""
        rgb = self.rgb.copy()
        valid = self.a > 0.08
        for _ in range(bleed_iters):
            if np.all(valid):
                break
            acc_rgb = np.zeros_like(rgb)
            acc_cnt = np.zeros((self.size, self.size), dtype=np.float32)
            for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                sv = np.roll(np.roll(valid, dy, axis=0), dx, axis=1)
                sr = np.roll(np.roll(rgb, dy, axis=0), dx, axis=1)
                mask = sv.astype(np.float32)
                acc_rgb += sr * mask[..., None]
                acc_cnt += mask
            fill = (~valid) & (acc_cnt > 0.0)
            rgb[fill] = acc_rgb[fill] / acc_cnt[fill, None]
            valid[fill] = True
        # Fill any remaining deep transparent pixels with average foliage color.
        if np.any(valid):
            mean_col = rgb[valid].mean(axis=0)
            rgb[~valid] = mean_col
        # Soft-antialiased alpha around the masked cutoff so UE5 Dithered/Masked edges look crisp.
        alpha_out = np.clip((self.a - (alpha_cut - 0.12)) / 0.24, 0.0, 1.0) * 255.0
        rgba = np.concatenate([np.clip(rgb + 0.5, 0, 255), alpha_out[..., None]], axis=-1).astype(np.uint8)
        return rgba


def _draw_ellipse(img, cx, cy, rx, ry, ang, color, edge=0.20):
    n = img.size
    ca, sa = math.cos(ang), math.sin(ang)
    ex = abs(ca) * rx + abs(sa) * ry
    ey = abs(sa) * rx + abs(ca) * ry
    x0 = max(0, int((cx - ex) * n) - 1)
    x1 = min(n, int((cx + ex) * n) + 2)
    y0 = max(0, int((cy - ey) * n) - 1)
    y1 = min(n, int((cy + ey) * n) + 2)
    if x1 <= x0 or y1 <= y0:
        return
    px = (np.arange(x0, x1, dtype=np.float32) + 0.5) / n - cx
    py = (np.arange(y0, y1, dtype=np.float32) + 0.5) / n - cy
    ux, uy = np.meshgrid(px, py)
    lx = ux * ca + uy * sa
    ly = -ux * sa + uy * ca
    d = (lx / rx) ** 2 + (ly / ry) ** 2
    taper = 1.0 - 0.48 * np.clip(np.abs(lx) / rx, 0.0, 1.0) ** 2
    d2 = (lx / rx) ** 2 + (ly / (ry * taper + 1e-6)) ** 2
    inside = d2 < 1.0
    if not np.any(inside):
        return
    a = np.where(d2 < 1.0 - edge, 1.0, np.clip((1.0 - d2) / edge, 0.0, 1.0))
    a = np.where(inside, a, 0.0)
    shade = 0.80 + 0.28 * np.clip(lx / rx, -1.0, 1.0)
    vein = 1.0 - np.clip(np.abs(ly) / (ry * 0.13), 0.0, 1.0)
    # Subtle pixel grain inside leaf for painterly depth.
    vx = (np.arange(x0, x1, dtype=np.float32)[None, :] + y0 * 13.7)
    grain = np.sin(vx * 1.3 + np.arange(y0, y1, dtype=np.float32)[:, None] * 0.7) * 5.0
    cr = color[0] * shade + 24.0 * vein + grain
    cg = color[1] * shade + 30.0 * vein + grain * 0.8
    cb = color[2] * shade + 16.0 * vein + grain * 0.5
    col_img = np.stack([cr, cg, cb], axis=-1)
    # Blend colour via per-pixel variable col: do it directly.
    cur_a = img.a[y0:y1, x0:x1]
    cur_rgb = img.rgb[y0:y1, x0:x1]
    over = a >= cur_a
    blended = cur_rgb * (1.0 - a[..., None]) + col_img * a[..., None]
    img.rgb[y0:y1, x0:x1] = np.where(over[..., None], col_img, blended)
    img.a[y0:y1, x0:x1] = np.maximum(cur_a, a)


def _draw_stem(img, x0, y0, x1, y1, thickness, color):
    n = img.size
    dx, dy = x1 - x0, y1 - y0
    length = math.hypot(dx, dy)
    r = max(1.0 / n, thickness * 0.5)
    pad = r + 1.0 / n
    bx0 = max(0, int((min(x0, x1) - pad) * n) - 1)
    bx1 = min(n, int((max(x0, x1) + pad) * n) + 2)
    by0 = max(0, int((min(y0, y1) - pad) * n) - 1)
    by1 = min(n, int((max(y0, y1) + pad) * n) + 2)
    if bx1 <= bx0 or by1 <= by0:
        return
    px = (np.arange(bx0, bx1, dtype=np.float32) + 0.5) / n
    py = (np.arange(by0, by1, dtype=np.float32) + 0.5) / n
    ux, uy = np.meshgrid(px, py)
    if length < 1e-9:
        dist = np.hypot(ux - x0, uy - y0)
    else:
        t = np.clip(((ux - x0) * dx + (uy - y0) * dy) / (length * length), 0.0, 1.0)
        dist = np.hypot(ux - (x0 + t * dx), uy - (y0 + t * dy))
    a = np.clip((r * 1.15 - dist) / (r * 0.45 + 1e-6), 0.0, 1.0)
    img.blend_region(bx0, by0, bx1, by1, color, a)


def _draw_curved_stem(img, pts, thickness, color):
    for i in range(len(pts) - 1):
        _draw_stem(img, pts[i][0], pts[i][1], pts[i + 1][0], pts[i + 1][1], thickness, color)


def _leaf_palette(t):
    dark = (24, 68, 48)
    mid = (52, 118, 74)
    light = (108, 162, 92)
    if t < 0.5:
        return _mix3_scalar(dark, mid, t * 2.0)
    return _mix3_scalar(mid, light, (t - 0.5) * 2.0)


def generate_leaf_cluster():
    size = 1024
    img = RGBAImage(size)
    rng = random.Random(20261231)
    stem_col = (46, 56, 36)
    branchlets = [
        ((0.50, 0.04), (0.47, 0.50), (0.53, 0.94), 18),
        ((0.48, 0.10), (0.33, 0.42), (0.16, 0.78), 16),
        ((0.52, 0.11), (0.68, 0.40), (0.85, 0.74), 16),
        ((0.45, 0.24), (0.30, 0.44), (0.10, 0.52), 12),
        ((0.55, 0.26), (0.71, 0.46), (0.90, 0.52), 12),
        ((0.49, 0.08), (0.59, 0.20), (0.72, 0.26), 10),
        ((0.50, 0.16), (0.40, 0.64), (0.24, 0.92), 12),
        ((0.51, 0.18), (0.62, 0.66), (0.78, 0.92), 12),
    ]

    def _bez(p0, p1, p2, t):
        a = (1 - t) ** 2
        b = 2 * (1 - t) * t
        c = t * t
        return (a * p0[0] + b * p1[0] + c * p2[0], a * p0[1] + b * p1[1] + c * p2[1])

    for (p0, p1, p2, pairs) in branchlets:
        pts = [_bez(p0, p1, p2, i / 10.0) for i in range(11)]
        _draw_curved_stem(img, pts, 0.013, stem_col)
        for i in range(pairs):
            t = 0.20 + 0.78 * (i / max(1, pairs - 1)) + rng.uniform(-0.04, 0.04)
            t = max(0.08, min(0.98, t))
            bx, by = _bez(p0, p1, p2, t)
            ex, ey = _bez(p0, p1, p2, min(1.0, t + 0.05))
            tang = math.atan2(ey - by, ex - bx)
            size_t = (0.062 + 0.044 * rng.random()) * (1.05 - 0.24 * t)
            for side in (-1, 1):
                la = tang + side * (0.74 + 0.52 * rng.random())
                lx = bx + math.cos(la) * size_t * 1.04
                ly = by + math.sin(la) * size_t * 1.04
                if not (0.07 < lx < 0.93 and 0.07 < ly < 0.95):
                    continue
                col = _leaf_palette(0.18 + 0.64 * rng.random() + 0.12 * t)
                _draw_ellipse(img, lx, ly, size_t * 1.32, size_t * 0.54, la, col)
        for k in range(3):
            la = math.atan2(p2[1] - p1[1], p2[0] - p1[0]) + (k - 1) * 0.58 + rng.uniform(-0.1, 0.1)
            lx = min(0.93, max(0.07, p2[0] + math.cos(la) * 0.07))
            ly = min(0.95, max(0.07, p2[1] + math.sin(la) * 0.07))
            _draw_ellipse(img, lx, ly, 0.105, 0.044, la, _leaf_palette(0.55 + 0.35 * rng.random()))

    write_png_array(os.path.join(OUT_DIR, "T_Leaf_CL.png"), img.bleed_and_finalize())
    print("wrote T_Leaf_CL 1024px RGBA (color-bled)")


def generate_frond():
    size = 1024
    img = RGBAImage(size)
    rng = random.Random(20261232)
    rachis_col = (48, 76, 40)

    def centre(t):
        return 0.48 + 0.08 * math.sin(t * math.pi * 0.9 - 0.25) + 0.02 * t, 0.03 + 0.94 * t

    pts = [centre(i / 24.0) for i in range(25)]
    _draw_curved_stem(img, pts, 0.014, rachis_col)

    pairs = 34
    for i in range(pairs):
        t = 0.05 + 0.93 * (i / (pairs - 1))
        cx, cy = centre(t)
        env = math.sin(math.pi * min(1.0, (t + 0.07) / 1.08)) ** 0.65
        llen = (0.045 + 0.31 * env) * rng.uniform(0.88, 1.12)
        lw = 0.015 + 0.022 * env
        for side in (-1, 1):
            ang = side * (1.06 - 0.32 * t + rng.uniform(-0.12, 0.12))
            lx = min(0.94, max(0.06, cx + math.sin(ang) * llen * 0.52))
            ly = cy + math.cos(ang) * llen * 0.42
            col = _leaf_palette(0.20 + 0.52 * env * rng.uniform(0.78, 1.10))
            _draw_ellipse(img, lx, ly, llen * 0.50, lw,
                          math.pi / 2 - ang if side > 0 else math.pi / 2 + ang, col)
    cx, cy = centre(1.0)
    _draw_ellipse(img, cx, min(0.94, cy - 0.015), 0.075, 0.020, math.pi / 2, _leaf_palette(0.82))

    write_png_array(os.path.join(OUT_DIR, "T_Frond_CL.png"), img.bleed_and_finalize())
    print("wrote T_Frond_CL 1024px RGBA (color-bled)")


def generate_grass():
    """Dense alien grass blade tuft card with color-bled RGBA edges (1024, vectorized)."""
    size = 1024
    img = RGBAImage(size)
    rng = random.Random(20261239)

    blades = 46
    for i in range(blades):
        bx = 0.10 + 0.80 * (i / (blades - 1)) + rng.uniform(-0.025, 0.025)
        height = rng.uniform(0.42, 0.94)
        bend = rng.uniform(-0.22, 0.22)
        base_w = rng.uniform(0.011, 0.020)
        tone = rng.uniform(0.15, 0.88)
        col_base = np.array(_mix3_scalar((34, 62, 36), (56, 98, 52), tone), dtype=np.float32)
        col_tip = np.array(_mix3_scalar((88, 134, 66), (138, 168, 88), tone), dtype=np.float32)

        steps = 160
        # Baked into a compact per-blade strip and or'd into the image in one vectorized pass.
        ts = np.linspace(0.0, 1.0, steps, dtype=np.float32)
        pxs = (bx + bend * (ts * ts)) * size
        pys = (0.025 + 0.95 * height * ts) * size
        widths = np.maximum(0.7, base_w * size * 0.5 * (1.0 - 0.88 * (ts ** 1.3)))
        # For each row of the blade band, find horizontal coverage via broadcasting.
        y_min = max(0, int(pys.min()) - 2)
        y_max = min(size - 1, int(pys.max()) + 2)
        if y_max <= y_min:
            continue
        x_min = max(0, int(pxs.min() - widths.max()) - 2)
        x_max = min(size - 1, int(pxs.max() + widths.max()) + 2)
        if x_max <= x_min:
            continue
        rows = np.arange(y_min, y_max + 1, dtype=np.float32)
        # Map each row to nearest t via interpolation on pys (monotonic).
        t_row = np.interp(rows, pys, ts).astype(np.float32)
        cx = (bx + bend * (t_row * t_row)) * size
        w_row = np.maximum(0.7, base_w * size * 0.5 * (1.0 - 0.88 * (t_row ** 1.3)))
        cols = np.arange(x_min, x_max + 1, dtype=np.float32)[None, :]
        edge_a = np.clip(1.0 - (np.abs(cols - cx[:, None]) / (w_row[:, None] + 1.0)) ** 2, 0.0, 1.0)
        # Fade top tips smoothly.
        tip_fade = np.where(t_row > 0.985, np.clip((1.0 - t_row) / 0.015, 0.0, 1.0), 1.0)
        alpha = edge_a * (tip_fade[:, None] * 1.35)
        col_row = col_base[None, :] * (1.0 - t_row[:, None]) + col_tip[None, :] * t_row[:, None]
        cur_a = img.a[y_min:y_max + 1, x_min:x_max + 1]
        cur_rgb = img.rgb[y_min:y_max + 1, x_min:x_max + 1]
        a_cl = np.clip(alpha, 0.0, 1.0)
        over = a_cl >= cur_a
        blended = cur_rgb * (1.0 - a_cl[..., None]) + col_row[:, None, :] * a_cl[..., None]
        img.rgb[y_min:y_max + 1, x_min:x_max + 1] = np.where(over[..., None], col_row[:, None, :], blended)
        img.a[y_min:y_max + 1, x_min:x_max + 1] = np.maximum(cur_a, a_cl)

    write_png_array(os.path.join(OUT_DIR, "T_Grass_CL.png"), img.bleed_and_finalize(alpha_cut=0.30))
    print("wrote T_Grass_CL 1024px RGBA (color-bled)")


# --------------------------------------------------------------------------- dust & pinpoint stars

def generate_dust(size=128):
    """Delicate soft round dust/spore mote (low alpha so it never reads as a bright card)."""
    ys = (np.arange(size, dtype=np.float32) + 0.5) / size - 0.5
    xs = (np.arange(size, dtype=np.float32) + 0.5) / size - 0.5
    x, y = np.meshgrid(xs, ys)
    d = np.hypot(x, y) * 2.0
    a = np.clip(1.0 - d, 0.0, 1.0)
    a = (a * a * a) * 110.0
    rgba = np.zeros((size, size, 4), dtype=np.uint8)
    rgba[..., 0] = 210
    rgba[..., 1] = 196
    rgba[..., 2] = 168
    rgba[..., 3] = np.clip(a + 0.5, 0, 255).astype(np.uint8)
    write_png_array(os.path.join(OUT_DIR, "T_Dust.png"), rgba)
    print(f"wrote T_Dust {size}px RGBA (soft mote)")


def generate_rain(size_w=64, size_h=256):
    """Rain streak card: thin vertical gaussian streak fading at top and bottom (RGBA)."""
    ys = (np.arange(size_h, dtype=np.float32) + 0.5) / size_h
    xs = (np.arange(size_w, dtype=np.float32) + 0.5) / size_w - 0.5
    x, y = np.meshgrid(xs, ys)
    core = np.exp(-(x * x) / (2.0 * 0.10 * 0.10))
    taper = np.sin(np.pi * y) ** 0.6
    alpha = np.clip(core * taper, 0.0, 1.0) * 190.0
    rgba = np.zeros((size_h, size_w, 4), dtype=np.uint8)
    rgba[..., 0] = 205
    rgba[..., 1] = 220
    rgba[..., 2] = 235
    rgba[..., 3] = np.clip(alpha + 0.5, 0, 255).astype(np.uint8)
    write_png_array(os.path.join(OUT_DIR, "T_Rain.png"), rgba)
    print(f"wrote T_Rain {size_w}x{size_h} RGBA")


def generate_stars(width=2048, height=1024):
    """High-res equirectangular night sky: crisp 1-pixel pinpoint stars + subtle galactic dust band."""
    rng = random.Random(20261231)
    ys = np.arange(height, dtype=np.float32) / height
    xs = np.arange(width, dtype=np.float32) / width
    x, y = np.meshgrid(xs, ys)

    d = np.abs(np.mod(x + 0.55 * y, 1.0) - 0.52)
    band = np.clip(1.0 - d / 0.14, 0.0, 1.0) ** 1.6
    haze = fbm(x, y, 911, base=(8, 4), octaves=((1, 0.45), (2, 0.30), (4, 0.25))) * band
    v = haze * 34.0
    pix = np.stack([v * 0.72, v * 0.86, v * 1.18], axis=-1)

    # 3,600 crisp 1-pixel pinpoint stars (no 3x3 cross blobs!)
    for _ in range(3600):
        sx = rng.randrange(width)
        sy = rng.randrange(height)
        val = 70.0 + (rng.random() ** 3.2) * 185.0
        warm = rng.random()
        cr = val * (0.82 + 0.22 * warm)
        cg = val * (0.90 + 0.08 * warm)
        cb = val * (1.08 - 0.28 * warm)
        pix[sy, sx, 0] = min(255.0, pix[sy, sx, 0] + cr)
        pix[sy, sx, 1] = min(255.0, pix[sy, sx, 1] + cg)
        pix[sy, sx, 2] = min(255.0, pix[sy, sx, 2] + cb)

    # 32 slightly brighter hero stars with a faint 1px halo
    for _ in range(32):
        sx = rng.randrange(width)
        sy = rng.randrange(height)
        warm = rng.random()
        cr = 235.0 * (0.85 + 0.15 * warm)
        cg = 235.0 * 0.94
        cb = 235.0 * (1.05 - 0.20 * warm)
        pix[sy, sx] = np.minimum(255.0, pix[sy, sx] + np.array([cr, cg, cb]))
        for oy, ox in ((-1, 0), (1, 0), (0, -1), (0, 1)):
            ny = (sy + oy) % height
            nx = (sx + ox) % width
            pix[ny, nx] = np.minimum(255.0, pix[ny, nx] + np.array([cr * 0.22, cg * 0.22, cb * 0.22]))

    write_png_array(os.path.join(OUT_DIR, "T_Stars.png"), np.clip(pix + 0.5, 0, 255).astype(np.uint8))
    print(f"wrote T_Stars {width}x{height}px (pinpoint)")


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    field_texture("T_Regolith", 1024, shade_regolith, strength=9.5)
    field_texture("T_Rock", 2048, shade_rock, strength=11.5)
    field_texture("T_Moss", 1024, shade_moss, strength=9.5)
    field_texture("T_DampSoil", 1024, shade_damp_soil, strength=9.5)
    # T_Bark stays on the AO/rough/height packing (B = height): bark is fully dielectric,
    # so a metalness channel of 0.0 would only throw away the height signal that drives
    # M_Bark_Tex's crevice darkening. M_Bark_Tex therefore keeps mask_metal=False.
    field_texture("T_Bark", 1024, shade_bark, strength=15.0)
    field_texture("T_Crystal", 1024, shade_crystal, strength=2.6, metalness_fn=metalness_crystal)
    field_texture("T_Suit", 1024, shade_suit, strength=11.0, metalness_fn=metalness_suit)
    field_texture("T_Metal", 1024, shade_metal, strength=9.0, metalness_fn=metalness_metal)
    field_texture("T_Chitin", 1024, shade_chitin, strength=12.0, metalness_fn=metalness_chitin)
    generate_water_normal(512)
    generate_leaf_cluster()
    generate_frond()
    generate_grass()
    generate_dust()
    generate_rain()
    generate_stars()


if __name__ == "__main__":
    main()
