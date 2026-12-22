# SPDX-License-Identifier: AGPL-3.0-or-later
# SOTN Ultimate column learner: the author's redrawn Garden pillar (gdn_pillar_edit.txt).
# See README.md here for its
# inputs, what it writes and the hand additions after it.
"""The author's pillar edit (PNG, pillar 1 at room (48, 53)) as converter
pixel sources: each drawn pixel -> the nearest Saturn background pixel of
the same colour. Leaves (green) and red specks are left out."""
import numpy as np
import os, sys
WORK = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else '.')
from PIL import Image
u = np.array(Image.open(os.path.join(WORK, "pillar.png")).convert("RGBA")).astype(int)
sat = np.array(Image.open(os.path.join(WORK, "sat_room2_L2.png")).convert("RGBA")).astype(int)
X0, Y0 = 48, 53
H, W = u.shape[:2]
opq = sat[..., 3] > 0
lines, miss, skip = [], 0, 0
for y in range(H):
    for x in range(W):
        p = u[y, x]
        if p[3] < 255: continue
        r, g, b = p[:3]
        if (g > r + 8 and g >= b) or (r > 90 and g < 40): skip += 1; continue
        Y, X = Y0 + y, X0 + x
        best = None
        for d in range(0, 40):
            ys = range(max(0, Y - d), min(256, Y + d + 1))
            cx = int(X * 5 / 4)
            xs = range(max(0, cx - d), min(320, cx + d + 1))
            for sy in ys:
                for sx in xs:
                    if max(abs(sy - Y), abs(sx - cx)) != d: continue
                    if opq[sy, sx] and (np.abs(sat[sy, sx, :3] - p[:3]) <= 4).all():
                        best = (sy, sx); break
                if best: break
            if best: break
        if not best:
            # (no exact colour: the nearest colour in the pillar's art near by)
            cx = int(X * 5 / 4)
            y0, y1, x0, x1 = max(0, Y - 40), min(256, Y + 41), max(0, cx - 40), min(320, cx + 41)
            win = sat[y0:y1, x0:x1]
            d = np.abs(win[..., :3] - p[:3]).sum(-1) + np.where(win[..., 3] > 0, 0, 10 ** 6)
            j = np.unravel_index(np.argmin(d), d.shape)
            best = (y0 + j[0], x0 + j[1]); miss += 1
        lines.append("px 2 2 %d %d %d %d" % (Y, X, best[0], best[1]))
hdr = ["# Garden room 2's outer pillar as the author drew it (2026-12-12): each",
       "# PS1 pixel's source pixel on the Saturn disc (numbers only; pillar 4 is",
       "# pillar 1 copied by gdn_assets PILLAR_V5). Generated."]
open(os.path.join(WORK, "gdn_pillar_edit.txt"), "w").write("\n".join(hdr + lines) + "\n")
print("pixels", len(lines), "nearest colour", miss, "left out", skip)
