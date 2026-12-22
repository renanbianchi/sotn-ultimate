# SPDX-License-Identifier: AGPL-3.0-or-later
# SOTN Ultimate column learner: the candelabra, cage and short stand (prs_deco_columns.txt images 1, 3, 6).
# See README.md here for its
# inputs, what it writes and the hand additions after it.
"""Learn the Prison candles' columns (bank 16: flames, candelabra, cage, ram
sconce, glow layer, short stand) from Soldjermon's animation blocks:
4 rows x 4 frames per candle type. Writes flame_cols.json, flame_mock.png"""
import os, sys, json
import numpy as np
from PIL import Image
T = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
sys.path.insert(0, T)
import gdn_assets as ga
import prs_assets as pa
import argparse
_ap = argparse.ArgumentParser(description=__doc__.splitlines()[0] if __doc__ else None)
_ap.add_argument("--sheet", required=True, help="Soldjermon's sheet PNG (spriters-resource), never in the repo")
_ap.add_argument("--work", default=".", help="folder with the input renders; outputs go here")
_ap.add_argument("rest", nargs="*")
_A = _ap.parse_args()
SHEET = os.path.abspath(_A.sheet)
WORK = os.path.abspath(_A.work)
sys.argv = [sys.argv[0]] + _A.rest
HERE = WORK
st = ga.SaturnStage(pa.PRG, pa.CHR, os.path.join(ga.SAT, "0.BIN"))
bank, frames = pa.SAT_BANK16
pals = st.palettes(bank)
sheet = np.pad(np.asarray(Image.open(SHEET).convert("RGBA")).astype(int), ((0, 100), (0, 100), (0, 0)))
rgb = lambda c: ((c & 31) * 255 // 31, (c >> 5 & 31) * 255 // 31, (c >> 10 & 31) * 255 // 31)

# cells: (frame, x0, y0, x1, y1); rows at y, columns at x (pitch 30)
CELLS = []
for ys, xs, fr in (((755, 819, 883, 947), (286, 316, 346, 376), (1, 2, 3, 4)),
                   ((757, 821, 885, 950), (1570, 1600, 1630, 1660), (6, 7, 8, 9))):
    for r, y in enumerate(ys):
        for x, f in zip(xs, fr):
            CELLS.append((f, r, x - 2, y - 4, x + 30, y + 58))
# the loose short stand (frame 5, image 6)
CELLS.append((5, 0, 498, 745, 520, 790))

IMG = {}
def image(img):
    if img not in IMG:
        w, h, rows = st.image(bank, img)
        IMG[img] = (w, h, np.array(rows))
    return IMG[img]

def layers(f):
    """the frame's parts, top first (the Saturn draws the last on top)"""
    out = []
    for attr, cx, cy, img in st.frame(frames, f)[::-1]:
        w, h, idx = image(img)
        pal = np.array([rgb(c) for c in pals[attr >> 8]])
        out.append(dict(img=img, cx=cx, cy=cy, w=w, h=h, idx=idx, col=pal[idx], pal=pal,
                        nw=max(1, round((cx + w / 2) * 4 / 5) - round((cx - w / 2) * 4 / 5)),
                        left=round((cx - w / 2) * 4 / 5), top=cy - h // 2))
    return out

def even(w, nw):
    return [(2 * x + 1) * w // (2 * nw) for x in range(nw)]

def render(L, cols, W=64, H=120, ox=32, oy=80):
    """PSX-size render of the frame with given columns per image -> (rgb, owner, srccol)"""
    out = np.zeros((H, W, 3), int); own = np.full((H, W), -1); src = np.full((H, W), -1)
    for li in range(len(L) - 1, -1, -1):   # bottom first
        l = L[li]; cs = cols[l["img"]]
        for j, c in enumerate(cs):
            if c < 0 or c >= l["w"]:
                continue
            X = ox + l["left"] + j
            for y in range(l["h"]):
                if l["idx"][y, c]:
                    Y = oy + l["top"] + y
                    out[Y, X] = l["col"][y, c]; own[Y, X] = li; src[Y, X] = c
    return out, own, src

# 1. place each cell's frame with the even columns
place = []
for f, r, x0, y0, x1, y1 in CELLS:
    L = layers(f)
    cols = {l["img"]: even(l["w"], l["nw"]) for l in L}
    img, own, _ = render(L, cols)
    ys, xs = np.nonzero(own >= 0)
    by0, by1, bx0, bx1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
    patch, pown = img[by0:by1, bx0:bx1], own[by0:by1, bx0:bx1]
    cell = sheet[y0:y1, x0:x1]
    best = None
    for dy in range(0, cell.shape[0] - patch.shape[0] + 1):
        for dx in range(0, cell.shape[1] - patch.shape[1] + 1):
            c = cell[dy:dy + patch.shape[0], dx:dx + patch.shape[1]]
            m = (pown >= 0) & (c[..., 3] > 0)
            e = np.abs(c[..., :3] - patch).sum(axis=2)[pown >= 0].mean() + 400 * (1 - m[pown >= 0].mean())
            if best is None or e < best[0]:
                best = (e, dx, dy)
    e, dx, dy = best
    # sheet coords of render origin
    sx, sy = x0 + dx - bx0, y0 + dy - by0
    place.append((f, r, L, sx, sy))
    print("frame %d row %d: err %.1f at %d,%d" % (f, r, e, sx, sy))

# 2. per image, cost[j][c] over every placement where it is the visible layer
# (visibility from the even render); transparent Saturn pixels cost when his
# pixel is one of the image's own colours
imgs = sorted({l["img"] for _, _, L, _, _ in place for l in L})
learned = {}
for im_ in ([] if os.path.exists(os.path.join(HERE, 'flame_cols.json')) else imgs):
    w, h, idx = image(im_)
    cost = None
    for f, r, L, sx, sy in place:
        li = next((i for i, l in enumerate(L) if l["img"] == im_), None)
        if li is None:
            continue
        l = L[li]; nw = l["nw"]
        if cost is None:
            cost = np.zeros((nw + 0, w))
        cols = {k["img"]: even(k["w"], k["nw"]) for k in L}
        _, own, _ = render(L, cols)
        for j in range(nw):
            X = 32 + l["left"] + j
            for y in range(h):
                Y = 80 + l["top"] + y
                # covered by a layer above at this spot: skip
                if own[Y, X] >= 0 and own[Y, X] < li:
                    continue
                hp = sheet[sy + Y, sx + X]
                if hp[3] == 0:
                    his = None
                else:
                    his = hp[:3]
                for c in range(w):
                    v = idx[y, c]
                    if v:
                        cost[j, c] += 600 if his is None else np.abs(his - l["col"][y, c]).sum()
                    elif his is not None:
                        d = np.abs(l["pal"][1:] - his).sum(axis=1).min()
                        if d < 12:
                            cost[j, c] += 150
    nw = cost.shape[0]
    INF = 1e18
    STEP = {1: 0, 2: 0, 0: 400, 3: 400}
    D = np.full((nw, w), INF); B = np.zeros((nw, w), int)
    for c in range(0, 4):
        D[0, c] = cost[0, c]
    for j in range(1, nw):
        for c in range(w):
            for s, pen in STEP.items():
                if c - s >= 0 and D[j - 1, c - s] + cost[j, c] + pen < D[j, c]:
                    D[j, c] = D[j - 1, c - s] + cost[j, c] + pen; B[j, c] = c - s
    c = int(np.argmin(D[nw - 1, max(0, w - 4):]) + max(0, w - 4))
    cols = [c]
    for j in range(nw - 1, 0, -1):
        c = int(B[j, c]); cols.append(c)
    cols = cols[::-1]
    dc = sum(cost[j, c] for j, c in enumerate(even(w, nw)))
    lc = sum(cost[j, c] for j, c in enumerate(cols))
    print("image %d %dx%d -> %d: even %.0f learned %.0f (%.0f%%) %s" % (im_, w, h, nw, dc, lc, 100 * lc / max(dc, 1), cols))
    learned[im_] = cols
if learned: json.dump(learned, open(os.path.join(HERE, "flame_cols.json"), "w"))
learned = {int(k): v for k, v in json.load(open(os.path.join(HERE, "flame_cols.json"))).items()}

# 3. mock: rows 0 and 3 of each block: even | learned | his, tight crops
S = 6; tiles = []
for f, r, L, sx, sy in place:
    if r not in (0, 3):
        continue
    ev = {l["img"]: even(l["w"], l["nw"]) for l in L}
    le = {l["img"]: learned[l["img"]] for l in L}
    img0, own0, _ = render(L, ev)
    ys, xs = np.nonzero(own0 >= 0)
    y0, y1, x0, x1 = ys.min() - 2, ys.max() + 3, xs.min() - 3, xs.max() + 4
    his = sheet[sy + y0:sy + y1, sx + x0:sx + x1]
    hisrgb = np.where(his[..., 3:] > 0, his[..., :3], 255)
    row = []
    for cs in (ev, le):
        img, own, _ = render(L, cs)
        t = hisrgb.copy(); o = own[y0:y1, x0:x1] >= 0; t[o] = img[y0:y1, x0:x1][o]; row.append(t)
    row.append(hisrgb)
    tiles.append(np.concatenate([np.pad(t, ((0, 0), (0, 3), (0, 0)), constant_values=40) for t in row], axis=1))
hmax = max(t.shape[0] for t in tiles); wmax = max(t.shape[1] for t in tiles)
tiles = [np.pad(t, ((0, hmax - t.shape[0] + 4), (0, wmax - t.shape[1] + 8), (0, 0)), constant_values=40) for t in tiles]
grid = [np.concatenate(tiles[i:i + 4], axis=1) for i in range(0, 16, 4)]
out = np.concatenate(grid, axis=0)
Image.fromarray(np.kron(out, np.ones((S, S, 1))).astype(np.uint8)).save(os.path.join(HERE, "flame_mock.png"))
print("saved", out.shape)
