"""Generate THE LIVING FRONTIER's original tiling surface textures (stdlib only).

Run with any Python 3:
    python Art/Source/generate_textures.py

Output (Art/Source/textures):
    T_Regolith_BC.png  512x512 seamless base colour for the basin regolith
    T_Regolith_N.png   512x512 tangent-space normal map from the same height field

Every pixel is synthesised here from periodic, domain-warped value noise - no third-party
images, no licence obligations, reproducible byte-for-byte.  All noise periods wrap, so the
textures tile seamlessly.  High octave counts (period 8..128) keep the lattice structure
below the visible scale; a periodic domain warp breaks up grid-aligned blobs so the tile
does not read as a checkerboard when repeated across the basin.
Design intent (Documentation/ART_BIBLE.md): weathered frontier regolith - muted olive-umber
soil, pale mineral dust, sparse lichen flecks.
"""

import math
import os
import struct
import zlib

OUT_DIR = os.environ.get("LF_TEX_OUT") or os.path.join(
    os.path.dirname(os.path.abspath(__file__)), "textures"
)
SIZE = 768


def _hash(ix, iy, period, seed):
    ix %= period
    iy %= period
    n = (ix * 374761393 + iy * 668265263 + seed * 982451653) & 0xFFFFFFFF
    n = ((n ^ (n >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((n ^ (n >> 16)) & 0xFFFF) / 65535.0


def _vnoise(x, y, period, seed):
    """Periodic value noise; x,y in [0,1) map onto `period` wrapped cells."""
    gx = x * period
    gy = y * period
    ix = math.floor(gx)
    iy = math.floor(gy)
    fx = gx - ix
    fy = gy - iy
    u = fx * fx * (3.0 - 2.0 * fx)
    v = fy * fy * (3.0 - 2.0 * fy)
    a = _hash(ix, iy, period, seed)
    b = _hash(ix + 1, iy, period, seed)
    c = _hash(ix, iy + 1, period, seed)
    d = _hash(ix + 1, iy + 1, period, seed)
    return (a * (1 - u) + b * u) * (1 - v) + (c * (1 - u) + d * u) * v


OCTAVES = ((8, 0.28), (16, 0.24), (32, 0.21), (64, 0.15), (128, 0.08), (256, 0.04))


def fbm(x, y, seed, octaves=OCTAVES):
    total = 0.0
    norm = 0.0
    for period, amp in octaves:
        total += amp * _vnoise(x, y, period, seed + period)
        norm += amp
    return total / norm


def warped(x, y, seed, warp=0.035, octaves=OCTAVES):
    """fbm sampled through a slow periodic domain warp (kills lattice-aligned blobs)."""
    wx = _vnoise(x, y, 6, seed + 31) - 0.5
    wy = _vnoise(x + 0.5, y + 0.25, 6, seed + 47) - 0.5
    return fbm(x + warp * wx, y + warp * wy, seed, octaves)


def _lerp(a, b, t):
    return a + (b - a) * t


def _mix3(a, b, t):
    return (_lerp(a[0], b[0], t), _lerp(a[1], b[1], t), _lerp(a[2], b[2], t))


def _smooth(t):
    t = max(0.0, min(1.0, t))
    return t * t * (3.0 - 2.0 * t)


def _clamp8(v):
    return 0 if v < 0 else 255 if v > 255 else int(v + 0.5)


def write_png(path, width, height, rows):
    raw = b"".join(b"\x00" + bytes(row) for row in rows)

    def chunk(tag, data):
        body = tag + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(raw, 9)))
        f.write(chunk(b"IEND", b""))


DARK = (62, 58, 44)
MID = (104, 99, 72)
LIGHT = (148, 139, 106)
LICHEN = (134, 140, 112)


def generate_regolith():
    os.makedirs(OUT_DIR, exist_ok=True)
    bc_rows = []
    heights = []
    for py in range(SIZE):
        y = py / SIZE
        row = bytearray()
        hrow = []
        for px in range(SIZE):
            x = px / SIZE
            h = warped(x, y, 101)                        # warped soil variation
            crev = warped(x + 0.31, y + 0.57, 211,
                          octaves=((16, 0.4), (32, 0.3), (64, 0.2), (128, 0.1)))
            lichen = warped(x + 0.71, y + 0.63, 307,
                            octaves=((32, 0.4), (64, 0.35), (128, 0.25)))
            grain = _hash(px, py, 4096, 17) - 0.5

            # Narrow tonal spread: tiling stays invisible at distance, detail lives in
            # mid/high frequency grit and crevice darkening instead of big light/dark blobs.
            t = _smooth((h - 0.30) / 0.42)
            col = _mix3(DARK, MID, t)
            col = _mix3(col, LIGHT, _smooth((h - 0.58) / 0.30) * 0.55)
            if crev < 0.40:
                k = 1.0 - 0.22 * _smooth((0.40 - crev) / 0.14)
                col = (col[0] * k, col[1] * k, col[2] * k)
            if lichen > 0.68:
                col = _mix3(col, LICHEN, min(0.35, (lichen - 0.68) * 2.2))
            g = grain * 26.0
            col = (col[0] + g, col[1] + g, col[2] + g)
            row += bytes((_clamp8(col[0]), _clamp8(col[1]), _clamp8(col[2])))
            hrow.append(h * 0.55 + crev * 0.35 + (grain + 0.5) * 0.10)
        bc_rows.append(row)
        heights.append(hrow)

    bc_path = os.path.join(OUT_DIR, "T_Regolith_BC.png")
    write_png(bc_path, SIZE, SIZE, bc_rows)

    # Tangent-space normal map from the height field (periodic finite differences).
    strength = 13.0
    n_rows = []
    for py in range(SIZE):
        up = heights[(py - 1) % SIZE]
        dn = heights[(py + 1) % SIZE]
        cur = heights[py]
        row = bytearray()
        for px in range(SIZE):
            dx = (cur[(px + 1) % SIZE] - cur[(px - 1) % SIZE]) * strength
            dy = (dn[px] - up[px]) * strength
            nx, ny, nz = -dx, dy, 1.0   # DirectX-style green (UE convention)
            inv = 1.0 / math.sqrt(nx * nx + ny * ny + nz * nz)
            nx *= inv
            ny *= inv
            nz *= inv
            row += bytes((_clamp8((nx * 0.5 + 0.5) * 255.0),
                          _clamp8((ny * 0.5 + 0.5) * 255.0),
                          _clamp8((nz * 0.5 + 0.5) * 255.0)))
        n_rows.append(row)
    n_path = os.path.join(OUT_DIR, "T_Regolith_N.png")
    write_png(n_path, SIZE, SIZE, n_rows)

    print(f"wrote {bc_path} ({os.path.getsize(bc_path)} bytes)")
    print(f"wrote {n_path} ({os.path.getsize(n_path)} bytes)")


if __name__ == "__main__":
    generate_regolith()
