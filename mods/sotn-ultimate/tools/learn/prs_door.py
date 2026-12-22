# SPDX-License-Identifier: AGPL-3.0-or-later
"""SOTN Ultimate column learner: the Cursed Prison's sinking block (bank 19
image 0), its floor plate (image 1) and the item holder (bank 16 image 10),
from Soldjermon's loose sprites on his Cursed Prison sheet. Prints, per
image, the Saturn columns his sprite keeps (an exact match: 0 mismatches
expected) for prs_assets.py (COLUMN_KEEP of SWITCH images 0 and 1) and
prs_deco_columns.txt (image 10). Numbers only, from the author's own disc.
usage: prs_door.py --sheet SHEET.png"""
import argparse
import os
import sys
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import gdn_assets as ga  # noqa: E402
import prs_assets as pa  # noqa: E402

ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
ap.add_argument("--sheet", required=True, help="Soldjermon's Cursed Prison sheet (never in the repo)")
SHEET = np.asarray(Image.open(ap.parse_args().sheet).convert("RGBA")).astype(int)

# his loose sprites on the sheet: (bank, image, sheet y0, y1, x0, x1, Saturn
# content columns 0..16)
LOOSE = [(pa.SWITCH[0], 0, 794, 906, 1873, 1887, "sinking block"),
         (pa.SWITCH[0], 1, 794, 803, 1890, 1904, "floor plate"),
         (pa.SAT_BANK16[0], 10, 921, 953, 1873, 1887, "item holder")]
rgb = lambda c: ((c & 31) * 255 // 31, (c >> 5 & 31) * 255 // 31, (c >> 10 & 31) * 255 // 31)
st = ga.SaturnStage(pa.PRG, pa.CHR, os.path.join(ga.SAT, "0.BIN"))


def learn(rows, his, w):
    """his columns -> increasing Saturn columns with the fewest mismatches"""
    n, INF = len(his[0]), 1 << 30
    cost = [[sum(1 for y in range(len(his)) if (his[y][j] if his[y][j] != "." else "0") != "%x" % rows[y][c])
             for c in range(w)] for j in range(n)]
    D = [[INF] * w for _ in range(n)]
    B = [[0] * w for _ in range(n)]
    D[0] = cost[0][:]
    for j in range(1, n):
        for c in range(w):
            for p in range(c):
                if D[j - 1][p] + cost[j][c] < D[j][c]:
                    D[j][c], B[j][c] = D[j - 1][p] + cost[j][c], p
    c = min(range(w), key=lambda c: D[n - 1][c])
    best, cols = D[n - 1][c], [c]
    for j in range(n - 1, 0, -1):
        c = B[j][c]
        cols.append(c)
    return cols[::-1], best


for bank, img, y0, y1, x0, x1, name in LOOSE:
    w, h, rows = st.image(bank, img)
    # the palette the game draws it with (the item holder: its frame 0x0C's)
    p = 0 if bank == pa.SWITCH[0] else st.frame(pa.SAT_BANK16[1], 0x0C)[0][0] >> 8
    pal = np.array([rgb(c) for c in st.palettes(bank)[p]])
    reg = SHEET[y0:y1, x0:x1]
    his = [["." if p[3] == 0 else "%x" % np.abs(pal - p[:3]).sum(axis=1).argmin() for p in r] for r in reg]
    content = max(x for x in range(w) if any(r[x] for r in rows)) + 1
    cols, miss = learn(rows, his, content)
    print("%s (bank %X image %d): columns %s, %d mismatches of %d" % (
        name, bank, img, " ".join(map(str, cols)), miss, len(his) * len(his[0])))
