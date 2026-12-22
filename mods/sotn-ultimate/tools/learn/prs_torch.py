# SPDX-License-Identifier: AGPL-3.0-or-later
# SOTN Ultimate column learner: the tower's ram sconce (prs_deco_columns.txt image 7).
# See README.md here for its
# inputs, what it writes and the hand additions after it.
"""Learn, per Prison decoration image, which Saturn columns to keep (4 of
every 5 on average) so the narrowed sprite matches Soldjermon's sheet.
Writes deco_cols.json and mock PNGs."""
import os, sys, struct, json
import numpy as np
from PIL import Image
T = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
sys.path.insert(0, T)
import gdn_assets as ga
import prs_assets as pa
pa.DECO_COLUMNS = None  # learn from the Saturn placements, not nudged ones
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
sheet = np.asarray(Image.open(SHEET).convert("RGB")).astype(int)
SX, SY = 1564, -9   # tower: sheet x = room x + SX, sheet y = room y + SY
_bg = np.asarray(Image.open(os.path.join(HERE, "fin/final_room0_bg.png")).convert("RGBA")).copy()
_fg = np.asarray(Image.open(os.path.join(HERE, "fin/final_room0_fg.png")).convert("RGBA"))
_bg[_fg[..., 3] > 0] = _fg[_fg[..., 3] > 0]
OURBG = _bg[..., :3].astype(int)


