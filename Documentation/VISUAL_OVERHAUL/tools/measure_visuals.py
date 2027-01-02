"""Measure LFART/LFQA screenshots against Documentation/VISUAL_TARGET.md metrics.

Usage:
    python Documentation/VISUAL_OVERHAUL/tools/measure_visuals.py <gallery_dir> [out_json]

Requires PIL + numpy (use the DSH runtime python that bundles both):
    "C:\\Users\\shubh\\.dsh\\dsh-runtimes\\dsh-primary-runtime\\dependencies\\python\\python.exe"

Metrics per frame (same method as VISUAL_TARGET.md):
  luma      mean Rec.601 luma (0..255)
  shadow%   percent of pixels with luma < 55
  bright%   percent of pixels with luma > 190
  sat       mean HSV saturation (0..1)
  warm      mean(R) - mean(B)
  palette   6 dominant colours via 4-bit/channel quantisation histogram
"""
import glob
import json
import os
import sys

import numpy as np
from PIL import Image


def measure(path):
    im = Image.open(path).convert("RGB")
    im = im.resize((320, 180), Image.BILINEAR)
    a = np.asarray(im, dtype=np.float32)
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    luma = 0.299 * r + 0.587 * g + 0.114 * b
    mx = a.max(axis=-1)
    mn = a.min(axis=-1)
    sat = np.where(mx > 0, (mx - mn) / np.maximum(mx, 1e-6), 0.0)
    q = (a.astype(np.uint8) >> 4)
    key = (q[..., 0].astype(np.int32) << 8) | (q[..., 1].astype(np.int32) << 4) | q[..., 2].astype(np.int32)
    counts = np.bincount(key.ravel(), minlength=4096)
    top = np.argsort(counts)[::-1][:6]
    palette = []
    for k in top:
        if counts[k] == 0:
            break
        m = (key == k)
        mean_rgb = a[m].mean(axis=0)
        palette.append("#%02X%02X%02X" % (int(mean_rgb[0] + 0.5), int(mean_rgb[1] + 0.5), int(mean_rgb[2] + 0.5)))
    return {
        "name": os.path.basename(path),
        "luma": round(float(luma.mean()), 1),
        "shadow_pct": round(float((luma < 55).mean() * 100.0), 1),
        "bright_pct": round(float((luma > 190).mean() * 100.0), 1),
        "sat": round(float(sat.mean()), 2),
        "warm": round(float(r.mean() - b.mean()), 1),
        "rgb": [round(float(r.mean()), 1), round(float(g.mean()), 1), round(float(b.mean()), 1)],
        "palette": palette,
    }


def main():
    if len(sys.argv) < 2:
        print("usage: measure_visuals.py <gallery_dir> [out_json]")
        return 2
    gallery = sys.argv[1]
    files = sorted(glob.glob(os.path.join(gallery, "LF*.png")))
    out = []
    for f in files:
        m = measure(f)
        out.append(m)
        print("%-36s luma %5.1f  sh%% %5.1f  br%% %5.1f  sat %.2f  warm %+5.1f  %s" % (
            m["name"], m["luma"], m["shadow_pct"], m["bright_pct"], m["sat"], m["warm"],
            " ".join(m["palette"][:4])))
    if len(sys.argv) > 2:
        out_dir = os.path.dirname(os.path.abspath(sys.argv[2]))
        if out_dir:
            os.makedirs(out_dir, exist_ok=True)
        with open(sys.argv[2], "w", encoding="utf-8") as fh:
            json.dump(out, fh, indent=1)
    refs = {
        "vegetation_target": {"luma": 68, "shadow_pct": 56, "sat": 0.48, "warm": -7.0},
        "landscape_target": {"luma": 133, "shadow_pct": 2, "sat": 0.14, "warm": -8.0},
        "rendering_target": {"luma": 62, "shadow_pct": 63, "sat": 0.25, "warm": -1.0},
        "crystal_target": {"luma": 129, "shadow_pct": 12, "bright_pct": 17, "sat": 0.44, "warm": 71.0},
    }
    print("\nReference targets (VISUAL_TARGET.md):")
    for k, v in refs.items():
        print("  %-20s %s" % (k, v))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
