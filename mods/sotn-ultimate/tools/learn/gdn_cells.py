# SPDX-License-Identifier: AGPL-3.0-or-later
# SOTN Ultimate column learner: Underground Garden per-tile cells (gdn_cells.txt).
# See README.md here for its
# inputs, what it writes and the hand additions after it.
"""Learn Soldjermon's per-tile column drops + touch-ups from his sheet;
write gdn_cells.txt (numbers only: which Saturn pixel each PS1 pixel shows).
Cases: (room, layers, sheet x, sheet row of saturn row 0, saturn rows covered)"""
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
import itertools
import numpy as np
from PIL import Image
from scipy import ndimage
R = 3
import sys
MARGIN = float(sys.argv[1]) if len(sys.argv) > 1 else 300
S = np.array(Image.open(SHEET).convert("RGBA")).astype(float)
SETS = list(itertools.combinations(range(20), 4))
KEEPS = np.array([[c for c in range(20) if c not in s] for s in SETS])
# (the cave background: his is the plain column-3 drop, nothing to learn;
# the cave rocks' touch-ups made ~50 new tiles for 0.7% of their pixels)
CASES = [(1, (0, 2), 2586, 769, None, 4, True), (3, (0, 2), 3618, 769, None, 4, True),
         (0, (0,), 273, 1270 - 12, (12, 500), 4, False)]
lines = []; stats = []
def load(room, L):
    return np.array(Image.open("sat_room%d_L%d.png" % (room, L)).convert("RGBA")).astype(float)
