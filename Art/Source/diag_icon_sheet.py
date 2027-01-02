import os
import sys
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import generate_hud_icons as gi
import generate_textures as gt

names = list(gi.ICONS.keys())
cols = 5
rows = 2
cell = 160
sheet = np.zeros((rows * cell, cols * cell, 4), dtype=np.uint8)
sheet[..., 0] = 10
sheet[..., 1] = 22
sheet[..., 2] = 32
sheet[..., 3] = 255

for idx, name in enumerate(names):
    icon = gi.ICONS[name]().image()
    r, c = divmod(idx, cols)
    y0 = r * cell + 16
    x0 = c * cell + 16
    size = 128
    region = sheet[y0:y0 + size, x0:x0 + size]
    alpha = icon[..., 3:4].astype(np.float32) / 255.0
    tint = np.array([120, 230, 255], dtype=np.float32)
    region[..., :3] = (icon[..., :3].astype(np.float32) * alpha +
                       region[..., :3].astype(np.float32) * (1 - alpha)).astype(np.uint8)
    # Tint white icon toward cyan while preserving alpha coverage.
    region[..., :3] = (tint[None, None, :] * alpha +
                       region[..., :3].astype(np.float32) * (1 - alpha)).astype(np.uint8)

out = os.path.join(HERE, "ui_icons", "DIAG_contact_sheet.png")
gt.write_png_array(out, sheet[..., :3])
print(out)
