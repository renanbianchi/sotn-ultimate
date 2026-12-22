# SPDX-License-Identifier: AGPL-3.0-or-later
# SOTN Ultimate column learner: Underground Garden per-cell scores (helper).
# See README.md here for its
# inputs, what it writes and the hand additions after it.
"""Per 16x16 tile: which 4 of the 20 Saturn columns did Soldjermon drop?
For each cell, try every set of 4 dropped columns and score against his
cell (colour-mapped per room). Reports how exactly column dropping explains
his art. usage: percell.py ROOM SHEET_X SHEET_Y"""
import os
import sys
import argparse
_ap = argparse.ArgumentParser(description=__doc__.splitlines()[0] if __doc__ else None)
_ap.add_argument("--sheet", required=True, help="Soldjermon's sheet PNG (spriters-resource), never in the repo")
_ap.add_argument("--work", default=".", help="folder with the input renders; outputs go here")
_ap.add_argument("rest", nargs="*")
_A = _ap.parse_args()
SHEET = os.path.abspath(_A.sheet)
WORK = os.path.abspath(_A.work)
sys.argv = [sys.argv[0]] + _A.rest
os.chdir(WORK)
import itertools, json, sys
import numpy as np
from PIL import Image

room, sx, sy = int(sys.argv[1]), int(sys.argv[2]), int(sys.argv[3])
S = np.array(Image.open(SHEET).convert("RGBA")).astype(float)
bg = Image.open("sat_room%d_L2.png" % room).convert("RGBA")
fg = Image.open("sat_room%d_L0.png" % room).convert("RGBA")
sat = np.array(Image.alpha_composite(bg, fg)).astype(float)       # 256 x W*5/4
H, SW = sat.shape[:2]; W = SW * 4 // 5
his = S[sy:sy + H, sx:sx + W]                                     # room rows (sy = sheet y of room row 0)
hm = (his[..., 3] > 0) & (his[..., :3].sum(-1) < 750)

# per-room colour map his -> Saturn (least squares per channel, on a plain
# column-4 drop where both have art)
keep4 = [c for c in range(SW) if c % 5 != 4]
v = sat[:, keep4]
m = hm & (v[..., 3] > 0)
A = {}
for ch in range(3):
    x = his[..., ch][m]; y = v[..., ch][m]
    A[ch] = np.linalg.lstsq(np.vstack([x, np.ones_like(x)]).T, y, rcond=None)[0]
hisc = his.copy()
for ch in range(3):
    hisc[..., ch] = A[ch][0] * his[..., ch] + A[ch][1]

SETS = list(itertools.combinations(range(20), 4))
KEEPS = np.array([[c for c in range(20) if c not in s] for s in SETS])   # 4845 x 16

out = {}
scores = []
for cy in range(H // 16):
    for cx in range(W // 16):
        hb = hisc[cy * 16:(cy + 1) * 16, cx * 16:(cx + 1) * 16]
        mb = hm[cy * 16:(cy + 1) * 16, cx * 16:(cx + 1) * 16]
        if hb.shape[:2] != (16, 16) or mb.sum() < 24:
            continue
        sb = sat[cy * 16:(cy + 1) * 16, cx * 20:(cx + 1) * 20]
        if (sb[..., 3] > 0).sum() < 24:
            continue
        cand = sb[:, KEEPS]                       # 16 x 4845 x 16 x 4
        cand = cand.transpose(1, 0, 2, 3)         # 4845 x 16 x 16 x 4
        err = np.abs(cand[..., :3] - hb[None, ..., :3]).sum(-1)       # 4845 x 16 x 16
        alpha_bad = (cand[..., 3] > 0) != mb[None]
        e = np.where(mb[None] & (cand[..., 3] > 0), err, 0).sum((1, 2)) + 200 * alpha_bad.sum((1, 2))
        i = int(np.argmin(e))
        both = mb & (cand[i, ..., 3] > 0)
        exact = ((err[i] < 40) & both).sum() / max(1, both.sum())
        scores.append(exact)
        out["%d,%d" % (cy, cx)] = list(SETS[i])
scores = np.array(scores)
print("room %d: %d cells; pixels within tolerance per cell: mean %.3f, cells >=95%%: %.1f%%, >=99%%: %.1f%%"
      % (room, len(scores), scores.mean(), 100 * (scores >= .95).mean(), 100 * (scores >= .99).mean()))
json.dump(out, open("percell_room%d.json" % room, "w"))
