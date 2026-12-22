#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""SOTN Ultimate: the Screen "Full" area files. paul_met's Quality Hack
tiles (mods/sotn-ultimate/tools/fullscreen_tiles.txt) written into copies
of this build's area files: each area's copy in its own file beside the
area's on the disc (build/us/FS_<A>.BIN -> ST/<A>/FS_<A>.BIN, after <A>.BIN;
its tileset's copy FF_<A>.BIN after F_<A>.BIN; config/disk.us.lba), so an
area loads from one place with either setting: one long seek less per
area load with Full on (two where the tileset has a copy; GDB seek trace,
2026-12-14). build/us/FS.BIN (BIN/FS.BIN) keeps the variants and the
live switch's records. Plus the tables the resident module switches with
(src/screen/fullscreen.c):

  build/us/mod/resident/fullscreen_stages.h
      {classic sector, Full sector, stage id} per area: DRA's stage table
      (g_StagesLba[id].ovlOff) gets the Full copy while Full is on
  build/us/mod/resident/fullscreen_stage_patches.h
      the variants src/dra/cd.c loads by their own sector (BO6RIC2, CENP):
      entries for the code-value table (the sector immediate in cd.c)

A recipe line is written where the build's bytes still have its CRC32;
the others are skipped and reported (that data changed in this build).
The sectors come from include/lba_us.h, the per-area copies' from the last
disc image (build/sotn.us.bin: lba_us.h does not name them): before a file
is on the disc its entries stay out (build_disc.sh builds again when
lba_us.h changes, as it does when files are added; --check compares the
tables with the final image).
Run again after anything patches the area files (--update: FS.BIN keeps
its layout; prints "changed" when it differs)."""
import math
import os
import re
import struct
import sys
import zlib

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../..")
os.chdir(ROOT)
RECIPE = "mods/sotn-ultimate/tools/fullscreen_tiles.txt"
RECIPE_MOD = "mods/sotn-ultimate/tools/fullscreen_tiles_mod.txt"
OUT = "build/us/FS.BIN"
HDIR = "build/us/mod/resident/"
BOSSES = {"BO0", "BO1", "BO2", "BO3", "BO4", "BO5", "BO6", "BO7", "MAR",
          "RBO0", "RBO1", "RBO2", "RBO3", "RBO4", "RBO5", "RBO6", "RBO7",
          "RBO8"}
# the variants cd.c loads instead of an area file: (file, the area whose
# tiles it has, how much of it is the program, its lba_us.h sector)
VARIANTS = [("BO6RIC2", "BO6", None, "OFF_BIN_BO6RIC2"),
            ("CENP", "CEN", 0x60000, "OFF_BIN_CENP")]

ids = {}
game_h = open("include/game.h", encoding="utf-8").read()
for name, val in re.findall(r"STAGE_(\w+) = (0x[0-9A-Fa-f]+),", game_h):
    ids[name] = int(val, 16)
for name, base in re.findall(r"STAGE_(\w+) = STAGE_(\w+) \| STAGE_INVERTEDCASTLE_FLAG", game_h):
    ids[name] = ids[base] | 0x20
lba = {}
# the per-area copies' sectors on the last image (ISO 9660 over raw sectors)
IMAGE = "build/sotn.us.bin"


def image_files(path):
    """{ISO path: (sector, bytes)} of every file on a raw 2352 image"""
    out = {}
    if not os.path.exists(path):
        return out
    f = open(path, "rb")

    def sec(n):
        f.seek(n * 2352 + 24)
        return f.read(2048)

    def walk(lba_, size, prefix):
        d = b"".join(sec(lba_ + k) for k in range((size + 2047) // 2048))
        i = 0
        while i < len(d):
            n = d[i]
            if n == 0:
                i = (i // 2048 + 1) * 2048
                continue
            r = d[i:i + n]
            name = r[33:33 + r[32]].decode("ascii", "replace").split(";")[0]
            if name not in ("\x00", "\x01"):
                el, es = struct.unpack_from("<II", r, 2)[0], struct.unpack_from("<I", r, 10)[0]
                if r[25] & 2:
                    walk(el, es, prefix + name + "/")
                else:
                    out[prefix + name] = (el, es)
            i += n
    pvd = sec(16)
    root = pvd[156:156 + 34]
    walk(struct.unpack_from("<I", root, 2)[0], struct.unpack_from("<I", root, 10)[0], "")
    return out


IMG_FILES = image_files(IMAGE)
if os.path.exists("include/lba_us.h"):
    for name, val in re.findall(r"#define (\w+) (0x[0-9A-Fa-f]+)", open("include/lba_us.h").read()):
        lba[name] = int(val, 16)

# the recipes: {area: [(section, object, offset, crc, bytes)]}, his then
# ours (fullscreen_tiles_mod.txt: our own fixes, checked against his tiles)
warps = {}  # {area: [warp directive fields]} (fullscreen_tiles_mod.txt)
# uncover ROOM bg|fg R0 R1 C0 C1 IF|IFZERO ROW COL | IFDATA OBJECT OFFSET | IFFLAG N [OPEN T,T,...]: those cells (a cover
# drawn by this recipe) go back to the area's own tiles (or OPEN's) while the room's
# foreground cell (ROW, COL) holds a tile (something the game opens while
# playing: the prologue's secret stairs), and the cover comes back when it
# is empty again (src/screen/fullscreen.c)
uncovers = {}
# hide ROOM FUNC IF|IFZERO ROW COL | IFDATA OBJECT OFFSET | IFFLAG N: while Full is on and the trigger is not
# (IFFLAG: the castle flag g_CastleFlags[N] set; read as a byte)
# met, the area's entities run by FUNC (its map's symbol) draw nothing (their
# frame kept, put back once it is): sprites waiting where the bars hid them
# (the prologue's secret stairs) (src/screen/fullscreen.c)
hides = {}
# copyrow ROOM fg|bg|both DST SRC: the layer's row DST gets row SRC's tiles
# (negative: from the bottom, -1 the last row): the Saturn port's rooms were
# drawn for a 224-line screen, and the rows past it are empty
copyrows = {}
# recoll ROOM fg|bg ROW C0 C1 ID,ID,... COLL: the row's cells C0-C1 become
# new tile ids, each drawn as the listed tile (its tileset cell and palette)
# with collision COLL (hex): a cover over a passage, rock in front that the
# player still goes through (Outer Wall room 6: the secret elevator's shaft
# under the chicken wall, 2026-12-18). Ids: free ones, as retint's
recolls = {}


def read_recipe(path):
    out = {}
    area = None
    for ln in open(path, encoding="utf-8"):
        ln = ln.split("#", 1)[0].strip()
        if not ln:
            continue
        if ln.startswith("["):
            area = ln[1:-1]
            out.setdefault(area, [])
            continue
        if ln.startswith(("warp ", "mirror ", "palette ", "shade ", "retint ", "chrcopy ")):
            warps.setdefault(area, []).append(ln.split())
            continue
        if ln.startswith("uncover "):
            uncovers.setdefault(area, []).append(ln.split()[1:])
            continue
        if ln.startswith("recoll "):
            recolls.setdefault(area, []).append(ln.split()[1:])
            continue
        if ln.startswith("copyrow "):
            copyrows.setdefault(area, []).append(ln.split()[1:])
            continue
        if ln.startswith("hide "):
            hides.setdefault(area, []).append(ln.split()[1:])
            continue
        sec, obj, off, crc, data = ln.split()
        out[area].append((sec, obj, int(off, 16), int(crc, 16), bytes.fromhex(data)))
    return out


recipe = read_recipe(RECIPE)
for area, rows in read_recipe(RECIPE_MOD).items():
    recipe.setdefault(area, []).extend(rows)


# --- new tiles drawn from the area's own art (warp / mirror) -------------
# warp ROOM fg|bg R0 R1 C0 C1 CR0 CNR CC0 CNC ID:PAGE:CELL,...
# The room's layer (fg or bg) gets new tiles over rows R0-R1, columns
# C0-C1 (row by row: tile id, tileset page and 16x16 cell for each; the
# ids and cells must be unused). Their art is drawn from the crop around
# them (rows CR0.., columns CC0..): the outline in the region runs from the
# left neighbour's (or, where the row under the region starts with sky,
# from there) to the right neighbour's, eased, with the bumps of the
# outline to the right; each region pixel column copies the column
# mirrored across the region's right edge, slid so its outline lands on
# the new one. So no pixels are stored: only where to draw and from what.
def u32(b, o):
    return struct.unpack_from("<I", b, o)[0]


class Tileset:
    """the area's tileset as LoadStageTileset places F_xx.BIN in VRAM:
    32 blocks of 32 x 128 halfwords; page p = blocks 4p..4p+3"""

    def __init__(self, f):
        self.f = f

    def at(self, p, g):
        cx, cy = (g & 15) * 16, (g >> 4) * 16
        blk = p * 4 + (1 if cx >= 128 else 0) + (2 if cy >= 128 else 0)
        return blk * 0x2000 + (cy % 128) * 64 + (cx % 128) // 2

    def get(self, p, g):
        o = self.at(p, g)
        out = []
        for y in range(16):
            row = []
            for b in self.f[o + y * 64:o + y * 64 + 8]:
                row += [b & 15, b >> 4]
            out.append(row)
        return out

    def put(self, p, g, px):
        o = self.at(p, g)
        if any(self.f[o + y * 64:o + y * 64 + 8] != bytes(8) for y in range(16)):
            sys.exit("FAIL fullscreen tiles: cell %X:%02X is not blank" % (p, g))
        for y in range(16):
            for x in range(0, 16, 2):
                self.f[o + y * 64 + x // 2] = px[y][x] | px[y][x + 1] << 4


# chrcopy PAGE U V W H FROMPAGE FU FV: in the area's Full tileset, the
# W x H texels at (U, V) of page PAGE become a copy of those at (FU, FV) of
# FROMPAGE (texels: 4bpp pixels, 256 x 256 a page; the pages as the stage's
# sprite parts and tiles see them). A sprite's art past the bars: the Outer
# Wall chicken wall's stray stroke and its rows under the shaft
# (2026-12-18)
def texel(f, p, u, v):
    blk = p * 4 + (1 if u >= 128 else 0) + (2 if v >= 128 else 0)
    return blk * 0x2000 + (v % 128) * 64 + (u % 128) // 2, u & 1


def chrcopy(ts, fields):
    p, u, v, w, h, fp, fu, fv = (int(x) for x in fields)
    src = []
    for y in range(h):
        row = []
        for x in range(w):
            o, hi = texel(ts.f, fp, fu + x, fv + y)
            row.append(ts.f[o] >> 4 if hi else ts.f[o] & 15)
        src.append(row)
    for y in range(h):
        for x in range(w):
            o, hi = texel(ts.f, p, u + x, v + y)
            n = src[y][x]
            ts.f[o] = (ts.f[o] & 0x0F) | n << 4 if hi else (ts.f[o] & 0xF0) | n


def layer_of(buf, room, layer):
    """(layout, width, gfxPage, gfxIndex, clut, collision) of a room's layer"""
    base = 0x80180000
    ld = u32(buf, u32(buf, 0x20) - base + room * 8 + (4 if layer == "bg" else 0)) - base
    lay, tdef, rect = u32(buf, ld) - base, u32(buf, ld + 4) - base, u32(buf, ld + 8)
    w = ((rect >> 12 & 63) - (rect & 63) + 1) * 16
    return (lay, w) + tuple(u32(buf, tdef + k * 4) - base for k in range(4))