def phase1(room, layers, sx, sy0, rows, ph, touches):
    lay = {L: load(room, L) for L in layers}
    if len(layers) == 2:
        sat = np.array(Image.alpha_composite(Image.open("sat_room%d_L2.png" % room).convert("RGBA"),
                                             Image.open("sat_room%d_L0.png" % room).convert("RGBA"))).astype(float)
    else:
        sat = lay[layers[0]]
    H, SW = sat.shape[:2]; W = SW * 4 // 5
    r0, r1 = rows or (0, H)
    his = np.zeros((H, W, 4)); his[r0:r1] = S[sy0 + r0:sy0 + r1, sx:sx + W]
    valid = np.zeros((H, W), bool); valid[r0:r1] = True
    hm = (his[..., 3] > 0) & (his[..., :3].sum(-1) < 750)
    keep_d = [c for c in range(SW) if c % 5 != ph]
    v = sat[:, keep_d]; m = hm & (v[..., 3] > 0)
    hisc = his.copy()
    for ch in range(3):
        a = np.linalg.lstsq(np.vstack([his[..., ch][m], np.ones(m.sum())]).T, v[..., ch][m], rcond=None)[0]
        hisc[..., ch] = a[0] * his[..., ch] + a[1]
    cells = {}; STATE = {'cells': cells}
    for cy in range(H // 16):
        if not valid[cy * 16:(cy + 1) * 16, 0].all():
            continue
        for cx in range(W // 16):
            hb = hisc[cy*16:cy*16+16, cx*16:cx*16+16]; mb = hm[cy*16:cy*16+16, cx*16:cx*16+16]
            sb = sat[cy*16:cy*16+16, cx*20:cx*20+20]
            if mb.sum() < 24 or (sb[..., 3] > 0).sum() < 24:
                continue
            cand = sb[:, KEEPS].transpose(1, 0, 2, 3)
            err = np.abs(cand[..., :3] - hb[None, ..., :3]).sum(-1)
            e = np.where(mb[None] & (cand[..., 3] > 0), err, 0).sum((1, 2)) + 200 * ((cand[..., 3] > 0) != mb[None]).sum((1, 2))
            key = sb.astype(np.uint8).tobytes()
            if len(layers) == 2:   # per layer, so a tile shared by both rooms' layers stays shared
                key = b"".join(lay[L][cy*16:cy*16+16, cx*20:cx*20+20].astype(np.uint8).tobytes() for L in layers)
            GROUPS.setdefault((room if room == 0 else 'gh', layers, key), []).append((STATE, (cy, cx), e.astype(np.float32)))
    STATE.update(locals()); return STATE
GROUPS = {}
STATES = [phase1(*c) for c in CASES]
for (g, layers, key), members in GROUPS.items():
    ph = 4 if g == 'gh' or layers == (0,) else 3
    dflt = SETS.index(tuple(c for c in range(20) if c % 5 == ph))
    e = sum(m[2] for m in members)
    i = int(np.argmin(e))
    if e[dflt] <= e[i] + (MARGIN if g == "gh" else 1500) * len(members):
        i = dflt
    for st, cell, _ in members:
        st['cells'][cell] = SETS[i]
def phase2(st):
    globals().update(st)
    # narrowed per layer, and source column per output pixel
    srcx = np.zeros((H, W), int)
    for cy in range(H // 16):
        for cx in range(W // 16):
            d = cells.get((cy, cx), tuple(c for c in range(20) if c % 5 == ph))
            k = [c for c in range(20) if c not in d]
            srcx[cy*16:cy*16+16, cx*16:cx*16+16] = cx * 20 + np.array(k)[None, :]
    yy = np.arange(H)[:, None].repeat(W, 1)
    base = sat[yy, srcx]; basel = {L: lay[L][yy, srcx] for L in layers}
    # touch-ups
    touch = {}   # (Y,X) -> (srcY, srcX, layer) ; layer None = new-colour pick
    for Y, X in zip(*np.nonzero(hm & valid)):
        p = base[Y, X]; h = hisc[Y, X, :3]
        if p[3] > 0 and np.abs(p[:3] - h).sum() < 40:
            continue
        sc = srcx[Y, X]
        y0, x0 = max(0, Y - R), max(0, sc - R)
        win = sat[y0:Y + R + 1, x0:sc + R + 1]
        d = np.abs(win[..., :3] - h).sum(-1) + np.where(win[..., 3] > 0, 0, 1e9)
        j = np.unravel_index(np.argmin(d), d.shape)
        if d[j] < 40:
            touch[(Y, X)] = (y0 + j[0], x0 + j[1])
        elif p[3] > 0:
            cy, cx = Y // 16, X // 16
            blk = sat[cy*16:cy*16+16, cx*20:cx*20+20]
            dd = np.abs(blk[..., :3] - h).sum(-1) + np.where(blk[..., 3] > 0, 0, 1e9)
            j = np.unravel_index(np.argmin(dd), dd.shape)
            touch[(Y, X)] = (cy * 16 + j[0], cx * 20 + j[1])
    mask = np.zeros((H, W), bool)
    if not touches: touch = {}
    for (Y, X) in touch: mask[Y, X] = True
    lab, n = ndimage.label(ndimage.binary_dilation(mask, iterations=2))
    sizes = ndimage.sum(mask, lab, range(1, n + 1))
    big = np.isin(lab, 1 + np.nonzero(sizes > 120)[0])
    out = base.copy(); outl = {L: basel[L].copy() for L in layers}
    npx = 0
    for (Y, X), (sy, sxx) in sorted(touch.items()):
        if big[Y, X]: continue
        if len(layers) == 2:
            L = 0 if lay[0][sy, sxx, 3] > 0 else 2
            lines.append("px %d %d %d %d %d %d" % (room, L, Y, X, sy, sxx))
            outl[L][Y, X] = lay[L][sy, sxx]
            if L == 2 and basel[0][Y, X, 3] > 0:
                lines.append("px %d 0 %d %d - -" % (room, Y, X)); outl[0][Y, X] = 0
        else:
            lines.append("px %d %d %d %d %d %d" % (room, layers[0], Y, X, sy, sxx))
            outl[layers[0]][Y, X] = lay[layers[0]][sy, sxx]
        npx += 1
    for (cy, cx), d in sorted(cells.items()):
        if d == tuple(c for c in range(20) if c % 5 == ph) and room == 0: continue
        for L in layers:
            lines.insert(0, "cell %d %d %d %d %d %d %d %d" % ((room, L, cy, cx) + tuple(d)))
    # simulate result and score
    if len(layers) == 2:
        sim = np.array(Image.alpha_composite(Image.fromarray(outl[2].astype(np.uint8)),
                                             Image.fromarray(outl[0].astype(np.uint8)))).astype(float)
    else:
        sim = outl[layers[0]]
    def score(img):
        both = hm & valid & (img[..., 3] > 0)
        return (np.abs(img[..., :3] - hisc[..., :3]).sum(-1)[both] < 40).mean()
    Image.fromarray(sim.astype(np.uint8)).save("cells_sim_room%d_%s.png" % (room, "".join(map(str, layers))))
    stats.append("room %d layers %s: %d cells learned (%d non-default), %d touch px; match %.4f -> %.4f"
                 % (room, layers, len(cells), sum(d != tuple(c for c in range(20) if c % 5 == ph) for d in cells.values()),
                    npx, score(base), score(sim)))
    print(stats[-1], flush=True)
for st in STATES:
    phase2(st)
hdr = ["# Underground Garden: per-tile narrowing + touch-ups, after Soldjermon's",
       "# PS1-proportioned rip (spriters-resource). Numbers only: which pixel of",
       "# the author's own Saturn disc each PS1 pixel shows (see column_table in",
       "# tools/saturn/assets/src/psx_stage.rs). Generated; lines: cell R L cy cx a b c d / px R L y x sy sx"]
open("gdn_cells.txt", "w").write("\n".join(hdr + lines) + "\n")
print(len(lines), "lines")