def rgb(c):
    return ((c & 31) * 255 // 31, (c >> 5 & 31) * 255 // 31, (c >> 10 & 31) * 255 // 31)


def bgof(room):
    bg = np.asarray(Image.open(os.path.join(HERE, "fin/final_room%d_bg.png" % room)).convert("RGBA")).copy()
    fg = np.asarray(Image.open(os.path.join(HERE, "fin/final_room%d_fg.png" % room)).convert("RGBA"))
    bg[fg[..., 3] > 0] = fg[fg[..., 3] > 0]
    return bg[..., :3].astype(int)
# the torches' holders: the tower's ram-head sconce (frames 6-10: bank 16
# image 7 at (2, 0)) and the corridor's candelabra (frames 1-4: image 1 at
# (0, -25)); Saturn entity 0x01 (the candles; params 0x2000+ the item
# holders, 0x1000+ the corridor's candelabras)
variants = []
for room, img, cx, cy, frm, SXr, SYr, pick in (
        (0, 7, 2, 0, 6, 1564, -9, lambda p: p < 0x2000),
        (1, 1, 0, -25, 1, 274, 498, lambda p: True)):
    attr = next(a for a, x, y, i in st.frame(frames, frm) if i == img)
    w, h, rows = st.image(bank, img)
    idx = np.array(rows)
    col = np.array([rgb(pals[attr >> 8][i]) for i in range(16)])[idx]
    places = [e for e in pa.saturn_entities(room, {0x01: "B"}) if pick(e["params"])]
    variants.append(dict(pal=attr >> 8, img=img, cx=cx, cy=cy, w=w, h=h, idx=idx, col=col,
                         left=round((cx - w / 2) * 4 / 5), right=round((cx + w / 2) * 4 / 5),
                         SX=SXr, SY=SYr, BG=bgof(room), places=places))


def default_cols(w, nw):
    # saturn_sprites._pixels: column centres
    return [(2 * x + 1) * w // (2 * nw) for x in range(nw)]


def render(V, cols):
    idx = V["idx"][:, cols]
    return idx, V["col"][:, cols]


out, mocks = {}, []
NUDGE = {}
PX = {}
for vi, V in enumerate(variants):
    nw = V["right"] - V["left"]
    w, h = V["w"], V["h"]
    places = V["places"]; SX, SY, OURBG = V["SX"], V["SY"], V["BG"]
    # align each placement: search offsets around the expected spot
    dcols = default_cols(w, nw)
    crops, bgs = [], []
    for e in places:
        x0 = e["x"] + V["left"] + SX
        y0 = e["y"] + V["cy"] - h // 2 + SY
        di, dc = render(V, dcols)
        m = di > 0
        best = None
        for dy in range(-4, 5):
            for dx in range(-4, 5):
                c = sheet[y0 + dy:y0 + dy + h, x0 + dx:x0 + dx + nw]
                if c.shape[:2] != (h, nw):
                    continue
                err = np.abs(c - dc).sum(axis=2)[m].mean()
                if best is None or err < best[0]:
                    best = (err, dx, dy)
        err, dx, dy = best
        crops.append(sheet[y0 + dy:y0 + dy + h, x0 + dx - 0:x0 + dx + nw])
        bgs.append(OURBG[y0 + dy - SY:y0 + dy - SY + h, x0 + dx - SX:x0 + dx - SX + nw])
        print("variant %d img %d at (%d,%d): offset %d,%d err %.1f" % (vi, V["img"], e["x"], e["y"], dx, dy, err))
    # cost[j][c]: his output column j vs Saturn column c, over all placements
    # (opaque Saturn pixels against his; his pixels where Saturn is clear
    # are background and not scored, except a penalty when an opaque source
    # meets what looks like his background: covered by the colour error)
    cost = np.zeros((nw, w))
    op = V["idx"] > 0
    for cr, ob in zip(crops, bgs):
        # his pixel is sprite where it differs from our background there
        body = np.abs(cr - ob).sum(axis=2) > 90
        for c in range(w):
            d = np.abs(cr - V["col"][:, c][:, None, :]).sum(axis=2)  # h x nw
            cost[:, c] += (d * op[:, c][:, None]).sum(axis=0)
            # see-through where his sheet shows the sprite
            cost[:, c] += (300 * (body & ~op[:, c][:, None])).sum(axis=0)
    # DP: non-decreasing source columns; steps 1 or 2 free, 0 or 3 (a
    # figure nudged by a column) at a small cost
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
    c = int(np.argmin(D[nw - 1, w - 4:]) + w - 4)
    cols = [c]
    for j in range(nw - 1, 0, -1):
        c = B[j, c]; cols.append(int(c))
    cols = cols[::-1]
    dcost = sum(cost[j, c] for j, c in enumerate(dcols))
    lcost = sum(cost[j, c] for j, c in enumerate(cols))
    print("variant %d: %dx%d -> %d, default %.0f learned %.0f (%.0f%%)" % (vi, w, h, nw, dcost, lcost, 100 * lcost / max(dcost, 1)))
    out[V["img"]] = cols
    # his placement of each copy, with the learned columns: x nudge per slot
    li, lc = render(V, cols)
    for e in places:
        x0 = e["x"] + V["left"] + SX
        y0 = e["y"] + V["cy"] - h // 2 + SY
        best = None
        for dx in range(-3, 4):
            c = sheet[y0:y0 + h, x0 + dx:x0 + dx + nw]
            err = np.abs(c - lc).sum(axis=2)[li > 0].mean()
            if best is None or err < best[0]:
                best = (err, dx)
        NUDGE[(vi, e["slot"])] = best[1]
    # pixel touch-ups, agreed by every copy: his background where ours is
    # opaque -> clear; his colour unlike ours -> the nearest pixel of the
    # same Saturn image (rows +-2, columns +-3 of the kept one) if close
    hs, bs = [], []
    for e in places:
        x0 = e["x"] + V["left"] + NUDGE[(vi, e["slot"])]
        y0 = e["y"] + V["cy"] - h // 2
        hs.append(sheet[y0 + SY:y0 + SY + h, x0 + SX:x0 + SX + nw])
        bs.append(OURBG[y0:y0 + h, x0:x0 + nw])
    hs, bs = np.array(hs), np.array(bs)
    isbg = (np.abs(hs - bs).sum(axis=3) < 40).all(axis=0)
    issp = (np.abs(hs - bs).sum(axis=3) > 60).all(axis=0)
    havg = hs.mean(axis=0)
    spread = np.abs(hs - havg[None]).sum(axis=3).max(axis=0)
    pxs = []
    for y in range(h):
        for x in range(nw):
            c = cols[x]
            mine = li[y, x] > 0
            if mine and isbg[y, x]:
                pxs.append((y, x, None)); continue
            if not issp[y, x] or spread[y, x] > 40:
                continue
            if mine and np.abs(lc[y, x] - havg[y, x]).sum() < 60:
                continue
            best = None
            for sy in range(max(0, y - 2), min(h, y + 3)):
                for sx in range(max(0, c - 3), min(w, c + 4)):
                    if V["idx"][sy, sx] == 0: continue
                    d = np.abs(V["col"][sy, sx] - havg[y, x]).sum()
                    if best is None or d < best[0]:
                        best = (d, sy, sx)
            if best and best[0] < 45 and (not mine or best[0] + 30 < np.abs(lc[y, x] - havg[y, x]).sum()):
                pxs.append((y, x, (best[1], best[2])))
    PX[V["img"]] = pxs
    print("variant %d: %d pixel touch-ups (%d clears)" % (vi, len(pxs), sum(p[2] is None for p in pxs)))
    if False:
        for cr, ob in zip(crops[:2], bgs[:2]):
            body = np.abs(cr - ob).sum(axis=2) > 90
            print(" his  ", "".join("%x" % min(15, body[:, j].sum() // 4) for j in range(nw)))
            print(" ours ", "".join("%x" % min(15, op[:, c].sum() // 4) for c in cols))
            print(" bars ", "".join("|" if (ob[:, j, 0] > 120).sum() > 3 else "." for j in range(nw)))
    # mock: default / learned / his, over his background (first placement)
    cr = crops[0]
    tiles = []
    for cs in (dcols, cols):
        di, dc = render(V, cs)
        t = cr.copy(); t[di > 0] = dc[di > 0]; tiles.append(t)
    tiles.append(cr)
    mocks.append(tiles)
json.dump(out, open(os.path.join(HERE, "torch_cols.json"), "w"))

json.dump(PX, open(os.path.join(HERE, "torch_px.json"), "w"))
print("nudges", sorted(NUDGE.items()))
# one mock image: rows = variants, columns = ours now / learned / his, x4
S, PAD = 4, 8
W = sum(0 for _ in [0]) + max(sum(t.shape[1] for t in m) + PAD * 2 for m in mocks) * S + 3 * PAD * S
H = sum(m[0].shape[0] * S + PAD * S for m in mocks)
img = np.full((H, W, 3), 40, np.uint8)
y = 0
for m in mocks:
    x = 0
    for t in m:
        big = np.kron(t, np.ones((S, S, 1))).astype(np.uint8)
        img[y:y + big.shape[0], x:x + big.shape[1]] = big
        x += big.shape[1] + PAD * S
    y += m[0].shape[0] * S + PAD * S
Image.fromarray(img).save(os.path.join(HERE, "mock_torch.png"))
print("saved")
