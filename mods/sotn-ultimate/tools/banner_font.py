#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""SOTN Ultimate: the first-visit area name banners' font, shared by every
language (ptbr_names.py, inv_names.py). Made at build time from the
player's own disc: the English banners' letters, plus letters drawn from
them; no game data in the repository.

A banner (src/st/e_stage_name_us.h) is a 128x128 4bpp grey image at VRAM
64, 256 (tpage 17): one line of up to 232 px, as two 116-px halves (rows
0-40 x 4-120, rows 64-104 x 8-124). A long name takes two lines
(2026-11-11: the first to the left, the second to the right, closer than a
line's height): two halves of 63 rows (0-62, 64-126).

Letters: cut from the English banners by connected shape (dots joined to
their letter), each placed from its body (its middle rows: tails go left)
and advanced as in its banner. Drawn ones (_drawn): P, B, E, S, q, the
accents and the cedilla; I, F, H, J, D, ' and - (2026-11-29); f (2026-11-30). New
letters go here, so every language's banners share them."""
import os
import struct

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../.."))
BASE = 0x80180000
W, H1 = 232, 41  # a line's strip
GAP2 = 22        # two lines: the second this far below the first
STAGGER = 22     # ... and shifted right of centre, the first left

# the English banners: stage, its graphics bank with the name, the text
SOURCES = [("ARE", 1, "Colosseum"), ("CAT", 4, "Catacombs"), ("CHI", 1, "AbandonedMine"),
           ("DAI", 5, "RoyalChapel"), ("DRE", 1, "Nightmare"), ("LIB", 2, "LongLibrary"),
           ("NO0", 7, "MarbleGallery"), ("NO1", 5, "OuterWall"), ("NO2", 1, "OlroxsQuarters"),
           ("NO4", 1, "UndergroundCaverns"), ("NZ0", 10, "AlchemyLaboratory"),
           ("NZ1", 5, "ClockTower"), ("TOP", 1, "CastleKeep")]


def decompress(d, src):
    """DRA DecompressData (src/dra/4AEA4.c): 8 dictionary bytes, nibble ops."""
    dic = d[src:src + 8]
    rp = [(src + 8) * 2]
    out = []

    def rn():
        b = d[rp[0] >> 1]
        v = b & 15 if rp[0] & 1 else b >> 4
        rp[0] += 1
        return v
    while len(out) < 0x4000:
        op = rn()
        if op == 0:
            a, b = rn(), rn()
            out += [0] * (a * 16 + b + 0x13)
        elif op == 1:
            out.append(rn())
        elif op == 2:
            out += [rn()] * 2
        elif op == 3:
            out += [rn(), rn()]
        elif op == 4:
            out += [rn(), rn(), rn()]
        elif op == 5:
            c, n = rn(), rn()
            out += [c] * (n + 3)
        elif op == 6:
            out += [0] * (rn() + 3)
        elif op <= 14:
            ch = dic[op - 7]
            if ch & 0xF0 == 0x20:
                out += [ch & 15] * 2
            elif ch & 0xF0 == 0x10:
                out.append(ch & 15)
            elif ch & 0xF0 == 0x60:
                out += [0] * ((ch & 15) + 3)
        else:
            break
    return (out + [0] * 0x4000)[:0x4000]


def compress(px):
    """px (128x128 nibbles, row by row) in DecompressData's format: an empty
    dictionary, zero runs (ops 0 / 6), repeats (op 5) and literals (1-4),
    then the end (15)."""
    ops = []
    i, n = 0, len(px)
    while i < n:
        v = px[i]
        run = 1
        while i + run < n and px[i + run] == v:
            run += 1
        if v == 0 and run >= 19:
            run = min(run, 0x13 + 0xFF)
            ops += [0, (run - 0x13) >> 4, (run - 0x13) & 15]
        elif v == 0 and run >= 3:
            run = min(run, 18)
            ops += [6, run - 3]
        elif run >= 3:
            run = min(run, 18)
            ops += [5, v, run - 3]
        else:
            lit = [v]
            j = i + 1
            while j < n and len(lit) < 3:
                r = 1
                while j + r < n and px[j + r] == px[j]:
                    r += 1
                if r >= 3:
                    break
                lit.append(px[j])
                j += 1
            ops += [{1: 1, 2: 3, 3: 4}[len(lit)]] + lit  # (op 2 is a pair)
            run = len(lit)
        i += run
    ops.append(15)
    if len(ops) & 1:
        ops.append(0)
    return bytes(8) + bytes(ops[k] << 4 | ops[k + 1] for k in range(0, len(ops), 2))


def english_strip(st, bank):
    d = open(os.path.join(ROOT, "disks/us/ST/%s/%s.BIN" % (st, st)), "rb").read()

    def rd(a):
        return struct.unpack_from("<I", d, a - BASE)[0]

    b = rd(rd(BASE + 0x24) + 4 * bank)
    e = b + 4
    while rd(e) != 0x00400100:  # VRAM 64, 256: tpage 17
        e += 12
    px = decompress(d, rd(e + 8) - BASE)
    return [[px[y * 128 + 4 + x] if x < 116 else px[(64 + y) * 128 + 8 + x - 116]
             for x in range(W)] for y in range(H1)]


def _shapes(strip):
    seen, out = set(), []
    for x in range(W):
        for y in range(H1):
            if strip[y][x] > 1 and (x, y) not in seen:
                todo, pts = [(x, y)], set()
                seen.add((x, y))
                while todo:
                    a, b = todo.pop()
                    pts.add((a, b))
                    for c in (a - 1, a, a + 1):
                        for e in (b - 1, b, b + 1):
                            if 0 <= c < W and 0 <= e < H1 and (c, e) not in seen and strip[e][c] > 1:
                                seen.add((c, e))
                                todo.append((c, e))
                out.append(pts)
    # dots (small, above the x-height) and specks join the nearest letter
    big = [p for p in out if len(p) > 30 or max(b for _, b in p) >= 20]
    for p in out:
        if p not in big:
            cx = sum(a for a, _ in p) / len(p)
            min(big, key=lambda q: abs(sum(a for a, _ in q) / len(q) - cx)).update(p)
    big.sort(key=lambda p: min(a for a, _ in p))
    return big


def _grow(strip, pts):
    """the shape and its faint edge (ink 1 next to it)"""
    out = set(pts)
    for a, b in pts:
        for c in (a - 1, a, a + 1):
            for e in (b - 1, b, b + 1):
                if 0 <= c < W and 0 <= e < H1 and strip[e][c] == 1:
                    out.add((c, e))
    return out


def font():
    """char -> (pixels {(dx, y): v}, advance); dx from the letter's body"""
    F = {}
    for st, bank, text in SOURCES:
        s = english_strip(st, bank)
        sh = _shapes(s)
        if len(sh) != len(text):
            print("ptbr_names: %s %d shapes for %d letters (skipped)" % (st, len(sh), len(text)))
            continue
        body = [min([a for a, b in p if 16 <= b <= 30] or [min(a for a, _ in p)]) for p in sh]
        for k, (ch, p) in enumerate(zip(text, sh)):
            if ch in F:
                continue
            adv = body[k + 1] - body[k] if k + 1 < len(sh) else max(a for a, _ in p) - body[k] + 3
            if adv > 30:
                adv = max(a for a, _ in p) - body[k] + 3
            F[ch] = ({(a - body[k], b): s[b][a] for a, b in _grow(s, p)}, adv)
    _drawn(F)
    return F


def _drawn(F):
    def rows(g, y0, y1):
        return {k: v for k, v in g.items() if y0 <= k[1] <= y1}

    # P: the R without its leg (its lower right)
    R, ra = F["R"]
    xs = [k[0] for k in R]
    F["P"] = ({k: v for k, v in R.items() if not (k[0] >= min(xs) + 11 and k[1] >= 19)}, ra - 2)
    # B: the R's top (serif, stem, upper bowl: rows to 18), its stem and
    # foot (x <= 9), and its bowl's right arc again lower and a pixel wider
    # (rows 10-17 -> 19-26), closed into the foot
    B = {k: v for k, v in R.items() if k[1] <= 18}
    B.update({k: v for k, v in R.items() if k[1] >= 19 and k[0] <= 9})
    for (x, y), v in R.items():
        if 10 <= y <= 17 and x >= 10:
            B[(x + 1, y + 9)] = max(B.get((x + 1, y + 9), 0), v)
    for x in range(8, 13):
        B[(x, 25)] = max(B.get((x, 25), 0), 15)
        B[(x, 26)] = max(B.get((x, 26), 0), 4)
    F["B"] = (B, ra)
    # E: the L (stem, top hook, foot) with the T's hairline bar on top and
    # a shorter one in the middle
    C, ca = F["C"]
    L, la = F["L"]
    T, _ = F["T"]
    E = dict(L)
    bar = {k: v for k, v in T.items() if k[1] in (10, 11) and 4 <= k[0] <= 17}
    for (x, y), v in bar.items():
        E[(x + 3, y)] = max(E.get((x + 3, y), 0), v)  # (over the stem's top)
        if x <= 12:
            E[(x + 1, y + 7)] = max(E.get((x + 1, y + 7), 0), v)
    # (3 px left: its body starts at its stem, not at its foot's flourish)
    E = {(x - 3, y): v for (x, y), v in E.items()}
    # (its top part, bar and stem's top, 2 px left onto the stem below:
    # 2026-11-12; the L's curl tip above the bar dropped)
    top = min(y for _, y in E)
    E = {(x - (2 if y <= 12 else 1 if y <= 14 else 0), y): v for (x, y), v in E.items() if y != top}
    # (its foot: no flourish left of the stem, the bar starting a pixel
    # before it, as the author's mock; the L's foot reached 4 px past it)
    base = min(x for (x, y), v in E.items() if y == 23 and v > 1)
    E = {(x, y): v for (x, y), v in E.items() if not (y >= 24 and x < base - 1)}
    # (its top bar 3 px shorter, its end cap kept, to end over the foot's:
    # 2026-11-12)
    t0 = min(y for _, y in E)
    bx = max(x for (x, y) in E if y <= t0 + 1)
    E = {((x - 3 if x > bx - 3 else x) if y <= t0 + 1 else x, y): v
         for (x, y), v in E.items()
         if not (y <= t0 + 1 and bx - 6 < x <= bx - 3)}
    # (its bottom redrawn: the stem straight down into the foot, the
    # foot's tip to the left kept: 2026-11-12)
    ox = min(x for x, _ in E)
    E = {k: v for k, v in E.items() if k[1] < 23}
    for y, row in ((23, "..BF2......28"),
                   (24, "9EDF9441.38D3"),
                   (25, "FFFFFFFFFFA1."),
                   (26, ".444688872...")):
        for i, ch in enumerate(row):
            if ch != ".":
                E[(ox + i, y)] = int(ch, 16)
    F["E"] = (E, la - 5)  # (its advance too: the gap to the next letter)
    # S: the s grown to the capitals' height
    s, sa = F["s"]
    F["S"] = (_scale(s, 1.25, 1.45), int(sa * 1.25) + 1)
    g, ga = F["g"]
    # q: the g's bowl (without its ear, top right, and the start of its
    # lower loop, bottom left), its right stroke carried straight down past
    # the baseline, a small foot to the right
    g0 = min(k[0] for k in g)
    q = {k: v for k, v in g.items() if k[1] <= 30
         and not (k[1] <= 16 and k[0] - g0 >= 12)
         and not (k[1] >= 26 and k[0] - g0 < 6)}
    for (x, y), v in g.items():
        if 27 <= y <= 30 and 8 <= x - g0 <= 12:
            q[(x, y + 4)] = max(q.get((x, y + 4), 0), v)
    stem = [x for (x, y) in q if y == 34]
    sx = max(stem) if stem else g0 + 11
    for dx, v in ((-1, 9), (0, 15), (1, 15), (2, 9)):
        q[(sx + dx, 35)] = max(q.get((sx + dx, 35), 0), v)
    F["q"] = (q, ga)
    # accents: on the base letter's top
    bright = 15

    def accent(base, marks):
        g0, adv = F[base]
        top = min(k[1] for k in g0 if k[1] >= 14)
        cx = (min(k[0] for k in g0 if k[1] >= top) + max(k[0] for k in g0 if k[1] >= top)) // 2
        out = dict(g0)
        for (dx, dy), v in marks:
            out[(cx + dx, top - 3 + dy)] = v
        return out, adv

    acute = [((1, -3), 6), ((2, -4), bright), ((3, -5), 12), ((1, -2), bright), ((0, -1), 9)]
    circ = [((-2, -1), 9), ((-1, -2), bright), ((0, -3), bright), ((1, -2), bright), ((2, -1), 9)]
    tilde = [((-3, -1), 9), ((-2, -2), bright), ((-1, -2), 12), ((0, -1), 12), ((1, -1), bright),
             ((2, -2), bright), ((3, -3), 9)]
    F["á"] = accent("a", acute)
    F["ó"] = accent("o", acute)
    F["â"] = accent("a", circ)
    F["ã"] = accent("a", tilde)
    # ç: the c with a cedilla under it
    c, cadv = F["c"]
    bot = max(k[1] for k in c)
    cx = (min(k[0] for k in c) + max(k[0] for k in c)) // 2
    ced = dict(c)
    for (dx, dy), v in (((0, 1), 12), ((0, 2), bright), ((1, 3), bright), ((0, 4), 12), ((-1, 4), 9)):
        ced[(cx + dx, bot + dy)] = v
    F["ç"] = (ced, cadv)


    # (2026-11-29, for the inverted castle's English banners; user-approved
    # mocks) I: the T's stem and its bar cut to the stem, with a level foot
    # (the T's own foot curled left)
    T, _ = F["T"]
    It = {k: v for k, v in T.items() if 3 <= k[0] <= 12}
    I = _foot(It)
    F["I"] = (I, 12)
    # F: the E's top (bar, stem, middle bar: rows to 22), its stem's row 23
    # (not the foot's flourish), the I's foot
    E, ea = F["E"]
    F["F"] = (_foot({k: v for k, v in E.items() if k[1] <= 22 or (k[1] == 23 and k[0] <= 5)}),
              ea + 2)
    # H: two I's, close (user: thinner), the E's middle bar between them
    w = max(x for x, _ in I) - min(x for x, _ in I)
    dx = w + 2
    H = dict(I)
    for (x, y), v in I.items():
        H[(x + dx, y)] = max(H.get((x + dx, y), 0), v)
    sc = _stem(I, 18)
    for x in range(max(sc) + 1, min(sc) + dx):
        H[(x, 17)] = max(H.get((x, 17), 0), 15)
        H[(x, 18)] = max(H.get((x, 18), 0), 6)
    F["H"] = (H, 12 + dx)
    # J: the T's stem with its bar cut to the stem (rows to 22), then the
    # y's descender (its rows 26+, the stem and the tail sweeping left) 3
    # rows up, one stroke; the joint's two edge pixels repainted to follow
    # the stroke's shading (2026-11-29: the old J was not seamless)
    yg, _ = F["y"]
    J = {k: v for k, v in T.items() if 10 <= k[1] <= 22 and 3 <= k[0] <= 12}
    for (x, y), v in yg.items():
        if y >= 26 and not (y == 26 and x < 6):
            J[(x, y - 3)] = max(J.get((x, y - 3), 0), v)
    J[(7, 23)] = 8
    J[(9, 22)] = 0xC
    F["J"] = (J, 14)
    # D: the B's stem side (x <= 9) and the O's right half, joined
    O, _ = F["O"]
    ox = (min(x for x, _ in O) + max(x for x, _ in O)) // 2
    D = {k: v for k, v in B.items() if k[0] <= 9}
    for (x, y), v in O.items():
        if x >= ox:
            D[(x + 10 - ox, y)] = max(D.get((x + 10 - ox, y), 0), v)
    F["D"] = (D, max(x for x, _ in D) + 4)
    # ' : a short tick at the capitals' top; - : a short bar at mid x-height
    top = min(y for _, y in I)
    F["'"] = ({(1, top): 12, (1, top + 1): 15, (1, top + 2): 15, (0, top + 3): 12,
               (0, top + 4): 6}, 5)
    F["-"] = ({(x, y): v for x in range(7) for y, v in ((19, 15), (20, 9))}, 9)
    # f (2026-11-30, "Jardim Infernal"; user-approved): the l's top hook and
    # stem (rows to 21), the stem carried straight down to the baseline (no
    # foot curl, no jog), a centred taper at its foot, the t's crossbar
    # across it
    lg, _ = F["l"]
    tg, ta = F["t"]
    fg = {k: v for k, v in lg.items() if k[1] <= 21}
    stem = {x: v for (x, y), v in lg.items() if y == 21}
    for y in range(22, 25):
        for x, v in stem.items():
            fg[(x, y)] = v
    xs = sorted(stem)
    for x, v in ((xs[0], 6), (xs[1], 15), (xs[-1], 6)):
        fg[(x, 25)] = v
    for (x, y), v in tg.items():
        if y in (15, 16):
            fg[(x - 1, y)] = max(fg.get((x - 1, y), 0), v)
    F["f"] = (fg, ta)


def _stem(g, y):
    return sorted(x for (x, yy), v in g.items() if yy == y and v > 1)


def _foot(g):
    """rows 24+ replaced by a level serif centred on the stem's row 23"""
    sc = _stem(g, 23)
    c = (min(sc) + max(sc)) // 2 - 1  # (the stem leans left as it goes down)
    out = {k: v for k, v in g.items() if k[1] <= 23}
    for y, row, x0 in ((24, "4DFFD4", c - 2), (25, "3BFFFFFFB3", c - 4),
                       (26, "25555552", c - 3)):
        for i, ch in enumerate(row):
            out[(x0 + i, y)] = max(out.get((x0 + i, y), 0), int(ch, 16))
    return out

def _scale(g, sx, sy):
    x0 = min(k[0] for k in g)
    y1 = max(k[1] for k in g)  # (grown from the baseline up)
    xs = [k[0] for k in g]
    ys = [k[1] for k in g]
    w, h = max(xs) - x0 + 1, max(ys) - min(ys) + 1
    nw, nh = int(w * sx) + 1, int(h * sy) + 1
    out = {}
    for ny in range(nh):
        for nx in range(nw):
            ox, oy = x0 + nx / sx, y1 - (nh - 1 - ny) / sy
            v = g.get((int(round(ox)), int(round(oy))), 0)
            if v:
                out[(x0 + nx, y1 - (nh - 1 - ny))] = v
    return out


def _line(F, text):
    pts, x = {}, 0
    for ch in text:
        if ch == " ":
            x += 9
            continue
        g, adv = F[ch]
        for (dx, y), v in g.items():
            if v > pts.get((x + dx, y), 0):
                pts[(x + dx, y)] = v
        x += adv
    xs = [k[0] for k in pts]
    return pts, min(xs), max(xs) + 1


def banner(F, name):
    """the name's 232-px strip: (rows, two lines?)"""
    one = name.replace(" / ", " ")
    pts, a, b = _line(F, one)
    if b - a <= W - 8:
        out = [[0] * W for _ in range(H1)]
        off = (W - (b - a)) // 2 - a
        for (x, y), v in pts.items():
            out[y][x + off] = v
        return out, False
    l1, l2 = name.split(" / ")
    out = [[0] * W for _ in range(H1 + GAP2)]
    p1, a1, b1 = _line(F, l1)
    p2, a2, b2 = _line(F, l2)
    o1 = max(4, (W - (b1 - a1)) // 2 - STAGGER) - a1
    o2 = min(W - 4 - (b2 - a2), (W - (b2 - a2)) // 2 + STAGGER) - a2
    # (the second line at least STAGGER right of the first: with a long
    # second line the first moves left; 2026-11-29, "Black / Marble
    # Gallery" like "Reverse / Outer Wall", the PT ones too)
    if (a2 + o2) - (a1 + o1) < STAGGER:
        o1 = (a2 + o2) - STAGGER - a1
    # the two lines centred as one block (2026-11-11: a long second
    # line left the first one's side empty)
    left = min(a1 + o1, a2 + o2)
    right = max(b1 + o1, b2 + o2)
    shift = (W - (right - left)) // 2 - left
    o1 += shift
    o2 += shift
    for (x, y), v in p1.items():
        if 0 <= x + o1 < W:
            out[y][x + o1] = max(out[y][x + o1], v)
    for (x, y), v in p2.items():
        if 0 <= x + o2 < W:
            out[y + GAP2][x + o2] = max(out[y + GAP2][x + o2], v)
    return out, True


def image(strip):
    """the strip as the 128x128 nibble image: two halves (rows per half =
    the strip's height)"""
    h = len(strip)
    img = [[0] * 128 for _ in range(128)]
    for y in range(h):
        for x in range(116):
            img[y][4 + x] = strip[y][x]
            img[64 + y][8 + x] = strip[y][116 + x]
    return [v for r in img for v in r]
