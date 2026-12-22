#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""SOTN Ultimate: the Saturn coat's (RIC2.BIN) stairs leg frames, as
gen_ric_stair_legs.py makes the PS1 coat's (2026-12-08, mock
iterations; game_mod.h MOD_RIC_STAIR_LEGS). Called by build_ric2.py with the
coat's own idle and stances (its sheet's art, composed by
gen_ric_stairs.compose); writes nothing itself. Pixel positions are the
coat stances' (frame 211 at (-7, -20), 212 at (-10, -20), 20/24 x 44).

Facing up (front foot k px up, 1..7): the stance's own leg, the knee down
half the drop (a bent leg lowering: the knee drops less than the foot; it
"sat too low", and knees don't stretch), the shin longer by the rest in its
own shading rows, the thigh over the knee in the shin's shading, 1 px seams
to the coat filled. Facing down (back foot k px up): 1..5 the idle with its
back boot k px up under the coat, both boots the stance's own ("keep the
stance's original boots"), 6, 7 the stance's back boot 2, 1 px down. Both
stance boots' thin necks 1 px wider ("too thin")."""
import numpy as np

idle = None  # the coat's idle part (coat_legs sets it)

BOOT = set(range(8, 14))

def place(dst, dl, dt, src, sl, st_, cond=lambda v, y, x: True, dy=0, dx=0, under=False):
    for y in range(src.shape[0]):
        for x in range(src.shape[1]):
            v = src[y, x]
            if not v or not cond(v, y, x):
                continue
            ty, tx = y + st_ - dt + dy, x + sl - dl + dx
            if 0 <= ty < dst.shape[0] and 0 <= tx < dst.shape[1] and not (under and dst[ty, tx]):
                dst[ty, tx] = v

def canvas(base):
    img, l, t = base
    O = np.zeros((img.shape[0] + 4, img.shape[1] + 8), np.uint8)
    O[:img.shape[0], 4:4 + img.shape[1]] = img
    return O, l - 4, t

# idle boots: front = x >= 14 (idle coords), back = x <= 5; hem row ~36
def idle_boot_raised(front, k):
    """the idle with one boot k px up, its top tucked under the coat"""
    img, l, t = idle
    O, ol, ot = canvas(idle)
    is_boot = lambda v, y, x: v in BOOT and y >= 35 and ((x >= 13) if front else (x <= 5))
    # remove that boot
    for y in range(img.shape[0]):
        for x in range(img.shape[1]):
            if is_boot(img[y, x], y, x):
                O[y + t - ot, x + l - ol] = 0
    # boot k up, drawn only below the coat (empty pixels)
    place(O, ol, ot, img, l, t, is_boot, dy=-k, under=True)
    return O, ol, ot

KNEE_ROWS = 25  # facing up: the coat over the raised knee, rows 22-24; the shin from 25

def stance_moved(st, front, m):
    """the stance with its raised boot m px down. Facing up, the knee only
    comes down half that (a bent leg lowering: the knee drops less than the
    foot; it dropped as far and sat too low, 2026-12-08), the shin
    under it longer by the rest; the thigh over the knee in the coat's shin
    shading"""
    img, l, t = st
    O, ol, ot = canvas(st)
    H, W = img.shape
    if not front:   # facing down: the back boot, x <= 5, rows 28+
        reg = lambda y, x: x <= 5 and y >= 28 and img[y, x] in BOOT
        for y in range(H):
            for x in range(W):
                if img[y, x] and reg(y, x):
                    O[y + t - ot, x + l - ol] = 0
        place(O, ol, ot, img, l, t, lambda v, y, x: reg(y, x), dy=m)
        return O, ol, ot
    reg = lambda y, x: x >= 12 and y >= 22
    mk = m // 2            # the knee's drop
    for y in range(H):
        for x in range(W):
            if img[y, x] and reg(y, x):
                O[y + t - ot, x + l - ol] = 0
    cx = lambda x: x + l - ol
    cy = lambda y: y + t - ot
    # the knee (rows 22-23) mk down; the shin and boot (24+) m down
    place(O, ol, ot, img, l, t, lambda v, y, x: reg(y, x) and y < KNEE_ROWS, dy=mk)
    place(O, ol, ot, img, l, t, lambda v, y, x: reg(y, x) and y >= KNEE_ROWS, dy=m)
    # the shin's added length: its own shading rows (25, 26) alternating
    # (its right pixel dropped: 1 px thinner than the knee)
    for i in range(m - mk):
        src = 25 + (i % 2)
        xs = [x for x in range(W) if img[src, x] and reg(src, x) and img[src, x] not in BOOT]
        for x in xs:  # (full width: thinner, its right edge notched)
            O[cy(KNEE_ROWS + mk + i), cx(x)] = img[src, x]
    # the thigh over the knee: rows 22.. 22 + mk, the shin's shading, 1 px
    # narrower than the shin (its right column off: the knee stands out
    # under it, not one thick block up to his hand, 2026-12-08)
    for i in range(mk):
        xs = [x for x in range(W) if img[26, x] and reg(26, x) and img[26, x] not in BOOT]
        for x in xs[:-1]:
            if not O[cy(22 + i), cx(x)]:
                O[cy(22 + i), cx(x)] = img[26, x]
    # over the knee's right side (wider than the thigh) up to the hand /
    # coat: the thigh's lighter shading (2026-12-08: gaps by the knee)
    # (only as far right as the shin: the knee's right side over its full
    # width made one tall block up to his hand, 2026-12-08)
    shin_r = max(x for x in range(W) if img[26, x] and reg(26, x) and img[26, x] not in BOOT)
    for x in range(shin_r):
        if not any(img[y, x] and reg(y, x) for y in range(22, KNEE_ROWS)):
            continue
        for y in range(cy(22), cy(22 + mk)):
            if not O[y, cx(x)]:
                O[y, cx(x)] = 3
    # 1 px seams left between the coat and the thigh / the longer shin
    # (2026-12-08: "fill the gaps"): the shin's dark edge
    for y in range(cy(22), cy(KNEE_ROWS + m + 3)):
        for x in range(cx(11), O.shape[1] - 1):
            if not O[y, x] and O[y, x - 1] and O[y, x + 1]:
                O[y, x] = 2
    return O, ol, ot

def boots(img, l, t):
    """the boot components (BOOT pixels from frame y 5 down): {side: set}"""
    H, W = img.shape
    seen = set(); out = {}
    for y in range(H):
        for x in range(W):
            if (y, x) in seen or img[y, x] not in BOOT or y + t < 5:
                continue
            comp = set(); st_ = [(y, x)]
            while st_:
                a, b = st_.pop()
                if (a, b) in comp or not (0 <= a < H and 0 <= b < W) or img[a, b] not in BOOT or a + t < 5:
                    continue
                comp.add((a, b)); st_ += [(a + 1, b), (a - 1, b), (a, b + 1), (a, b - 1)]
            seen |= comp
            if len(comp) < 10:
                continue
            side = "front" if sum(b for a, b in comp) / len(comp) + l > 0 else "back"
            if side not in out or len(comp) > len(out[side]):
                out[side] = comp
    return out
def idle_boots(c, srcp):
    """the frame's boots replaced by srcp's (shape and colours),
    sole and toe on the same pixels"""
    img, l, t = c
    O = img.copy()
    SB = boots(*srcp)
    for side, comp in boots(img, l, t).items():
        src = SB[side]
        for a, b in comp:
            O[a, b] = 0
        dy = max(a for a, b in comp) - max(a for a, b in src) + (srcp[2] - t)
        dx = max(b for a, b in comp) - max(b for a, b in src) + (srcp[1] - l)
        dy = max(a for a, b in comp) + t - (max(a for a, b in src) + srcp[2])
        dx = max(b for a, b in comp) + l - (max(b for a, b in src) + srcp[1])
        # (x: the shafts' tops line up, where the boot meets the leg)
        def topc(cs):
            y0 = min(a for a, b in cs)
            xs = [b for a, b in cs if a <= y0 + 1]
            return (min(xs) + max(xs)) / 2
        dx = int(round(topc(comp) + l - (topc(src) + srcp[1])))
        for a, b in src:
            ty, tx = a + srcp[2] + dy - t, b + srcp[1] + dx - l
            if 0 <= ty < O.shape[0] and 0 <= tx < O.shape[1]:
                O[ty, tx] = srcp[0][a, b]
        # the shaft up to the leg above it (the idle's boot is shorter)
        cols = {}
        for a, b in src:
            ty, tx = a + srcp[2] + dy - t, b + srcp[1] + dx - l
            if 0 <= tx < O.shape[1] and (tx not in cols or ty < cols[tx]):
                cols[tx] = ty
        for tx, ty in cols.items():
            gap = 0
            while ty - gap - 1 >= 0 and not O[ty - gap - 1, tx]:
                gap += 1
            if 0 < gap <= 4 and ty - gap - 1 >= 0 and ty - gap - 1 + t >= 8:
                for y in range(ty - gap, ty):
                    O[y, tx] = O[ty, tx]
    return O, l, t


def widen_up(img):
    """the facing-up stance's thin boot necks 1 px wider (in place)"""
    row = lambda y, a, b: "".join("%x" % v if v else "." for v in img[y][a:b])
    if row(36, 0, 4) == "8dd8":
        return img  # (done)
    assert row(36, 0, 4) == ".8d8" and row(37, 0, 4) == ".8d8", (row(36, 0, 4), row(37, 0, 4))
    assert row(32, 12, 16) == "8dd.", row(32, 12, 16)
    for y in (36, 37):
        img[y][0:4] = [8, 0xD, 0xD, 8]
    img[32][15] = 8
    return img


def crop(c):
    img, l, t = c
    ys, xs = np.nonzero(img)
    img = img[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
    pad = -img.shape[1] % 4
    if pad:
        img = np.pad(img, ((0, 0), (0, pad)))
    return img, l + xs.min(), t + ys.min()


# the author's own pixel edits over the generated facing-up frames
# (2026-12-08, drawn on the exported sheet: the thigh sloping down and
# forward from the coat to a rounded knee, nothing under his hand, the
# shin reshaded; loose colour-swatch dots beside a frame left out):
# raise k -> [(x, y, colour)] in frame coordinates
UP_EDITS = {
    1: [(4, 0, 0), (5, 0, 0), (5, 1, 0), (6, 1, 0), (7, 1, 0), (5, 2, 0), (6, 2, 0), (7, 2, 0), (8, 2, 0), (5, 3, 0), (6, 3, 0), (7, 3, 0), (8, 3, 0), (3, 4, 7), (5, 4, 2), (6, 4, 0), (7, 4, 0), (8, 4, 0), (2, 5, 2), (3, 5, 7), (4, 5, 2), (6, 5, 2), (7, 5, 0), (8, 5, 0), (9, 5, 0), (10, 5, 0), (2, 6, 2), (3, 6, 2), (4, 6, 3), (5, 6, 4), (7, 6, 2), (8, 6, 0), (9, 6, 0), (10, 6, 0), (3, 7, 2), (4, 7, 3), (5, 7, 3), (6, 7, 4), (7, 7, 3), (8, 7, 2), (9, 7, 0), (10, 7, 0), (4, 8, 3), (5, 8, 3), (6, 8, 4), (7, 8, 4), (8, 8, 3), (9, 8, 5), (5, 9, 3), (6, 9, 3), (7, 9, 4), (8, 9, 4), (5, 10, 3), (6, 10, 3), (8, 10, 3), (9, 10, 4), (7, 11, 2), (5, 12, 0), (5, 13, 0)],
    2: [(4, 0, 0), (5, 0, 0), (5, 1, 0), (6, 1, 0), (7, 1, 0), (5, 2, 0), (6, 2, 0), (7, 2, 0), (8, 2, 0), (5, 3, 2), (6, 3, 0), (7, 3, 0), (8, 3, 0), (3, 4, 7), (7, 4, 0), (8, 4, 0), (2, 5, 2), (3, 5, 2), (4, 5, 3), (5, 5, 4), (7, 5, 2), (8, 5, 0), (9, 5, 0), (10, 5, 0), (3, 6, 2), (4, 6, 3), (5, 6, 3), (6, 6, 4), (8, 6, 2), (9, 6, 0), (10, 6, 0), (4, 7, 3), (5, 7, 3), (6, 7, 4), (7, 7, 4), (9, 7, 5), (10, 7, 0), (5, 8, 3), (6, 8, 3), (7, 8, 4), (8, 8, 4), (6, 9, 3), (9, 9, 4), (7, 10, 2), (8, 10, 3), (5, 11, 0), (5, 12, 0)],
    3: [(4, 0, 0), (5, 0, 0), (5, 1, 0), (6, 1, 0), (7, 1, 0), (5, 2, 0), (6, 2, 0), (7, 2, 0), (8, 2, 0), (3, 3, 7), (4, 3, 2), (5, 3, 2), (6, 3, 0), (7, 3, 0), (8, 3, 0), (4, 4, 3), (5, 4, 4), (7, 4, 0), (8, 4, 0), (9, 4, 0), (10, 4, 0), (3, 5, 2), (4, 5, 3), (5, 5, 3), (6, 5, 4), (7, 5, 2), (8, 5, 0), (9, 5, 0), (10, 5, 0), (4, 6, 2), (5, 6, 3), (6, 6, 4), (7, 6, 4), (9, 6, 0), (10, 6, 0), (5, 7, 3), (6, 7, 3), (7, 7, 4), (8, 7, 4), (9, 7, 5), (6, 8, 3), (9, 8, 4), (7, 9, 2), (8, 9, 3), (5, 10, 0), (5, 11, 0)],
    4: [(4, 0, 0), (5, 0, 0), (5, 1, 0), (6, 1, 0), (7, 1, 0), (3, 2, 7), (4, 2, 2), (5, 2, 0), (6, 2, 0), (7, 2, 0), (4, 3, 3), (5, 3, 2), (6, 3, 0), (7, 3, 0), (8, 3, 0), (4, 4, 3), (6, 4, 2), (7, 4, 0), (8, 4, 0), (9, 4, 0), (10, 4, 0), (4, 5, 3), (5, 5, 3), (6, 5, 4), (7, 5, 2), (8, 5, 0), (9, 5, 0), (10, 5, 0), (5, 6, 3), (6, 6, 3), (7, 6, 4), (8, 6, 4), (9, 6, 5), (10, 6, 0), (6, 7, 3), (8, 7, 3), (9, 7, 4), (7, 8, 2), (5, 9, 0), (5, 10, 0)],
    5: [(4, 0, 0), (5, 0, 0), (3, 1, 7), (4, 1, 2), (5, 1, 0), (6, 1, 0), (7, 1, 0), (4, 2, 3), (5, 2, 4), (7, 2, 0), (8, 2, 0), (4, 3, 3), (6, 3, 4), (8, 3, 0), (9, 3, 0), (10, 3, 0), (5, 4, 3), (6, 4, 4), (7, 4, 4), (9, 4, 0), (10, 4, 0), (4, 5, 2), (5, 5, 3), (6, 5, 3), (7, 5, 4), (8, 5, 4), (9, 5, 5), (10, 5, 0), (6, 6, 3), (8, 6, 3), (9, 6, 4), (7, 7, 2), (5, 8, 0), (5, 9, 0)],
    6: [(5, 0, 0), (4, 1, 3), (5, 1, 4), (6, 1, 0), (7, 1, 0), (4, 2, 3), (6, 2, 4), (7, 2, 0), (8, 2, 0), (4, 3, 2), (6, 3, 4), (8, 3, 0), (9, 3, 0), (10, 3, 0), (5, 4, 3), (7, 4, 4), (8, 4, 4), (9, 4, 5), (10, 4, 0), (3, 5, 2), (4, 5, 2), (6, 5, 3), (7, 5, 3), (9, 5, 4), (10, 5, 0), (7, 6, 2), (8, 6, 3), (5, 7, 0), (5, 8, 0)],
    7: [(4, 0, 14), (5, 0, 0), (3, 1, 14), (4, 1, 3), (5, 1, 2), (6, 1, 0), (7, 1, 0), (6, 2, 4), (8, 2, 0), (9, 2, 0), (10, 2, 0), (7, 3, 4), (8, 3, 4), (9, 3, 5), (10, 3, 0), (5, 4, 14), (6, 4, 3), (7, 4, 3), (9, 4, 4), (10, 4, 0), (7, 5, 2), (8, 5, 3), (5, 6, 0), (5, 7, 0)],
}


def user_edits(c, px):
    O, l, t = c
    for x, y, v in px:
        assert 0 <= y - t < O.shape[0] and 0 <= x - l < O.shape[1], (x, y)
        O[y - t, x - l] = v
    return c


def coat_legs(idle_part, up_part, down_part):
    """([up 1..7], [down 1..5, 6, 7]) as (img, left, top) in frame coords"""
    global idle
    idle = idle_part
    ups = [crop(user_edits(stance_moved(up_part, True, 8 - k), UP_EDITS[k]))
           for k in range(1, 8)]
    downs = [crop(idle_boots(idle_boot_raised(False, k), down_part)) for k in range(1, 6)]
    downs += [crop(stance_moved(down_part, False, 8 - k)) for k in (6, 7)]
    return ups, downs
