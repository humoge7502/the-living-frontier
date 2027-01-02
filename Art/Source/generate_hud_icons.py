"""Generate original 128x128 HUD line icons as transparent white PNGs.

The HUD tints these at runtime, so all shapes are white coverage in alpha.
Drawing is supersampled 2x and downsampled for clean anti-aliased lines.
Python 3.12 + numpy only; uses the project's dependency-free PNG writer.
"""
from __future__ import annotations

import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import generate_textures as gt  # noqa: E402

OUT_DIR = os.path.join(HERE, "ui_icons")
LOGICAL = 128
SS = 2
N = LOGICAL * SS


class IconCanvas:
    def __init__(self) -> None:
        self.cov = np.zeros((N, N), dtype=np.float32)

    def _region(self, x0: float, y0: float, x1: float, y1: float):
        ix0 = max(0, int(np.floor(x0 * SS)) - 2)
        iy0 = max(0, int(np.floor(y0 * SS)) - 2)
        ix1 = min(N - 1, int(np.ceil(x1 * SS)) + 2)
        iy1 = min(N - 1, int(np.ceil(y1 * SS)) + 2)
        if ix1 < ix0 or iy1 < iy0:
            return None
        yy, xx = np.mgrid[iy0:iy1 + 1, ix0:ix1 + 1].astype(np.float32)
        return ix0, iy0, ix1, iy1, xx / SS, yy / SS

    def _blend(self, region, alpha: np.ndarray) -> None:
        if region is None:
            return
        x0, y0, x1, y1, _xx, _yy = region
        view = self.cov[y0:y1 + 1, x0:x1 + 1]
        np.maximum(view, np.clip(alpha, 0.0, 1.0), out=view)

    def segment(self, a: tuple[float, float], b: tuple[float, float], width: float = 8.0) -> None:
        ax, ay = a
        bx, by = b
        pad = width * 0.75 + 1.0
        region = self._region(min(ax, bx) - pad, min(ay, by) - pad,
                              max(ax, bx) + pad, max(ay, by) + pad)
        if region is None:
            return
        _x0, _y0, _x1, _y1, px, py = region
        dx, dy = bx - ax, by - ay
        length2 = dx * dx + dy * dy
        t = 0.0 if length2 <= 1e-8 else np.clip(((px - ax) * dx + (py - ay) * dy) / length2, 0.0, 1.0)
        qx, qy = ax + dx * t, ay + dy * t
        dist = np.hypot(px - qx, py - qy)
        alpha = np.clip(width * 0.5 + 0.7 - dist, 0.0, 1.0)
        self._blend(region, alpha)

    def polyline(self, points, width: float = 8.0, closed: bool = False) -> None:
        for a, b in zip(points[:-1], points[1:]):
            self.segment(a, b, width)
        if closed and len(points) > 2:
            self.segment(points[-1], points[0], width)

    def circle(self, center: tuple[float, float], radius: float, width: float = 8.0) -> None:
        cx, cy = center
        pad = radius + width
        region = self._region(cx - pad, cy - pad, cx + pad, cy + pad)
        if region is None:
            return
        _x0, _y0, _x1, _y1, px, py = region
        dist = np.abs(np.hypot(px - cx, py - cy) - radius)
        alpha = np.clip(width * 0.5 + 0.7 - dist, 0.0, 1.0)
        self._blend(region, alpha)

    def fill_circle(self, center: tuple[float, float], radius: float) -> None:
        cx, cy = center
        region = self._region(cx - radius - 1, cy - radius - 1, cx + radius + 1, cy + radius + 1)
        if region is None:
            return
        _x0, _y0, _x1, _y1, px, py = region
        dist = np.hypot(px - cx, py - cy)
        alpha = np.clip(radius + 0.7 - dist, 0.0, 1.0)
        self._blend(region, alpha)

    def fill_polygon(self, points) -> None:
        xs = [p[0] for p in points]
        ys = [p[1] for p in points]
        region = self._region(min(xs) - 1, min(ys) - 1, max(xs) + 1, max(ys) + 1)
        if region is None:
            return
        _x0, _y0, _x1, _y1, px, py = region
        inside = np.zeros(px.shape, dtype=bool)
        j = len(points) - 1
        for i in range(len(points)):
            xi, yi = points[i]
            xj, yj = points[j]
            crosses = ((yi > py) != (yj > py)) & (px < (xj - xi) * (py - yi) / ((yj - yi) + 1e-12) + xi)
            inside ^= crosses
            j = i
        self._blend(region, inside.astype(np.float32))

    def image(self) -> np.ndarray:
        # Downsample 2x supersampled coverage.
        low = self.cov.reshape(LOGICAL, SS, LOGICAL, SS).mean(axis=(1, 3))
        rgba = np.zeros((LOGICAL, LOGICAL, 4), dtype=np.uint8)
        rgba[..., 0:3] = 255
        rgba[..., 3] = np.clip(low * 255.0 + 0.5, 0, 255).astype(np.uint8)
        return rgba