def tile_count(L):
    """how many tile ids the layer's tile definition arrays hold (the gaps
    between them where they follow one another; a retail stage's: 0x1000)"""
    gaps = [d for d in (L[3] - L[2], L[4] - L[3], L[5] - L[4]) if 0 < d < 0x1000]
    return min(gaps) if gaps else 0x1000


def new_tiles(buf, ts, L, cells, news, clut_of):
    """draw {(row, col): 16x16 indexes} as the new tiles NEWS (ID:PAGE:CELL,
    in order) and put them in the layout"""
    lay, w, page, gfx, clut, coll = L
    for (R, C), (t, p, g) in zip(sorted(cells), news):
        if t >= tile_count(L):
            sys.exit("FAIL fullscreen tiles: tile %X is past the tile arrays" % t)
        if buf[page + t] or buf[gfx + t] or buf[clut + t]:
            sys.exit("FAIL fullscreen tiles: tile %X is in use" % t)
        ts.put(p, g, cells[(R, C)])
        buf[page + t], buf[gfx + t], buf[clut + t], buf[coll + t] = p, g, clut_of, 0
        struct.pack_into("<H", buf, lay + (R * w + C) * 2, t)


# mirror ROOM fg|bg ROW C0 C1 ID:PAGE:CELL,...
# Row ROW, columns C0-C1 become new tiles: the row under them mirrored
# upwards (so they join it without a line: a cloud the bars cut flat goes
# on past the screen's top), each pixel row slid sideways so the art/sky
# edges stay where they are at the join instead of folding back.
def mirror(buf, ts, fields):
    room, layer, R, c0, c1 = int(fields[0]), fields[1], int(fields[2]), int(fields[3]), int(fields[4])
    news = [tuple(int(v, 16) for v in n.split(":")) for n in fields[5].split(",")]
    L = layer_of(buf, room, layer)
    lay, w, page, gfx, clut = L[:5]
    T = lambda r, c: struct.unpack_from("<H", buf, lay + (r * w + c) * 2)[0]
    W = w * 16
    below = [[0] * W for _ in range(16)]  # row R+1's pixels
    for c in range(w):
        t = T(R + 1, c)
        if t:
            P = ts.get(buf[page + t], buf[gfx + t])
            for y in range(16):
                below[y][c * 16:c * 16 + 16] = P[y]

    def edges(row):
        return [x for x in range(1, W) if (row[x - 1] == 0) != (row[x] == 0)]

    ref = edges(below[0])
    cells = {(R, c): [[0] * 16 for _ in range(16)] for c in range(c0, c1 + 1)}
    for y in range(16):
        row = below[15 - y]  # the mirrored pixel row
        e = edges(row)
        for x in range(c0 * 16, (c1 + 1) * 16):
            sh = 0
            if e and ref:
                k = min(range(len(e)), key=lambda i: abs(e[i] - x))
                j = min(range(len(ref)), key=lambda i: abs(ref[i] - e[k]))
                if abs(ref[j] - e[k]) < 24:
                    sh = e[k] - ref[j]
            cells[(R, x // 16)][y][x % 16] = row[min(W - 1, max(0, x + sh))]
    new_tiles(buf, ts, L, cells, news, buf[clut + T(R + 1, c0)])


# --- tiles redrawn with new palettes (palette / shade / retint) -----------
# The tileset file's last 16 pixel rows of its first four pages are the
# area's palettes (clut k at VRAM x (k % 16) * 16, y 240 + k / 16: the game
# reads them into g_Clut when it loads the tiles), so a new palette goes in
# an empty slot of the Full tileset copy, made from the area's own colours.
def clut_at(k):
    x, y = (k % 16) * 16, 240 + k // 16
    return ((x // 64) * 4 + (1 if x % 64 >= 32 else 0) + 2) * 0x2000 + (y % 128) * 64 + (x % 32) * 2


def get_clut(ts, k):
    return list(struct.unpack_from("<16H", ts.f, clut_at(k)))


def put_clut(ts, k, cols):
    if any(get_clut(ts, k)):
        sys.exit("FAIL fullscreen tiles: palette %d is in use" % k)
    struct.pack_into("<16H", ts.f, clut_at(k), *cols)


# palette NEW SRC I=J,...: palette NEW is palette SRC with colour I set to
# its colour J (an edge line drawn in a colour the tile uses nowhere else
# becomes the stone around it)
def palette(buf, ts, fields, made):
    new, src = int(fields[0]), int(fields[1])
    cols = get_clut(ts, src)
    for kv in fields[2].split(","):
        i, j = (int(v) for v in kv.split("="))
        cols[i] = get_clut(ts, src)[j]
    put_clut(ts, new, cols)


def lum(v):
    return (v & 31) * 3 + (v >> 5 & 31) * 6 + (v >> 10 & 31)


def tile_px(buf, ts, L, t):
    return ts.get(buf[L[2] + t], buf[L[3] + t])


# shade NEW ROOM TILE R0 R1 [LIKE TILE2] (a TILE: hex id, or @X,Y the
# foreground tile at that cell): palette NEW redraws TILE as the
# band its pixel rows R0-R1 show: the colours that fill whole pixel rows
# (stripes) all become the band's commonest shade (TILE2's, so two tiles
# side by side match), the speckled ones keep their light/dark order among
# the band's shades: the tile repeated under itself carries the band on
def band_main(buf, ts, L, t, r0, r1):
    P = tile_px(buf, ts, L, t)
    cnt = {}
    for y in range(r0, r1 + 1):
        for i in P[y]:
            if i:
                cnt[i] = cnt.get(i, 0) + 1
    return P, cnt, max(cnt, key=lambda i: cnt[i])


def tile_ref(buf, L, s):
    """a tile id (hex), or @X,Y: the tile at cell (X, Y) of the room's
    layer L, so a rule survives the Saturn ports' converters renumbering
    their tiles (the Garden's column table, 2026-12-12)"""
    if not s.startswith("@"):
        return int(s, 16)
    x, y = (int(v) for v in s[1:].split(","))
    return struct.unpack_from("<H", buf, L[0] + (y * L[1] + x) * 2)[0]


def shade(buf, ts, fields, made):
    new, room, r0, r1 = int(fields[0]), int(fields[1]), int(fields[3]), int(fields[4])
    L = layer_of(buf, room, "fg")
    t = tile_ref(buf, L, fields[2])
    pl = get_clut(ts, buf[L[4] + t])
    P, cnt, main = band_main(buf, ts, L, t, r0, r1)
    main_col = pl[main]
    if len(fields) > 6 and fields[5] == "LIKE":
        t2 = tile_ref(buf, L, fields[6])
        _, _, m2 = band_main(buf, ts, L, t2, r0, r1)
        main_col = get_clut(ts, buf[L[4] + t2])[m2]
    band = sorted(cnt, key=lambda i: lum(pl[i]))
    stripe = set(i for y in range(16) for i in set(P[y]) if i and P[y].count(i) >= 12)
    speck = sorted(set(i for y in range(16) for i in P[y] if i and i not in stripe), key=lambda i: lum(pl[i]))
    cols = pl[:]
    for i in stripe:
        cols[i] = main_col
    for k, i in enumerate(speck):
        cols[i] = pl[band[min(len(band) - 1, k * len(band) // max(1, len(speck)))]]
    put_clut(ts, new, cols)


# retint ROOM fg|bg R0 R1 C0 C1 CLUT NEW: in rows R0-R1, columns C0-C1, the
# tiles drawn with palette CLUT become new tile ids (the same tile and
# palette elsewhere reuses its id): the same tileset cell and collision,
# drawn with palette NEW. The ids: unused ones (no definition, in no room's
# layout), from the top down, picked here (the Saturn ports' converters
# change which ids they use)
def free_ids(buf, L):
    page, gfx, cl = L[2], L[3], L[4]
    used = set()
    base = 0x80180000
    tl = u32(buf, 0x20) - base
    for room in range(256):
        for k in (0, 4):
            o = tl + room * 8 + k
            if o + 4 > len(buf):
                break
            ld = u32(buf, o) - base
            if not (0 <= ld < len(buf) - 12):
                continue
            lay, rect = u32(buf, ld) - base, u32(buf, ld + 8)
            w = ((rect >> 12 & 63) - (rect & 63) + 1) * 16
            h = ((rect >> 18 & 63) - (rect >> 6 & 63) + 1) * 16
            if 0 <= lay and lay + w * h * 2 <= len(buf) and w > 0 and h > 0:
                used.update(struct.unpack_from("<%dH" % (w * h), buf, lay))
    # (only ids inside the area's tile arrays: the four arrays lie one after
    # another, so an id past their length wrote into the next array and, for
    # the collisions, into the data after them: the Garden's sprite frames,
    # garbled sprites in Full, 2026-12-12)
    n = tile_count(L)
    # (nor ids with a collision: the Garden's closed red door is tile 0's art,
    # all zeros, with collision 3, written by the door's code, in no layout:
    # it became a recoloured floor tile in Full, 2026-12-12)
    return [t for t in range(min(0xFFF, n - 1), 0x100, -1)
            if t not in used and not (buf[page + t] or buf[gfx + t] or buf[cl + t]
                                      or buf[L[5] + t])]


def retint(buf, ts, fields, made):
    room, layer, r0, r1, c0, c1, clut, new = int(fields[0]), fields[1], *(int(v) for v in fields[2:8])
    L = layer_of(buf, room, layer)
    lay, w, page, gfx, cl, coll = L
    ids = made.setdefault("free", free_ids(buf, L))
    for r in range(r0, r1 + 1):
        for c in range(c0, c1 + 1):
            o = lay + (r * w + c) * 2
            t = struct.unpack_from("<H", buf, o)[0]
            if not t or buf[cl + t] != clut:
                continue
            if (t, new) not in made:
                if not ids:
                    sys.exit("FAIL fullscreen tiles: no free tile ids left")
                n = ids.pop(0)
                if buf[page + n] or buf[gfx + n] or buf[cl + n]:
                    sys.exit("FAIL fullscreen tiles: tile %X is in use" % n)
                buf[page + n], buf[gfx + n], buf[cl + n], buf[coll + n] = buf[page + t], buf[gfx + t], new, buf[coll + t]
                made[(t, new)] = n
            struct.pack_into("<H", buf, o, made[(t, new)])


def recoll(buf, fields, made):
    room, layer, R, c0, c1 = int(fields[0]), fields[1], int(fields[2]), int(fields[3]), int(fields[4])
    srcs = [int(v, 16) for v in fields[5].split(",")]
    cv = int(fields[6], 16)
    if len(srcs) != c1 - c0 + 1:
        sys.exit("FAIL fullscreen tiles: recoll %s: %d ids for %d cells" % (fields, len(srcs), c1 - c0 + 1))
    L = layer_of(buf, room, layer)
    lay, w, page, gfx, cl, coll = L
    ids = made.setdefault("free", free_ids(buf, L))
    for c, t in zip(range(c0, c1 + 1), srcs):
        if (t, "coll", cv) not in made:
            if not ids:
                sys.exit("FAIL fullscreen tiles: no free tile ids left")
            n = ids.pop(0)
            buf[page + n], buf[gfx + n], buf[cl + n], buf[coll + n] = buf[page + t], buf[gfx + t], buf[cl + t], cv
            made[(t, "coll", cv)] = n
        struct.pack_into("<H", buf, lay + (R * w + c) * 2, made[(t, "coll", cv)])


def data_addr(area, obj, off):
    """OBJECT's .data in the area's map + OFFSET (an IFDATA trigger: a
    static the area's code sets, e.g. the prologue's button flag)"""
    pre = "bo" if area in BOSSES else "st"
    for m in open(map_path(area), encoding="utf-8"):
        q = re.match(r"\s*\.data\s+0x([0-9a-f]+)\s+0x[0-9a-f]+\s+build/us/(\S+)$", m)
        if q and q.group(2) == obj:
            return int(q.group(1), 16) + off
    sys.exit("FAIL fullscreen tiles: %s .data not in %s's map" % (obj, area))


def warp(buf, ts, fields):
    room, layer = int(fields[0]), fields[1]
    r0, r1, c0, c1, cr0, cnr, cc0, cnc = (int(v) for v in fields[2:10])
    news = [tuple(int(v, 16) for v in n.split(":")) for n in fields[10].split(",")]
    base = 0x80180000
    ld = u32(buf, u32(buf, 0x20) - base + room * 8 + (4 if layer == "bg" else 0)) - base
    lay, tdef, rect = u32(buf, ld) - base, u32(buf, ld + 4) - base, u32(buf, ld + 8)
    w = ((rect >> 12 & 63) - (rect & 63) + 1) * 16
    page, gfx, clut, coll = (u32(buf, tdef + k * 4) - base for k in range(4))
    T = lambda r, c: struct.unpack_from("<H", buf, lay + (r * w + c) * 2)[0]
    H, W = cnr * 16, cnc * 16
    img = [[0] * W for _ in range(H)]
    clut_of = None
    for r in range(cnr):
        for c in range(cnc):
            R, C = cr0 + r, cc0 + c
            inreg = r0 <= R <= r1 and c0 <= C <= c1
            t = T(R, C)
            if t and clut_of is None and not inreg:
                clut_of = buf[clut + t]
            if inreg or not t:
                continue
            P = ts.get(buf[page + t], buf[gfx + t])
            for y in range(16):
                img[r * 16 + y][c * 16:c * 16 + 16] = P[y]
    X0, X1 = (c0 - cc0) * 16, (c1 - cc0 + 1) * 16
    Y0, Y1 = (r0 - cr0) * 16, (r1 - cr0 + 1) * 16

    def top_at(x):
        return next((y for y in range(H) if img[y][x] > 0), H)

    xa, ya = X0 - 1, top_at(X0 - 1)
    yr = top_at(X1)
    for x in range(X0, X1):
        if Y1 < H and img[Y1][x] == 0:
            xa, ya = x, Y1
    prof = [top_at(x) for x in range(X1, W)]
    n = len(prof)
    trend = [prof[0] + (prof[-1] - prof[0]) * i / max(1, n - 1) for i in range(n)]
    dev = [p - t for p, t in zip(prof, trend)]
    tops = {}
    for x in range(X0, X1):
        if x <= xa:
            tops[x] = Y1
        else:
            s_ = 0.5 - 0.5 * math.cos(math.pi * (x - xa) / (X1 - xa))
            tops[x] = int(round(ya + (yr - ya) * s_ + dev[(x - X1) % n] * s_))
    for x in range(X0, X1):
        ty = max(tops[x], Y0)
        sx = min(W - 1, X1 + (X1 - 1 - x))
        st = top_at(sx)
        for y in range(Y0, Y1):
            if y < ty:
                img[y][x] = 0
                continue
            k = min(H - 1, st + (y - ty))
            v = img[k][sx]
            while v <= 0 and k < H - 1:  # (ran into sky: keep going down)
                k += 1
                v = img[k][sx]
            img[y][x] = v
    i = 0
    for R in range(r0, r1 + 1):
        for C in range(c0, c1 + 1):
            t, p, g = news[i]
            i += 1
            if t >= tile_count(L):
                sys.exit("FAIL fullscreen tiles: tile %X is past the tile arrays" % t)
            if T(R, C) == t:
                pass  # (a second run over the same buffer)
            elif buf[page + t] or buf[gfx + t] or buf[clut + t]:
                sys.exit("FAIL fullscreen tiles: tile %X is in use" % t)
            oy, ox = (R - cr0) * 16, (C - cc0) * 16
            ts.put(p, g, [img[oy + y][ox:ox + 16] for y in range(16)])
            buf[page + t], buf[gfx + t], buf[clut + t], buf[coll + t] = p, g, clut_of, 0
            struct.pack_into("<H", buf, lay + (R * w + C) * 2, t)


# the Saturn port's areas, built by the mod in the unused TE slots (their maps
# under build/us/mod)
SATURN_MAPS = {"TE1": "gdn", "TE2": "prs", "TE3": "rgdn", "TE4": "rprs", "TE5": "slb"}


def map_path(area):
    if area in SATURN_MAPS:
        n = SATURN_MAPS[area]
        return "build/us/mod/%s/st%s.map" % (n, n)
    pre = "bo" if area in BOSSES else "st"
    return "build/us/%s%s.map" % (pre, area.lower())


def anchors(area):
    """{(section, object): its offset in the area file}"""
    pre = "bo" if area in BOSSES else "st"
    out = {}
    for m in open(map_path(area), encoding="utf-8"):
        q = re.match(r"\s*(\.\w+)\s+0x(8[0-9a-f]{7})\s+0x([0-9a-f]+)\s+build/us/(\S+)$", m)
        if q and int(q.group(3), 16):
            out[(q.group(1), q.group(4))] = int(q.group(2), 16) - 0x80180000
    return out


def tiled(src, area, length=None):
    buf = bytearray(open("build/us/%s.BIN" % src, "rb").read())
    if length:
        buf = buf[:length]
    at = anchors(area)
    done = skipped = 0
    for sec, obj, off, crc, data in recipe[area]:
        if (sec, obj) not in at:
            sys.exit("FAIL fullscreen tiles: %s %s %s not in its map" % (area, sec, obj))
        p = at[(sec, obj)] + off
        if zlib.crc32(buf[p:p + len(data)]) != crc:
            skipped += len(data)
            continue
        buf[p:p + len(data)] = data
        done += len(data)
    if skipped:
        print("fullscreen tiles: %s: %d bytes skipped (changed in this build)" % (src, skipped))
    if src == area:
        for fl in copyrows.get(area, []):
            room, which, dst, srcrow = int(fl[0]), fl[1], int(fl[2]), int(fl[3])
            for layer in (("fg", "bg") if which == "both" else (which,)):
                try:
                    L = layer_of(buf, room, layer)
                except struct.error:
                    continue
                lay, w = L[0], L[1]
                if not (0 <= lay < len(buf)):
                    continue
                h = (len(buf) - lay) // (w * 2)
                ld = u32(buf, u32(buf, 0x20) - 0x80180000 + room * 8 + (4 if layer == "bg" else 0)) - 0x80180000
                rect = u32(buf, ld + 8)
                h = ((rect >> 18 & 63) - (rect >> 6 & 63) + 1) * 16
                d, sr = dst % h, srcrow % h
                buf[lay + d * w * 2:lay + (d + 1) * w * 2] = buf[lay + sr * w * 2:lay + (sr + 1) * w * 2]
                done += w * 2
    if src == area:
        made = {}
        for fl in recolls.get(area, []):
            recoll(buf, fl, made)
    chr_ = None
    if src == area and area in warps:
        ts = Tileset(bytearray(open("build/us/F_%s.BIN" % area, "rb").read()))
        made = {}
        for fields in warps[area]:
            if fields[0] == "chrcopy":
                chrcopy(ts, fields[1:])
            elif fields[0] in ("palette", "shade", "retint"):
                {"palette": palette, "shade": shade, "retint": retint}[fields[0]](buf, ts, fields[1:], made)
            else:
                (warp if fields[0] == "warp" else mirror)(buf, ts, fields[1:])
        chr_ = bytes(ts.f)
    return bytes(buf), done, chr_


blob = bytearray()
stages = []  # (classic sector, full rel sector, stage id, 0 area / 1 tileset)
variants = []  # (lba name, rel sector)
total = 0
fulldata = {}
fullchr = {}
area_files = {}  # {build/us file: bytes}
for area in sorted(recipe):
    data, n, chr_ = tiled(area, area)
    fulldata[area] = data
    total += n
    pre = "BOSS" if area in BOSSES else "ST"
    # (its own file beside the area's: entries (lba name, ISO path, ...))
    area_files["FS_%s.BIN" % area] = data + bytes(-len(data) % 0x800)
    stages.append(("%s_%s_BIN_OFF" % (pre, area), "%s/%s/FS_%s.BIN" % (pre, area, area), ids[area], 0))
    if chr_:  # its tileset with the new tiles (F_xx.BIN)
        area_files["FF_%s.BIN" % area] = chr_
        stages.append(("%s_%s_F_BIN_OFF" % (pre, area), "%s/%s/FF_%s.BIN" % (pre, area, area), ids[area], 1))
        fullchr[area] = chr_
for src, area, length, name in VARIANTS:
    data, n, _ = tiled(src, area, length)
    variants.append((name, len(blob) // 0x800))
    blob += data + bytes(-len(data) % 0x800)

# --- the switch in place (src/screen/fullscreen.c ModFsLive) -----------
# Per area, what its Full copy changes, for the resident to swap into the
# area in RAM when the Screen setting changes while it is loaded (the pause
# menu): records {u32 where, u16 halfwords n, u16 0, n Classic halfwords, n
# Full ones}, packed in self-contained 2 KB sectors (a zero word ends one).
# Where: a RAM address (the area file at 0x80180000; a halfword is swapped
# only while it holds the other version: a broken wall keeps its tiles), or
# VRAM 0x1000_0000 | y << 10 | x (its tileset copy: a line of LoadStageTileset's
# blocks, written whole; bit 27: in the palettes' rows, also g_Clut[0]).
# n is even (VRAM loads are whole words).
TILESET_X = [0x200, 0x220, 0x200, 0x220, 0x240, 0x260, 0x240, 0x260, 0x280, 0x2A0, 0x280,
             0x2A0, 0x2C0, 0x2E0, 0x2C0, 0x2E0, 0x300, 0x320, 0x300, 0x320, 0x340, 0x360,
             0x340, 0x360, 0x380, 0x3A0, 0x380, 0x3A0, 0x3C0, 0x3E0, 0x3C0, 0x3E0]  # cd.c D_800AC958


def runs(a, b, start, end, gap=2):
    """[(first, last+1)] byte offsets of the halfwords where a and b differ
    in [start, end), runs at most gap halfwords apart joined, both ends on
    4-byte steps from start (whole words)"""
    out = []
    for i in range(start, end, 2):
        if a[i:i + 2] != b[i:i + 2]:
            if out and i - out[-1][1] <= gap * 2:
                out[-1][1] = i + 2
            else:
                out.append([i, i + 2])
    return [(max(start, lo - (lo - start) % 4), min(end, hi + (hi - start) % 4)) for lo, hi in out]


def diff_stream(area):
    recs = []  # (where, classic bytes, full bytes)
    a = open("build/us/%s.BIN" % area, "rb").read()
    b = fulldata[area]
    for lo, hi in runs(a, b, 0, min(len(a), len(b)) & ~3):
        recs.append((0x80180000 + lo, a[lo:hi], b[lo:hi]))
    if area in fullchr:
        fa = open("build/us/F_%s.BIN" % area, "rb").read()
        fb = fullchr[area]
        for line in range(len(fb) // 64):
            o = line * 64
            if fa[o:o + 64] == fb[o:o + 64]:
                continue
            blk, ln = divmod(o, 0x2000)
            for lo, hi in runs(fa, fb, o, o + 64):
                x = TILESET_X[blk] + (lo - o) // 2
                y = (0x80 if blk & 2 else 0) + ln // 64
                clut = 1 << 27 if y >= 0xF0 and 0x200 <= x < 0x300 else 0
                recs.append((0x10000000 | clut | y << 10 | x, fa[lo:hi], fb[lo:hi]))
    sectors = []
    cur = bytearray()
    for where, ca, cb in recs:
        while ca:
            room = 0x800 - len(cur) - 4 - 8
            n = min(len(ca) // 2, room // 4 & ~1)
            if n < 2 or (where >> 28 == 1 and n < len(ca) // 2):
                sectors.append(cur + bytes(0x800 - len(cur)))
                cur = bytearray()
                continue
            cur += struct.pack("<IHH", where, n, 0) + ca[:n * 2] + cb[:n * 2]
            ca, cb, where = ca[n * 2:], cb[n * 2:], where + n * 2
    if cur:
        sectors.append(cur + bytes(0x800 - len(cur)))
    return b"".join(sectors)


diffs = []  # (rel sector, stage id, sectors)
for area in sorted(recipe):
    d = diff_stream(area)
    if d:
        if len(d) // 0x800 > 255:
            sys.exit("FAIL fullscreen tiles: %s's switch over 255 sectors" % area)
        diffs.append((len(blob) // 0x800, ids[area], len(d) // 0x800))
        blob += d

old = open(OUT, "rb").read() if os.path.exists(OUT) else None
changed = old != blob
if changed:
    open(OUT, "wb").write(blob)
for name, data in area_files.items():
    p = "build/us/" + name
    if not os.path.exists(p) or open(p, "rb").read() != data:
        open(p, "wb").write(data)
        changed = True
if "--update" in sys.argv:
    print("fullscreen tiles: FS.BIN + area copies %s" % ("changed" if changed else "same"))
    sys.exit(0)
if "--check" in sys.argv:
    # the tables against the final image (build_disc.sh, after the last disk)
    bad = [name for name, path, sid, kind in stages
           if path not in IMG_FILES or name not in lba]
    tab = open(HDIR + "fullscreen_stages.h").read() if os.path.exists(HDIR + "fullscreen_stages.h") else ""
    for name, path, sid, kind in stages:
        if path in IMG_FILES and name in lba and \
                ("{0x%04X, 0x%04X, 0x%02X, %d}," % (lba[name], IMG_FILES[path][0], sid, kind)) not in tab:
            bad.append(path)
    if bad:
        sys.exit("FAIL fullscreen tiles: the tables don't match the image: %s" % " ".join(bad[:6]))
    print("OK   fullscreen tiles: %d area copies at their sectors on the image" % len(stages))
    sys.exit(0)

fs = lba.get("OFF_BIN_FS")


def stage_aliases(sid):
    """every stage id whose DRA stage-table entry loads the same area file
    (STAGE_TOP_ALT after the castle-turning video, NO1_ALT, the demos and
    load stages...): each gets the same switch"""
    dra = open("build/us/DRA.BIN", "rb").read()
    row = lambda i: 0x800A3AD8 - 0x800A0000 + i * 0x2C
    ovl = struct.unpack_from("<I", dra, row(sid) + 4)[0]
    return [i for i in range(0x60) if struct.unpack_from("<I", dra, row(i) + 4)[0] == ovl]


os.makedirs(HDIR, exist_ok=True)
with open(HDIR + "fullscreen_stages.h", "w") as f:
    f.write("// generated by mods/sotn-ultimate/tools/gen_fullscreen_stages.py\n")
    for name, path, sid, kind in stages:
        if name not in lba or path not in IMG_FILES:
            continue  # (not on the disc yet: the next build's run)
        full_sector = IMG_FILES[path][0]
        if full_sector > 0xFFFF or lba[name] > 0xFFFF:
            sys.exit("FAIL fullscreen tiles: sector over 16 bits")
        # (one entry per file: fullscreen.c points every stage id whose table
        # entry holds its sector, the aliases included; one per alias filled
        # the resident's high part, 2026-12-18)
        f.write("{0x%04X, 0x%04X, 0x%02X, %d},\n" % (lba[name], full_sector, sid, kind))

# the switch in place: {its records' first sector, stage, sectors}
with open(HDIR + "fullscreen_diffs.h", "w") as f:
    f.write("// generated by mods/sotn-ultimate/tools/gen_fullscreen_stages.py\n")
    for rel, sid, n in diffs if fs else []:
        for s_ in stage_aliases(sid):
            f.write("{0x%04X, 0x%02X, %d},\n" % (fs + rel, s_, n))

# cd.c's sector immediates for the variants (li reg, OFF_BIN_X: ori or
# addiu from $zero) in DRA's code
# the uncover directives: {background cells, the foreground cell that opens
# them, stage, rows, columns, layer width, the area's own tiles, the cover}
with open(HDIR + "fullscreen_uncover.h", "w") as f:
    f.write("// generated by mods/sotn-ultimate/tools/gen_fullscreen_stages.py\n")
    for area, items in sorted(uncovers.items()):
        a_ = open("build/us/%s.BIN" % area, "rb").read()
        full_ = fulldata[area]
        for fl in items:
            room, layer = int(fl[0]), fl[1]
            r0, r1, c0, c1 = (int(v) for v in fl[2:6])
            when0 = 1 if fl[6] == "IFZERO" else 0
            trig = None
            if fl[6] == "IFDATA":
                trig = data_addr(area, fl[7], int(fl[8], 16))
            elif fl[6] == "IFFLAG":  # castle flag N (a byte)
                trig = 0x8003BDEC + int(fl[7], 0)  # g_CastleFlags (dra.map)
                when0 |= 2
            else:
                fr, fc = int(fl[7]), int(fl[8])
            Lb = layer_of(bytearray(a_), room, layer)
            Lf = layer_of(bytearray(a_), room, "fg")
            n_ = (r1 - r0 + 1) * (c1 - c0 + 1)
            if n_ > 16:
                sys.exit("FAIL fullscreen tiles: uncover over 16 cells")
            cells = [(r, c) for r in range(r0, r1 + 1) for c in range(c0, c1 + 1)]
            T = lambda d, r, c: struct.unpack_from("<H", d, Lb[0] + (r * Lb[1] + c) * 2)[0]
            orig = [T(a_, r, c) for r, c in cells] + [0] * (16 - n_)
            k_ = 8 if fl[6] == "IFFLAG" else 9
            if len(fl) > k_ + 1 and fl[k_] == "OPEN":  # the open state's own tiles
                orig = [int(v, 16) for v in fl[k_ + 1].split(",")]
                if len(orig) != n_:
                    sys.exit("FAIL fullscreen tiles: uncover OPEN needs %d tiles" % n_)
                orig += [0] * (16 - n_)
            cover = [T(full_, r, c) for r, c in cells] + [0] * (16 - n_)
            f.write("{0x%08X, 0x%08X, 0x%02X, %d, %d, %d, %d, {%s}, {%s}},\n" % (
                0x80180000 + Lb[0] + (r0 * Lb[1] + c0) * 2,
                trig or 0x80180000 + Lf[0] + (fr * Lf[1] + fc) * 2,
                ids[area], r1 - r0 + 1, c1 - c0 + 1, when0, Lb[1],
                ", ".join("0x%X" % v for v in orig), ", ".join("0x%X" % v for v in cover)))

with open(HDIR + "fullscreen_hide.h", "w") as f:
    f.write("// generated by mods/sotn-ultimate/tools/gen_fullscreen_stages.py\n")
    for area, items in sorted(hides.items()):
        a_ = open("build/us/%s.BIN" % area, "rb").read()
        pre = "bo" if area in BOSSES else "st"
        mp = open(map_path(area), encoding="utf-8").read()
        for fl in items:
            room, func, cond = int(fl[0]), fl[1], fl[2]
            m = re.search(r"0x([0-9a-f]+)\s+" + re.escape(func) + r"\n", mp)
            if not m:
                sys.exit("FAIL fullscreen tiles: %s not in %s's map" % (func, area))
            Lf = layer_of(bytearray(a_), room, "fg")
            if cond == "IFDATA":
                trig = data_addr(area, fl[3], int(fl[4], 16))
            elif cond == "IFFLAG":
                trig = 0x8003BDEC + int(fl[3], 0)  # g_CastleFlags (dra.map)
            else:
                trig = 0x80180000 + Lf[0] + (int(fl[3]) * Lf[1] + int(fl[4])) * 2
            f.write("{0x%s, 0x%08X, 0x%02X, %d},\n" % (
                m.group(1).upper(), trig,
                ids[area], (1 if cond == "IFZERO" else 0) | (2 if cond == "IFFLAG" else 0)))

with open(HDIR + "fullscreen_stage_patches.h", "w") as f:
    f.write("// generated by mods/sotn-ultimate/tools/gen_fullscreen_stages.py\n")
    if fs:
        text = None
        for m in open("build/us/dra.map", encoding="utf-8"):
            q = re.match(r"\s*\.text\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+build/us/src/dra/cd\.c\.o$", m)
            if q:
                text = (int(q.group(1), 16), int(q.group(2), 16))
        if not text:
            sys.exit("FAIL fullscreen tiles: cd.c.o not in build/us/dra.map")
        dra = open("build/us/DRA.BIN", "rb").read()
        for name, rel in variants:
            classic, full = lba[name], fs + rel
            hits = []
            for a in range(text[0], text[0] + text[1], 4):
                w = struct.unpack_from("<I", dra, a - 0x800A0000)[0]
                op, rs = w >> 26, (w >> 21) & 31
                if rs == 0 and w & 0xFFFF == classic and (
                        op == 0x0D or (op == 0x09 and classic < 0x8000 and full < 0x8000)):
                    hits.append((a, w))
            if len(hits) != 1:
                sys.exit("FAIL fullscreen tiles: %d loads of %s (0x%X) in cd.c" % (len(hits), name, classic))
            a, w = hits[0]
            f.write("FS_PATCH(0x%08X, 0x%04X, 0x%04X, 0x%04X, 0xFF),\n" % (a, w >> 16, classic, full))

print("fullscreen tiles: %d bytes in %d areas + %d variants, %d area files, FS.BIN %d sectors%s" % (
    total, len(stages), len(variants), len(area_files), len(blob) // 0x800,
    "" if fs else " (no OFF_BIN_FS yet: tables empty)"))
