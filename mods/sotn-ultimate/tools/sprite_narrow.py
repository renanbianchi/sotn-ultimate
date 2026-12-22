#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Saturn -> PSX sprite narrowing by shape (saturn_sprites.SHAPE_BANKS).

The Saturn draws 320 px where the PSX draws 256, so a sprite keeps 4 of
every 5 columns. Dropping whole columns at even spacing (saturn_sprites'
default) cuts thin lines and small details; this picks what to remove by
cost instead:

- costs scale with contrast: replacing a dark tooth gap with bark costs
  little, a black line between two pale teeth a lot; an opaque pixel next to
  a clear one is the silhouette (EDGE), and deleting a colour the image has
  only a few pixels of (an eye's highlight) costs RARE. A pixel that repeats
  a neighbour costs nothing to delete (its run only shortens).
- a mirror-symmetric image (a face seen from the front: at least 85% of its
  pixels have an opaque mirror around the axis found from the pixels, not
  the image's centre) drops whole columns in mirrored pairs, so both eyes
  and both rows of teeth stay alike.
- any other image loses seams: one pixel per row, moving at most a column
  per row, each kept within BAND columns of where the even spread would
  drop it (the sprite still narrows overall, not just its clear margins).
  A seam bends round a line where a column would cut it, which keeps
  diagonals (a sword, a bone) a regular staircase.

Each call returns the rows and, per row, the source column of each kept
pixel (saturn_sprites places joined parts with it: JOIN_BANKS).
Tuned on the Garden's and Hell Garden's enemies with the 2026-12-18.
"""
from collections import Counter

RARE = 1000  # deleting one of a colour's few pixels
EDGE = 30    # opaque next to clear: the silhouette
BEND = 2     # a seam's sideways step shears what it crosses
BAND = 2     # how far a seam may stray from the even spread


class _Cost:
    def __init__(self, rows, lum):
        cnt = Counter(v for r in rows for v in r if v)
        lim = max(2, sum(cnt.values()) // 200)
        self.rare = {v for v, n in cnt.items() if n <= lim}
        self.lum = lum

    def d(self, p, q):
        """the cost of p and q becoming neighbours"""
        p = p or 0
        q = q or 0  # beyond the edge = clear
        if p == q:
            return 0
        if not p or not q:
            return EDGE
        return 1 + abs(self.lum[p] - self.lum[q]) / 4

    def own(self, v, L, R):
        """deleting pixel v between L and R loses it unless a neighbour repeats it"""
        v = v or 0
        L = L or 0
        R = R or 0
        if v == L or v == R:
            return 0
        if v in self.rare:
            return RARE
        if not v:
            return 0
        # an opaque pixel with clear on a side is outline (a tip if clear on both)
        return min(self.d(v, L), self.d(v, R)) + (EDGE if not L and not R else 0)


def _seams(rows, nw, lum):
    img = [list(r) for r in rows]
    idx = [list(range(len(r))) for r in rows]
    h = len(img)
    w = len(img[0]) if h else 0
    drops = w - nw
    if drops <= 0 or nw <= 0:
        return img, idx
    C = _Cost(rows, lum)
    d = C.d
    for k in range(drops):
        cw = len(img[0])
        centre = (k + 0.5) * w / drops - k
        lo = max(0, int(centre) - BAND)
        hi = min(cw - 1, int(centre) + BAND)
        INF = float("inf")
        M = [[INF] * cw for _ in range(h)]
        B = [[0] * cw for _ in range(h)]
        for y in range(h):
            r = img[y]
            for x in range(lo, hi + 1):
                L = r[x - 1] if x > 0 else None
                R = r[x + 1] if x < cw - 1 else None
                v = r[x] or 0
                cu = 0 if v == (L or 0) or v == (R or 0) else d(L, R) + C.own(v, L, R)
                if y == 0:
                    M[y][x] = cu
                    continue
                up = img[y - 1][x]
                best = INF
                bx = x
                for xp, extra in ((x, 0), (x - 1, BEND * d(up, L) + 0.5),
                                  (x + 1, BEND * d(up, R) + 0.5)):
                    if lo <= xp <= hi and M[y - 1][xp] + extra < best:
                        best = M[y - 1][xp] + extra
                        bx = xp
                M[y][x] = best + cu
                B[y][x] = bx
        x = min(range(lo, hi + 1), key=lambda c: M[h - 1][c])
        for y in range(h - 1, -1, -1):
            nx = B[y][x]
            del img[y][x]
            del idx[y][x]
            x = nx
    return img, idx


def _col_loss(rows, C):
    h = len(rows)
    w = len(rows[0])

    def diff(a, b):
        return sum(C.d(r[a], r[b]) for r in rows)
    big = h * RARE
    return [min(diff(c, c - 1) if c > 0 else big, diff(c, c + 1) if c < w - 1 else big)
            for c in range(w)]


def sym_axis(rows):
    """twice the mirror axis, or None when the image isn't symmetric"""
    h = len(rows)
    w = len(rows[0])
    op = [(x, y) for y in range(h) for x in range(w) if rows[y][x]]
    if w <= 8 or not op:
        return None
    best = None
    for a2 in range(w - 1 - w // 4, w - 1 + w // 4 + 1):
        both = same = 0
        for x, y in op:
            m = a2 - x
            if 0 <= m < w and rows[y][m]:
                both += 1
                same += rows[y][m] == rows[y][x]
        sc = (both + 2 * same) / len(op)
        if best is None or sc > best[0]:
            best = (sc, a2, both / len(op))
    return best[1] if best[2] >= 0.85 else None


def mirror_keep(rows, nw, a2, lum):
    """the columns kept, drops in mirrored pairs around a2 / 2 (None: no fit)"""
    h = len(rows)
    w = len(rows[0])
    drops = w - nw
    C = _Cost(rows, lum)
    loss = _col_loss(rows, C)
    big = h * RARE
    units = []
    for x in range(w):
        m = a2 - x
        if m < x and 0 <= m < w:
            continue
        cols = [x] if (m == x or not 0 <= m < w) else [x, m]
        units.append((x, sum(loss[c] for c in cols), len(cols), cols))
    INF = float("inf")
    n = len(units)
    best = [[INF] * (drops + 1) for _ in range(n + 1)]
    back = [[0] * (drops + 1) for _ in range(n + 1)]
    best[0][0] = 0
    acc = 0
    for i, (x, cost, cnt, cols) in enumerate(units):
        acc += cnt
        share = acc * drops / w
        for k in range(drops + 1):
            v = best[i][k]
            if v == INF:
                continue
            for take in (0, 1):
                kk = k + take * cnt
                if kk > drops or abs(kk - share) > 2:
                    continue
                adj = take and i and back[i][k] and units[i - 1][0] == x - 1
                nv = v + (cost if take else 0) + (big if adj else 0)
                if nv < best[i + 1][kk]:
                    best[i + 1][kk] = nv
                    back[i + 1][kk] = take
    if best[n][drops] == INF:
        return None
    dropped, k = set(), drops
    for i in range(n, 0, -1):
        if back[i][k]:
            dropped.update(units[i - 1][3])
            k -= units[i - 1][2]
    return [c for c in range(w) if c not in dropped]


def narrow(rows, nw, lum):
    """rows narrowed to nw columns -> (rows, per-row source columns).
    lum: palette index -> brightness (r + g + b, 0..93)"""
    if not rows or nw >= len(rows[0]):
        return [list(r) for r in rows], [list(range(len(r))) for r in rows]
    a2 = sym_axis(rows)
    if a2 is not None:
        keep = mirror_keep(rows, nw, a2, lum)
        if keep is not None:
            return [[r[c] for c in keep] for r in rows], [list(keep) for _ in rows]
    return _seams(rows, nw, lum)
