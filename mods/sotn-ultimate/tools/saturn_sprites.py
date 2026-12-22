#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# Saturn port mod: convert Saturn stage sprites to PSX sprite banks.
#
# A Saturn stage PRG's entity entries point to {images, palettes, 0xFFFF,
# 0xFFFF} sprite banks: images are {w/2, h/2, unused} records whose 4bpp
# pixels follow one another in the stage's .CHR file (32-byte aligned), in the
# order the banks are first referenced; palettes start with a u16 count, then
# 16-colour RGB555 banks (the same layout as PSX colours, bit 15 aside). A
# frame table entry points to a frame: u16 parts << 8, u16 flags, then parts
# {u16 attr, s16 x, s16 y, u16 image}; x/y are the image's centre, attr >> 8
# picks the palette, attr & 0x10 / 0x20 flip it.
#
# The PSX draws sprite parts from texture pages in VRAM: a part is 11 s16
# {flags, x, y, w, h, clut, tileset, u0, v0, u1, v1} with x/y its top-left
# corner, tileset = tpage << 2 | quadrant (u/v +128) and clut a g_ClutIds
# index (src/dra/4B758.c). Images are narrowed to PSX proportions (4 of every
# 5 columns, as the stage art: the Saturn draws 320 px where the PSX draws
# 256), placed with their centre scaled by 4/5, and packed into 128x128
# quadrants of the stage sprite pages (VRAM x 128-255, y 256-511: tpages 18
# and 19, where retail stages load theirs, e.g. NP3's enemies).
import struct

import sprite_narrow