def icon_health() -> IconCanvas:
    c = IconCanvas()
    c.segment((64, 34), (64, 94), 17)
    c.segment((34, 64), (94, 64), 17)
    return c


def icon_stamina() -> IconCanvas:
    c = IconCanvas()
    c.fill_polygon([(70, 12), (36, 70), (60, 70), (53, 116), (94, 54), (69, 54)])
    return c


def icon_ferrite() -> IconCanvas:
    c = IconCanvas()
    outer = [(64, 13), (94, 47), (81, 111), (47, 111), (34, 47)]
    c.polyline(outer, 8, closed=True)
    c.segment((64, 13), (64, 111), 6)
    c.segment((34, 47), (94, 47), 6)
    c.segment((64, 13), (47, 111), 5)
    c.segment((64, 13), (81, 111), 5)
    return c


def icon_medkit() -> IconCanvas:
    c = IconCanvas()
    # Case with rounded-looking thick corners.
    c.polyline([(30, 45), (98, 45), (98, 105), (30, 105)], 8, closed=True)
    c.polyline([(49, 45), (49, 31), (79, 31), (79, 45)], 7)
    c.segment((64, 61), (64, 91), 11)
    c.segment((49, 76), (79, 76), 11)
    return c


def icon_compass() -> IconCanvas:
    c = IconCanvas()
    c.circle((64, 64), 43, 8)
    c.fill_polygon([(64, 31), (77, 64), (64, 97), (51, 64)])
    c.fill_circle((64, 64), 5)
    return c


def icon_objective() -> IconCanvas:
    c = IconCanvas()
    c.circle((64, 64), 42, 8)
    c.circle((64, 64), 23, 7)
    c.fill_circle((64, 64), 7)
    c.segment((64, 12), (64, 24), 7)
    c.segment((64, 104), (64, 116), 7)
    c.segment((12, 64), (24, 64), 7)
    c.segment((104, 64), (116, 64), 7)
    return c


def icon_contract() -> IconCanvas:
    c = IconCanvas()
    c.polyline([(36, 17), (82, 17), (96, 31), (96, 111), (36, 111)], 8, closed=True)
    c.polyline([(82, 17), (82, 32), (96, 32)], 7)
    for y in (53, 69, 85):
        c.segment((49, y), (83, y), 6)
    return c


def icon_credits() -> IconCanvas:
    c = IconCanvas()
    hexagon = []
    for i in range(6):
        ang = np.pi / 6 + i * np.pi / 3
        hexagon.append((64 + 45 * np.cos(ang), 64 + 45 * np.sin(ang)))
    c.polyline(hexagon, 8, closed=True)
    c.fill_polygon([(64, 38), (82, 64), (64, 90), (46, 64)])
    return c


def icon_scanner() -> IconCanvas:
    c = IconCanvas()
    c.circle((64, 64), 42, 8)
    c.segment((64, 64), (91, 37), 8)
    c.fill_circle((64, 64), 7)
    c.circle((64, 64), 22, 5)
    return c


def icon_location() -> IconCanvas:
    c = IconCanvas()
    c.fill_polygon([(64, 116), (35, 67), (35, 48), (47, 30), (64, 23),
                    (81, 30), (93, 48), (93, 67)])
    # Cut the inner hole by painting transparent coverage through a small circle.
    # Coverage is max-only, so build the pin as outline instead for a true hole.
    c2 = IconCanvas()
    c2.circle((64, 53), 20, 8)
    c2.polyline([(45, 68), (64, 111), (83, 68)], 8)
    return c2


ICONS = {
    "T_Icon_Health": icon_health,
    "T_Icon_Stamina": icon_stamina,
    "T_Icon_Ferrite": icon_ferrite,
    "T_Icon_Medkit": icon_medkit,
    "T_Icon_Compass": icon_compass,
    "T_Icon_Objective": icon_objective,
    "T_Icon_Contract": icon_contract,
    "T_Icon_Credits": icon_credits,
    "T_Icon_Scanner": icon_scanner,
    "T_Icon_Location": icon_location,
}


def main() -> None:
    os.makedirs(OUT_DIR, exist_ok=True)
    for name, factory in ICONS.items():
        canvas = factory()
        path = os.path.join(OUT_DIR, name + ".png")
        gt.write_png_array(path, canvas.image())
        print("wrote", path)


if __name__ == "__main__":
    main()