class SaturnStage:
    def __init__(self, prg_path, chr_path, zero_path, base=0x060DC000):
        self.prg = open(prg_path, "rb").read()
        self.chr = open(chr_path, "rb").read()
        self.zero = open(zero_path, "rb").read()
        self.base = base
        self.zbase = 0x06004080
        self.banks = self._walk_banks()

    def res(self, a):
        if self.base <= a < self.base + len(self.prg):
            return self.prg, a - self.base
        if self.zbase <= a < self.zbase + len(self.zero):
            return self.zero, a - self.zbase
        return None

    def u32(self, a):
        d, o = self.res(a)
        return struct.unpack_from(">I", d, o)[0]

    def _walk_banks(self):
        tab = self.u32(self.base + 4)
        cursor, seen, banks = 0, set(), {}
        for i in range(256):
            a = self.u32(tab + i * 4)
            if self.res(a) is None:
                break
            d, o = self.res(a)
            ia, pa, al, fl = struct.unpack_from(">IIHH", d, o)
            if (al, fl) != (0xFFFF, 0xFFFF) or self.res(ia) is None or self.res(pa) is None \
                    or ia in seen:
                continue
            seen.add(ia)
            idd, io = self.res(ia)
            recs = []
            for k in range(512):
                w, h, _ = struct.unpack_from(">BBH", idd, io + k * 4)
                if w == 0 or h == 0:
                    break
                recs.append((w * 2, h * 2, cursor))
                cursor += -(-(w * h * 2) // 0x20) * 0x20
            banks[a] = (recs, pa)
        return banks

    def palettes(self, bank):
        recs, pa = self.banks[bank]
        d, o = self.res(pa)
        n = struct.unpack_from(">H", d, o)[0] & 0xFF
        return [struct.unpack_from(">16H", d, o + 2 + 32 * k) for k in range(max(n, 1))]

    def image(self, bank, img):
        w, h, off = self.banks[bank][0][img]
        data = self.chr[off:off + w * h // 2]
        px = [v for b in data for v in (b >> 4, b & 15)]
        return w, h, [px[y * w:(y + 1) * w] for y in range(h)]

    def frame(self, frames, i):
        p = self.u32(frames + 4 * i)
        d, o = self.res(p)
        n = struct.unpack_from(">H", d, o)[0] >> 8
        return [struct.unpack_from(">Hhhh", d, o + 4 + 8 * k) for k in range(n)]


QUAD_EDGE = 127  # usable columns/rows of a 128x128 quadrant (see _alloc)
# Banks of rotating entities (ENTITY_ROTATE): the PSX rotates each part's
# corners on their own and rounds them, which can open a one-pixel seam where
# two parts meet. Their images repeat an edge column into the part's border
# where another part meets that edge in any frame, and their parts get a
# border row above and below too, repeated the same way (BLEED: image key ->
# bits, 1 left, 2 right, 4 top, 8 bottom; gathered by frame(), shared by
# every sheet).
BLEED_BANKS = set()
BLEED = {}  # (bank, image, flip) -> bits
# One PSX copy per Saturn image (and flip): its narrowed width is the widest
# any frame asks for (frame() narrows each part from its edges, which can ask
# for an image a column narrower or wider by where it sits; a copy per width
# took the Man Eater's sprites from 4 to 5.4 quadrants). A part given the
# wider copy overlaps its neighbour by a column instead of touching it.
NW_MAX = {}  # (bank, image, flip) -> width
BLEED_ROWS = False
# banks whose palette blocks set the STP bit on every colour (palette_block):
# no change when drawn opaque, but their sprites can be drawn translucent (the
# PS1 only blends STP texels)
STP_BANKS = set()
# banks whose images are packed trimmed to their content (their transparent
# margins dropped, the parts moved to match): bank -> images kept whole (e.g.
# one a primitive stretches whole). The Ifrit's bank only fits room 0's
# quadrants this way.
TRIM_BANKS = {}
TRIM = {}  # placed key -> (dx, dy) of the stored content in the full image
# Images narrowed by hand-picked columns instead of evenly spaced ones:
# (bank, image) -> the Saturn columns kept, left to right (one per PSX
# column; flips are applied after). Used when the frame asks for that many
# columns; otherwise the even sampling below (e.g. the Prison's decorations
# after Soldjermon's rip: prs_assets.DECO_COLUMNS).
COLUMN_KEEP = {}
# and pixel touch-ups on those images (after the columns, before flips):
# (bank, image) -> [(y, x, (source y, source x) or None = transparent)]
PIXEL_FIX = {}
# Banks whose images get a transparent 1-px border all round in the sheet:
# drawn as stretched polygons (the Specter, 2026-12-13), the PSX samples
# a texel past a part's edge, which showed its packed neighbour's edge
# column as loose dots
PAD_BANKS = set()
# ... and single images (bank, image) of a bank packed tight otherwise: the
# Human Face Tree's swaying fruits showed the next fruit's top row as a bar
# under them (player report 2026-12-19, VRAM dump: pages as built, fruits
# packed back to back)
PAD_IMAGES = set()
# BLEED_BANKS whose images also get a transparent pixel all round, outside
# their border columns: a part spans those, so a rotated one still sampled
# the next image past them (the Water Leaper's spins, the Tree's fruits;
# found with the Skeleton Breeder's death, player report 2026-12-21): bank, or
# (bank, image)
GUARD_BANKS = set()
# Images narrowed by the columns that lose the least (no reference to learn
# from): bank, or (bank, image). Each dropped column is one that matches a
# neighbour best (its own detail kept: the Specter's teeth), the drops kept
# within a column of the even spread so nothing drifts
COLUMN_PICK = set()
# Images drawn stacked on another (a glow on its sconce): (bank, image) ->
# ((bank, base image), x shift on the Saturn, image x - base x). They take
# the base's columns, so the layers stay in register; least-loss picks
# for the base count every layer's columns
COLUMN_SAME = {}
# (bank, image) -> PSX x added to its parts (an image whose reference
# places it a pixel off the x * 4 / 5 rounding; a mirrored part the other
# way)
PART_DX = {}
# Banks (or (bank, image)) narrowed by shape (sprite_narrow: contrast-weighted
# seams, mirrored columns for faces) instead of evenly spaced columns:
# thin lines stay joined, tooth gaps and eye highlights stay (the Garden's
# Tree and Skeleton Breeder, the Hell Garden's Copper Armor; 
# 2026-12-18). COLUMN_KEEP still wins for an image; PIXEL_FIX applies after.
SHAPE_BANKS = set()
# COLUMN_PICK banks (or (bank, image)) whose least-loss counts the image's
# rare colours (a few pixels: an eye, a highlight) a thousand times, so
# they're never the ones dropped (the Water Leaper, the Ifrit, the Skeleton
# Leader; 2026-12-18)
RARE_PICK = set()
# (bank, Saturn frame index, image) -> PSX x added to that part in that
# frame only (a part placed by its own edge that the narrowing left a
# pixel off what it meets there: the Skeleton Breeder's jaw in frame 2)
FRAME_DX = {}
# Banks whose touching parts are lined up after narrowing: each part is
# placed by its own Saturn edge x 4 / 5, but narrowing moves what's inside
# it, so two parts that join on the Saturn (the Copper Armor's blade and the
# blade's base in its arm) can step apart. The parts are taken largest
# first; each smaller one moves up to 2 px so the pixels touching across a
# join keep the Saturn's offset. A part mostly drawn over others (an eye on
# a face) and a FRAME_DX part keep their place. For enemies ported from
# 2026-12-18 on (user: the ones approved before keep their placement).
JOIN_BANKS = set()
# (bank, image) left to the even sampling in a SHAPE_BANKS bank (the Human
# Face Tree's fruits: small round faces the shape cuts unevenly; 
# 2026-12-18)
EVEN_IMAGES = set()
# Frames drawn together from one point by separate entities (death pieces,
# a body split up): bank -> [frame index lists]. check_join_groups() puts
# each list's parts together and fails the build when a part would want
# moving to meet another (the join rule of _join): the Copper Armor's sword
# was cut in its death pieces, which _join (one frame at a time) never saw
#. Their parts' placement is recorded by frame()
JOIN_GROUPS = {}
# (bank, frame index, image): parts of a JOIN_GROUPS frame placed by eye
# (FRAME_DX), which check_join_groups skips: the Saturn data itself is off
# there (the Copper Armor's death blade)
JOIN_BY_EYE = set()
JOIN_INFO = {}  # (bank, frame index) -> [[part, pos, area, pinned], ...]

_SHAPE_CACHE = {}


def _group_rows(stage, bank, img):
    """the image's rows, and its stacked layers' moved into its columns"""
    w, h, rows = stage.image(bank, img)
    out = [list(r) for r in rows]
    for (b, i), ((bb, base), sh) in COLUMN_SAME.items():
        if (bb, base) == (bank, img) and b == bank:
            _, _, lr = stage.image(bank, i)
            out += [[r[c - sh] if 0 <= c - sh < len(r) else 0 for c in range(w)] for r in lr]
    return out


def least_loss_columns(rows, w, nw, rare=False):
    """the nw of w source columns to keep: the drops spread as evenly as
    the default's (one per w / (w - nw), give or take one), each where the
    column is most like a neighbour. rare (RARE_PICK): a pixel of a colour
    the image has few of (at most max(4, its pixels / 200)) weighs 1000"""
    drops = w - nw
    if drops <= 0 or nw <= 0:
        return None
    wt = {}
    edge = len(rows)
    if rare:
        cnt = {}
        for r in rows:
            for v in r:
                if v:
                    cnt[v] = cnt.get(v, 0) + 1
        lim = max(4, sum(cnt.values()) // 200)
        wt = {v: 1000 for v, n in cnt.items() if n <= lim}
        edge = len(rows) * 1000
    def diff(a, b):
        return sum(wt.get(r[a], 1) for r in rows if r[a] != r[b])
    loss = [min(diff(c, c - 1) if c > 0 else edge,
                diff(c, c + 1) if c < w - 1 else edge) for c in range(w)]
    if rare:
        # an all-clear column loses nothing: drop it before any content (an
        # image's clear edge kept by its edge cost cut the Water Leaper's
        # body a column short, a gap before its tail: 2026-12-18)
        loss = [0 if not any(r[c] for r in rows) else v for c, v in enumerate(loss)]
    INF = 1 << 30
    # best[c][k]: least loss with k drops among columns 0..c-1
    best = [[INF] * (drops + 1) for _ in range(w + 1)]
    back = [[None] * (drops + 1) for _ in range(w + 1)]
    best[0][0] = 0
    for c in range(w):
        for k in range(drops + 1):
            v = best[c][k]
            if v >= INF:
                continue
            # keep column c / drop it, staying within one of the even share
            for d in (0, 1):
                kk = k + d
                if kk > drops or abs(kk - (c + 1) * drops / w) > 1:
                    continue
                nv = v + (loss[c] if d else 0)
                if nv < best[c + 1][kk]:
                    best[c + 1][kk] = nv
                    back[c + 1][kk] = d
    if best[w][drops] >= INF:
        return None
    keep, k = [], drops
    for c in range(w, 0, -1):
        d = back[c][k]
        if not d:
            keep.append(c - 1)
        k -= d
    return keep[::-1]


def _trim(rows):
    """rows -> (rows cut to their content's bounding box, dx, dy)"""
    ys = [y for y, r in enumerate(rows) if any(r)]
    if not ys:
        return [rows[0][:1]], 0, 0
    xs = [x for x in range(len(rows[0])) if any(r[x] for r in rows)]
    x0, x1, y0, y1 = xs[0], xs[-1] + 1, ys[0], ys[-1] + 1
    return [r[x0:x1] for r in rows[y0:y1]], x0, y0


class PsxSpriteSheet:
    """Packs converted sprites into 128x128 quadrants and builds PSX frames."""

    def __init__(self, quadrants, clut_base, cluts=None):
        self.quadrants = list(quadrants)        # [(tpage, q)], filled in order
        self.pages = [[[0] * 128 for _ in range(128)] for _ in self.quadrants]
        self.skylines = {}                     # quadrant -> filled height per column
        self.requests = []                     # placed keys, in request order
        self.clut_base = clut_base
        # converted palettes, in clut order (may be shared by several sheets)
        self.cluts = [] if cluts is None else cluts
        self.placed = {}                       # (bank, img) -> (quad, u, v, w, h)
        self.blocks = {}                       # bank -> first clut of its palettes

    def _clut(self, colours, semi=False):
        # bit 15 (STP) marks the texels a semi-transparent primitive blends;
        # opaque sprites only need it on black (0 would be transparent)
        pal = tuple(0 if j == 0 or not c else
                    (c | 0x8000) if semi else (c & 0x7FFF) or 0x8000
                    for j, c in enumerate(colours))
        if pal not in self.cluts:
            self.cluts.append(pal)
        return self.clut_base + self.cluts.index(pal)

    @staticmethod
    def _narrowed(stage, bank, img, nw=None):
        """(the image narrowed to nw columns, before flips; per row, the
        source column of each kept column)"""
        w, h, rows = stage.image(bank, img)
        if nw is None:
            nw = max(1, w * 4 // 5)
        # a column sampled transparent takes the content of the source columns
        # it covers if there is any: shapes keep their extent, so parts that
        # touch on the Saturn still touch (the Water Leaper's body ends one
        # column short of its image; sampling dropped its last content column
        # and left a gap before the tail)
        same = COLUMN_SAME.get((bank, img))
        base, sh = same if same else ((bank, img), 0)
        keep = COLUMN_KEEP.get(base)
        # a rule per width ({nw: columns}): one image narrows to different
        # widths in different frames (each frame rounds its own position);
        # None there: that width evenly sampled, as reviewed
        even = False
        if isinstance(keep, dict):
            if nw not in keep:
                raise SystemExit("saturn_sprites: COLUMN_KEEP for bank 0x%08X image %d has no"
                                 " rule for width %d (it has %s)" % (bank, img, nw, sorted(keep)))
            keep = keep[nw]
            even = keep is None
        if keep is None and not even and (bank in COLUMN_PICK or base in COLUMN_PICK):
            bw = stage.image(*base)[0]
            keep = least_loss_columns(_group_rows(stage, *base), bw, nw,
                                      bank in RARE_PICK or base in RARE_PICK)
        if keep is not None and sh:
            keep = [c - sh for c in keep]
        src = rows
        if keep is not None and len(keep) == nw:
            rows = [[r[c] if 0 <= c < w else 0 for c in keep] for r in rows]
            cols = [list(keep) for _ in rows]
        elif keep is None and not even and (bank in SHAPE_BANKS or (bank, img) in SHAPE_BANKS) and                 (bank, img) not in EVEN_IMAGES:
            key = (id(stage), bank, img, nw)
            if key not in _SHAPE_CACHE:
                lum = {i: (c & 31) + ((c >> 5) & 31) + ((c >> 10) & 31)
                       for i, c in enumerate(stage.palettes(bank)[0])}
                _SHAPE_CACHE[key] = sprite_narrow.narrow(rows, nw, lum)
            rows, cols = _SHAPE_CACHE[key]
            rows = [list(r) for r in rows]
        else:
            if keep is not None:
                # (a stale rule: the Copper Armor's blade went 3 px wide this
                # way, unnoticed behind a printed warning, 2026-12-21)
                raise SystemExit("saturn_sprites: COLUMN_KEEP for bank 0x%08X image %d has %d"
                                 " columns, the frame asks for %d" % (bank, img, len(keep), nw))
            spans = [(x * w // nw, max(x * w // nw + 1, -(-(x + 1) * w // nw)),
                      (2 * x + 1) * w // (2 * nw)) for x in range(nw)]
            rows = [[r[c] or next((v for v in r[a:b] if v), 0) for a, b, c in spans]
                    for r in rows]
            return rows, [[c for a, b, c in spans] for _ in rows]
        for y, x, sp in PIXEL_FIX.get((bank, img), ()):
            rows[y][x] = 0 if sp is None else src[sp[0]][sp[1]]
        return rows, cols

    @staticmethod
    def _pixels(stage, bank, img, flip, nw=None):
        # narrowed to PSX proportions (_narrowed); flipped images are stored
        # flipped: the PSX's own part flip reads u - 1 (src/dra/4B758.c),
        # which leaves the quadrant at u = 0
        rows = PsxSpriteSheet._narrowed(stage, bank, img, nw)[0]
        if flip & 2:
            rows = [r[::-1] for r in rows]
        if flip & 1:
            rows = rows[::-1]
        return rows

    def _limits(self, q):
        """(first usable column, columns, rows) of a quadrant. A part's u/v are
        u8s that the PSX moves by 0x80 in a tpage's right/lower quadrant
        (src/dra/4B758.c), so an edge at 128 there becomes 256 = 0: those
        quadrants keep their last column/row free (QUAD_EDGE). A part drawn
        facing right reads from u - 1, so a part at u = 0 of a tpage's left
        quadrant reads from 0xFF and is drawn garbled: column 0 of those
        quadrants stays free."""
        quad = self.quadrants[q][1]
        return (0 if quad & 1 else 1), (QUAD_EDGE if quad & 1 else 128), \
            (QUAD_EDGE if quad & 2 else 128)

    def _alloc(self, w, h):
        # skyline packing: each quadrant keeps the filled height of each of
        # its columns; the image goes where its top would be lowest, in the
        # first quadrant it fits (images of different heights nest, where
        # shelves would leave dead bands)
        for q in range(len(self.pages)):
            x0, lw, lh = self._limits(q)
            sky = self.skylines.setdefault(q, [0] * 128)
            best = None
            for x in range(x0, lw - w + 1):
                y = max(sky[x:x + w])
                if y + h <= lh and (best is None or y < best[0]):
                    best = (y, x)
            if best is not None:
                y, x = best
                for i in range(x, x + w):
                    sky[i] = y + h
                return q, x, y
        raise AssertionError("sprite quadrants full")

    def _place(self, stage, bank, img, flip=0, nw=None):
        if nw is not None:
            nw = max(nw, NW_MAX.get((bank, img, flip), nw))
        key = (bank, img, flip, nw)
        bleed = BLEED.get((bank, img, flip), 0)
        if key in self.placed:
            return self.placed[key]
        rows = self._pixels(stage, bank, img, flip, nw)
        if bank in TRIM_BANKS and img not in TRIM_BANKS[bank]:
            rows, dx, dy = _trim(rows)
            TRIM[key] = (dx, dy)
        w, h = len(rows[0]), len(rows)
        # rows above and below (BLEED_ROWS; their bleed costs a quadrant of the
        # Leaper's and wasn't needed once narrowing kept the shapes' extent)
        pad = bank in PAD_BANKS or (bank, img) in PAD_IMAGES
        vb = 2 if BLEED_ROWS and bank in BLEED_BANKS else 1 if pad else 0
        # the rotating banks' images get a border column on each side, which
        # their parts span (frame(): BLEED repeats the edge there); the others
        # are packed tight (the PSX maps a part's texture exactly either way)
        hb = 1 if bank in BLEED_BANKS or pad else 0
        gd = 1 if bank in GUARD_BANKS or (bank, img) in GUARD_BANKS else 0
        q, x, y = self._alloc(w + 2 * (hb + gd), h + 2 * max(vb, gd))
        x += hb + gd
        y += max(vb, gd)
        if vb and bleed & 4:
            self.pages[q][y - 1][x:x + w] = rows[0]
        if vb and bleed & 8:
            self.pages[q][y + h][x:x + w] = rows[-1]
        for yy, r in enumerate(rows):
            self.pages[q][y + yy][x:x + w] = r
            # the edge column copied into the part's border (BLEED)
            if bleed & 1:
                self.pages[q][y + yy][x - 1] = r[0]
            if bleed & 2:
                self.pages[q][y + yy][x + w] = r[-1]
        self.placed[key] = (q, x, y, w, h)
        self.requests.append(key)
        return self.placed[key]

    def prepack(self, stage, keys):
        """Places the given images (keys from another sheet's requests) tallest
        first, which packs far tighter than placing them as frames ask."""
        sized = []
        for key in keys:
            rows = self._pixels(stage, *key)
            if key[0] in TRIM_BANKS and key[1] not in TRIM_BANKS[key[0]]:
                rows = _trim(rows)[0]
            sized.append((len(rows), len(rows[0]), key))
        for _, _, key in sorted(sized, key=lambda t: (-t[0], -t[1])):
            self._place(stage, *key)

    def palette_block(self, stage, bank):
        """Reserves all of a bank's palettes, in the Saturn's order, as
        consecutive cluts: its parts then use base + the Saturn palette index,
        so an entity's palette offset picks a colour variant as the Saturn's
        clutBase offset does. Returns the base."""
        if bank not in self.blocks:
            self.blocks[bank] = self.clut_base + len(self.cluts)
            for colours in stage.palettes(bank):
                stp = 0x8000 if bank in STP_BANKS else 0
                self.cluts.append(tuple(0 if j == 0 or not c else (c & 0x7FFF | stp) or 0x8000
                                        for j, c in enumerate(colours)))
        return self.blocks[bank]

    def frame(self, stage, bank, frames, index, pal_shift=0, squeeze=(1, 1)):
        """pal_shift is added to the parts' Saturn palette numbers (for frames
        the Saturn draws with a negative clutBase offset, which the PSX can't
        take: see the Human Face Tree's leaves). squeeze (num, den): the frame
        narrowed further, x num / den of the 4/5 (gdn_assets SCENE_SQUEEZE)."""
        pals = stage.palettes(bank)
        parts = []
        # narrowed from their edges, not centre and width: parts that touch on
        # the Saturn (a whip, a skeleton) share a PSX column edge too, where
        # rounding each part alone opened gaps between them
        spans = []
        joins = []  # JOIN_BANKS: per part, where its kept pixels came from
        imgs = []  # (JOIN_GROUPS: each join's image, for the report)
        for attr, cx, cy, img in stage.frame(frames, index):
            sw, sh = stage.image(bank, img)[:2]
            spans.append((round((cx - sw / 2) * 4 * squeeze[0] / (5 * squeeze[1])),
                          round((cx + sw / 2) * 4 * squeeze[0] / (5 * squeeze[1])),
                          cy - sh // 2, cy - sh // 2 + sh))
        for i, (attr, cx, cy, img) in enumerate(stage.frame(frames, index)):
            # (4: a narrower look's own copy of the image, see squeeze)
            flip = (2 if attr & 0x10 else 0) | (1 if attr & 0x20 else 0) | \
                (4 if tuple(squeeze) != (1, 1) else 0)
            left, right, top, bottom = spans[i]
            nw = max(1, right - left)
            NW_MAX[(bank, img, flip)] = max(nw, NW_MAX.get((bank, img, flip), 0))
            if bank in BLEED_BANKS:
                # the edges another part of the frame meets (see BLEED)
                bleed = 0
                for j, (l2, r2, t2, b2) in enumerate(spans):
                    if j != i and t2 < bottom and top < b2:
                        if abs(r2 - left) <= 1 and l2 < left:
                            bleed |= 1
                        if abs(l2 - right) <= 1 and r2 > right:
                            bleed |= 2
                    if j != i and l2 < right and left < r2:
                        if abs(b2 - top) <= 1 and t2 < top:
                            bleed |= 4
                        if abs(t2 - bottom) <= 1 and b2 > bottom:
                            bleed |= 8
                BLEED[(bank, img, flip)] = BLEED.get((bank, img, flip), 0) | bleed
            q, u, v, w, h = self._place(stage, bank, img, flip, nw)
            tpage, quad = self.quadrants[q]
            # a trimmed image (TRIM_BANKS): its content's place in the image
            nw_key = max(nw, NW_MAX.get((bank, img, flip), nw))
            tdx, tdy = TRIM.get((bank, img, flip, nw_key), (0, 0))
            sh = stage.image(bank, img)[1]
            # the rotating banks' parts span a border column on each side (and
            # a row above and below with BLEED_ROWS; see _place)
            hb = 1 if bank in BLEED_BANKS else 0
            vb = 1 if BLEED_ROWS and bank in BLEED_BANKS else 0
            parts.append({
                "flags": 0,
                "x": left - hb + tdx + PART_DX.get((bank, img), 0) * (-1 if flip & 2 else 1) +
                     FRAME_DX.get((bank, index, img), 0), "y": (cy - sh // 2 + tdy if (tdx, tdy) != (0, 0) or
                                           bank in TRIM_BANKS else cy - h // 2) - vb,
                "width": w + 2 * hb, "height": h + 2 * vb,
                "clut": (self.blocks[bank] + ((attr >> 8) + pal_shift) % len(pals)
                         if bank in self.blocks
                         else self._clut(pals[((attr >> 8) + pal_shift) % len(pals)])),
                "tileset": tpage << 2 | quad,
                "left": u - hb, "top": v - vb, "right": u + w + hb, "bottom": v + h + vb,
            })
            if bank in JOIN_BANKS or bank in JOIN_GROUPS:
                assert not hb and (tdx, tdy) == (0, 0), "JOIN_BANKS: no BLEED / TRIM banks"
                sw = stage.image(bank, img)[0]
                rows, cols = self._narrowed(stage, bank, img, nw_key)
                sx0, sy0 = cx - sw // 2, cy - sh // 2
                pos = {}  # Saturn pixel -> its PSX column in the part
                for yy in range(sh):
                    for j in range(len(rows[0])):
                        if rows[yy][j] and j < len(cols[yy]):
                            c = cols[yy][j]
                            X = sx0 + ((sw - 1 - c) if flip & 2 else c)
                            Y = sy0 + ((sh - 1 - yy) if flip & 1 else yy)
                            pos[(X, Y)] = (len(rows[0]) - 1 - j) if flip & 2 else j
                joins.append([parts[-1], pos, sum(1 for r in rows for v in r if v),
                              (bank, index, img) in FRAME_DX])
                imgs.append(img)
        if joins and bank in JOIN_BANKS:
            self._join(joins)
        if bank in JOIN_GROUPS:
            JOIN_INFO[(bank, index)] = list(zip(joins, imgs))
        # the Saturn draws a frame's parts in order (the last on top); the PSX
        # links each into the ordering table's head (src/dra/4B758.c addPrim),
        # so its first part ends up on top: store them the other way round
        return parts[::-1]

    @staticmethod
    def _join_need(joins, i, others):
        """(best move, its count, count for 0) for part i against the parts
        others, by _join's rule (None: no join, or an overlay)"""
        part, pos, area, pinned = joins[i]
        over = sum(1 for p in pos if any(p in joins[k][1] for k in others))
        if not others or over * 2 >= len(pos):
            return None
        score = {}
        for (X, Y), xo in pos.items():
            for k in others:
                bpos, bx0 = joins[k][1], joins[k][0]["x"]
                for dX in (-1, 0, 1):
                    for dY in (-1, 0, 1):
                        b = bpos.get((X + dX, Y + dY))
                        if b is None or (dX, dY) == (0, 0) or (X, Y) in bpos:
                            continue
                        need = (bx0 + b) - (part["x"] + xo) - dX
                        if -2 <= need <= 2:
                            score[need] = score.get(need, 0) + 1
        if not score:
            return None
        best = max(score, key=lambda k: (score[k], -abs(k)))
        return best, score[best], score.get(0, 0)

    @staticmethod
    def _join(joins):
        """JOIN_BANKS: moves each part (largest first) by up to 2 px so the
        pixels touching another part across a Saturn join keep their offset"""
        order = sorted(range(len(joins)), key=lambda i: -joins[i][2])
        done = []
        for i in order:
            part, pos, area, pinned = joins[i]
            # an overlay (an eye on a face): most of it on top of placed parts
            over = sum(1 for p in pos if any(p in joins[k][1] for k in done)) if done else 0
            if done and not pinned and over * 2 < len(pos):
                score = {}
                for (X, Y), xo in pos.items():
                    for k in done:
                        bpos, bx0 = joins[k][1], joins[k][0]["x"]
                        for dX in (-1, 0, 1):
                            for dY in (-1, 0, 1):
                                b = bpos.get((X + dX, Y + dY))
                                if b is None or (dX, dY) == (0, 0) or (X, Y) in bpos:
                                    continue
                                need = (bx0 + b) - (part["x"] + xo) - dX
                                if -2 <= need <= 2:
                                    score[need] = score.get(need, 0) + 1
                if score:
                    best = max(score, key=lambda k: (score[k], -abs(k)))
                    if best and score[best] > score.get(0, 0) and score[best] >= 3:
                        part["x"] += best
            done.append(i)

    def image_part(self, stage, bank, img, dx, dy, colours, flip=0):
        """A part for one image whose top-left corner sits at (dx, dy), with
        the given 16 colours (e.g. a colour lookup table); flip as frame()'s
        (2 left-right, 1 top-bottom: stored flipped)."""
        q, u, v, w, h = self._place(stage, bank, img, flip)
        sw = stage.image(bank, img)[0]
        tpage, quad = self.quadrants[q]
        return {
            "flags": 0, "x": round((dx + sw / 2) * 4 / 5 - w / 2), "y": dy,
            "width": w, "height": h, "clut": self._clut(colours, semi=True),
            "tileset": tpage << 2 | quad,
            "left": u, "top": v, "right": u + w, "bottom": v + h,
        }

    def quadrant_pixels(self, q):
        """4bpp, 128x128, as LoadTPage takes it (low nibble first)."""
        out = bytearray()
        for row in self.pages[q]:
            for x in range(0, 128, 2):
                out.append(row[x] | row[x + 1] << 4)
        return bytes(out)

    def used_quadrants(self):
        return max(p[0] for p in self.placed.values()) + 1 if self.placed else 0


def check_join_groups():
    """JOIN_GROUPS: each list's parts together, every part against the
    others; fails on one that would want moving (JOIN_BY_EYE parts
    skipped)"""
    bad = []
    for bank, groups in JOIN_GROUPS.items():
        for frames in groups:
            joins, where = [], []
            for f in frames:
                for e, img in JOIN_INFO.get((bank, f), []):
                    joins.append(e)
                    where.append((f, img))
            for i in range(len(joins)):
                if (bank,) + where[i] in JOIN_BY_EYE:
                    continue
                r = PsxSpriteSheet._join_need(joins, i, [k for k in range(len(joins)) if k != i])
                if r and r[0] and r[1] > r[2] and r[1] >= 3:
                    f, img = where[i]
                    bad.append("bank 0x%08X frame %d image %d: %+d px off what it meets in frames"
                               " %d-%d (%d joins say so, %d say it is right): FRAME_DX[bank, %d, %d]"
                               % (bank, f, img, r[0], frames[0], frames[-1], r[1], r[2], f, img))
    for b in bad:
        print("FAIL join groups: " + b)
    if bad:
        raise SystemExit("saturn_sprites: parts drawn together do not meet (JOIN_GROUPS)")
    if JOIN_GROUPS:
        print("OK join groups: %d banks" % len(JOIN_GROUPS))
