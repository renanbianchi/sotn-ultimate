#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""SOTN Ultimate: the minimap's character frames (the Minimap popup's Frame
row; src/minimap/minimap.c draws them).

One frame per character, in the palette of that character's HUD (the clut
its HUD draws with), written into an empty part of the VRAM image its game
loads: texture page 0x18 (x 512, y 256), checked empty in VRAM dumps of
each character's game (2026-12-02) and in the files themselves:

  Gold   (Alucard)       43x31  F_GAME   x 552 y 384  u160 v128  clut 0x100
  Bronze (Richter)       47x35  F_GAME2  x 532 y 448  u80  v192  clut 0x101
  Vine   (Saturn Maria)  51x35  F_GAME2  x 556 y 424  u176 v168  clut 0x108
  Silver (PSP Maria)     50x36  F_GAME2  x 992 y 448  u128 v192  clut 0x101
                                  (tpage 0x1F: only her game draws it; the
                                  Saturn Maria's effects use that VRAM)

(Alucard's game leaves x 512-575 rows 448-511 empty: his first place, y 424,
lost its lower half. Saturn Maria's HUD holder is drawn from u128-165 of
that page: her frame starts at u176, clear of it, her plate / digits (rows
136-167) and her bars (u240).)

Each is centred on the 43x31 box, the map 3 px in (37x25). The parts that
are the game's art are read from the disc's files here: Alucard's gold band
and corner knot (F_GAME, his HUD page: tpage 0x1F u129-134 / u155), Richter's
bronze band and stud rail (F_GAME2, his hearts box: tpage 0x1B rows 2 and 4).
Saturn Maria's Vine is the author's own frame cut from her HUD holder's vines,
kept as a recipe (VINE_*: positions only). The rest (PSP Maria's crosses and
bevel, Richter's corners) is drawn here from palette indices. Index 0 is see-through.
Output: build/us/F_GAME.BIN, and build/us/F_GAME2.BIN updated in place
(after gen_mar_hud.py).
"""
import math
import os
import struct

ROOT = os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
F1_SRC = os.path.join(ROOT, "disks/us/BIN/F_GAME.BIN")
F1_OUT = os.path.join(ROOT, "build/us/F_GAME.BIN")
F2_OUT = os.path.join(ROOT, "build/us/F_GAME2.BIN")

# F_GAME / F_GAME2: 32 chunks of 32x128 halfwords (cd.c D_800AC958)
CHUNK_X = [0x200, 0x220, 0x200, 0x220, 0x240, 0x260, 0x240, 0x260, 0x280,
           0x2A0, 0x280, 0x2A0, 0x2C0, 0x2E0, 0x2C0, 0x2E0, 0x300, 0x320,
           0x300, 0x320, 0x340, 0x360, 0x340, 0x360, 0x380, 0x3A0, 0x380,
           0x3A0, 0x3C0, 0x3E0, 0x3C0, 0x3E0]


def chunk_offset(hx, vy):
    for i, x in enumerate(CHUNK_X):
        y = ((i << 6) & 0x80) + 0x100
        if x <= hx < x + 32 and y <= vy < y + 128 and i != 0x1A:
            return i * 0x2000 + (vy - y) * 64 + (hx - x) * 2
    raise ValueError((hx, vy))


def px(data, page_x, u, v):
    """4bpp index at (u, v) of the texture page at VRAM x page_x, y 256"""
    off = chunk_offset(page_x + u // 4, 256 + v)
    return (struct.unpack_from("<H", data, off)[0] >> (4 * (u % 4))) & 15


def hexrow(data, page_x, us, v):
    return "".join("%X" % px(data, page_x, u, v) for u in us)


def frame(W, H, corner, top, left, hband=None, vband=None):
    """a W x H frame from one corner (mirrored to the others) and the edge
    bands (outside in); hband / vband: (band index, repeating pattern)"""
    out = [[0] * W for _ in range(H)]

    def put(x, y, c):
        if c != ".":
            out[y][x] = int(c, 16)
    ch, cw = len(corner), len(corner[0])
    for x in range(cw, W - cw):
        for i, c in enumerate(top):
            if hband and i == hband[0]:
                c = hband[1][(x - cw) % len(hband[1])]
            put(x, i, c)
            put(x, H - 1 - i, c)
    for y in range(ch, H - ch):
        for i, c in enumerate(left):
            if vband and i == vband[0]:
                c = vband[1][(y - ch) % len(vband[1])]
            put(i, y, c)
            put(W - 1 - i, y, c)
    for y in range(ch):
        for x in range(cw):
            c = corner[y][x]
            put(x, y, c)
            put(W - 1 - x, y, c)
            put(x, H - 1 - y, c)
            put(W - 1 - x, H - 1 - y, c)
    return out


def decal(out, pat, cx, cy):
    h, w = len(pat), len(pat[0])
    for j, r in enumerate(pat):
        for i, c in enumerate(r):
            if c != ".":
                out[cy - h // 2 + j][cx - w // 2 + i] = int(c, 16)


def gold(f1):
    # his HUD page (tpage 0x1F, x 960): the subweapon frame's corner knot and
    # its straight gold lines
    knot = [hexrow(f1, 960, range(129, 135), v).replace("0", ".")
            for v in range(3, 9)]
    band = "".join("%X" % px(f1, 960, 155, v) for v in range(3, 6))
    # (palette 0x100's colours 6-9 are his cloak's: the cloak colours and the
    # rainbow cloak's cycle change them; their near twins 12 13 1 11 never
    # change: player report 2026-12-02)
    stable = str.maketrans("6789", "CD1B")
    knot = [r.translate(stable) for r in knot]
    band = band.translate(stable)
    return frame(43, 31, knot, band, band)


def bronze(f2):
    # his REST panel's border (black, tan, its navy) with bronze corner
    # brackets, all in clut 0x101 (6 black, D / C tans, 2 the panel's navy
    # 0xBC00; A / E bronze)
    W, H = 47, 35
    out = frame(W, H, [".....", ".....", "..666", "..6DC", "..6C2"],
                "..6C2", "..6C2")
    br = frame(W, H, ["66666", "6AAE6", "6A666", "6E6..", "666.."], ".....",
               ".....")
    for y in range(H):
        for x in range(W):
            if br[y][x]:
                out[y][x] = br[y][x]
    return out


# the author's own Vine frame (2026-12-02): pieces of her HUD holder's vines
# (gen_mar_hud.py's holder, tpage 0x18 u128-165 v136-231) cut, turned and
# placed by hand. Kept as a recipe, no pixels: per piece, its orientation
# (frame x, y -> holder a*x + b*y + dx, c*x + d*y + dy) and offset; per
# frame pixel, its piece (VINE_MAP: "." = see-through). Rebuilt from the
# disc's art here, identical to the author's frame (checked 2026-12-02)
VINE_ORI = [(1, 0, 0, 1), (-1, 0, 0, 1), (1, 0, 0, -1), (-1, 0, 0, -1),
            (0, 1, 1, 0), (0, -1, 1, 0), (0, 1, -1, 0), (0, -1, -1, 0)]
VINE_PIECES = [(0, (-19, 32)), (0, (14, 32)), (1, (55, 12)), (2, (7, 31)), (0, (10, -17)), (2, (-11, 34)), (4, (-4, 1)), (5, (43, -13)), (5, (45, 13)), (1, (53, -29)), (7, (43, 70)), (5, (43, 24)), (4, (9, -12)), (0, (10, -2)), (6, (-21, 103)), (0, (-32, 7)), (4, (15, -1)), (5, (42, 27)), (5, (61, 22)), (0, (-10, -25))]
VINE_SYMS = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"
VINE_MAP = [
    "...................................................",
    "....DDBDDBDDDDDDBDDDMAD.MMC..Q...CCC..F............",
    "..BBDDDDDDDDDBDDDDDDAFDCCCCCCCACCCCACCCCCCCAAAAAA..",
    ".BBBDDDDDDDDDDDDDDDDDADCCCCCCACCCCCCCCCCCCCACAAAA..",
    ".BBBQN.N...............................M.MPAAAAAA..",
    ".BBBNNN.................................MGGAAA.AAA.",
    "BBBBQ.....................................CAGA.AAAA",
    "BBBB.......................................AAA..AA.",
    "BBBB.......................................AAA.....",
    "B.BB......................................AAAAA....",
    "BBBB.....................................AAAAAA....",
    "BBBB.....................................AAAAAA....",
    "BBBB......................................AAAA.....",
    ".BBB.......................................AA......",
    "..BB.......................................AA......",
    "BBBB.......................................AAA.....",
    "BBBB.......................................AAA.A...",
    "BBBB.......................................AAAAAA..",
    "BBBB.......................................ALAAAA..",
    "BBIB.......................................AFAAAA..",
    "BRIB.......................................AAAAAA..",
    "B.IB.......................................AAA.AA..",
    "B.GB.......................................AFA..AA.",
    "BBGB.......................................AFAA.AA.",
    "BBIB.......................................APAA.AA.",
    "BBIB.......................................AAA.AA..",
    "BLBB.......................................AAK.AA..",
    "B.BB.......................................AAA.AA..",
    "BBLBD.....................................KAKA.AA..",
    "BBBBIIK.................................LHKAGA.AA..",
    "BBBBEL.I...............................H.CRAKA..A..",
    "BBBBEEEEEEBEBEEEEEEEEAEFJJOHHFAFFFHAAIHCGJHAIA.....",
    "BBEBEEEEEEEEEEEEEEEEEEEFFJFFJFCACGRGGHOSJJPACA.....",
    "BB.B....K..S...OOLGGT.FGJHH.FGCOGAHH..FFCFC........",
    "B..B...............................................",
]


def vine(f2):
    out = []
    for y, row in enumerate(VINE_MAP):
        line = []
        for x, s in enumerate(row):
            if s == ".":
                line.append(0)
                continue
            o, (dx, dy) = VINE_PIECES[VINE_SYMS.index(s)]
            a, b, c, d = VINE_ORI[o]
            line.append(px(f2, 512, 128 + a * x + b * y + dx,
                           136 + c * x + d * y + dy))
        out.append(line)
    return out


def silver():
    # her bevel (clut 0x101: dark grey, white, grey) and her HUD's cross on
    # the top and bottom edges
    W, H = 47, 35
    out = frame(W, H, [".....", ".....", "..444", "..477", "..47F"],
                "..47F", "..47F")
    cross = [".444.", ".474.", "44744", "47774", "44744", ".474.", ".474.",
             ".444."]
    decal(out, cross, W // 2, 3)
    decal(out, cross, W // 2, H - 4)
    return out


# the author's corner curls on Silver (2026-12-02): pieces of her own HUD sheet
# (hud_en, PSP maria.bin, extracted by build_mar2.sh), turned and placed by
# hand over the drawn frame, which sits at (2, 1) of the 50x36 result.
# Recipe as Vine's: per piece an orientation (VINE_ORI) and offset; per
# pixel ("." = the drawn frame's) a piece letter or a palette index digit
SILVER_PIECES = [(1, (30, -2)), (1, (60, -2)), (6, (7, 56)), (2, (62, 7)), (0, (24, 12)), (1, (51, 1)), (7, (125, 101)), (7, (9, 42))]
SILVER_MAP = [
    "........................CCC............DFE........",
    ".....................................CCCHCDCC.....",
    "...CDDC.............................DHCCCCDCFC....",
    "..AG...D............................FF...CCC.D....",
    "..GD.DD....................................BFD....",
    "..AAA.......................................FB....",
    ".EHA.......................................8.G....",
    ".EAA..............................................",
    ".EEA..............................................",
    "..EA..............................................",
    "..EG..............................................",
    "...E..............................................",
    "..................................................",
    "..................................................",
    "..................................................",
    "..................................................",
    "..................................................",
    "..................................................",
    "..................................................",
    "..................................................",
    "..................................................",
    "..................................................",
    "..................................................",
    "..................................................",
    "..................................................",
    "...AA.........................................BB..",
    "..AA...........................................BB.",
    "..AA...........................................BB.",
    ".AAA...........................................BBB",
    ".AAA...........................................BBB",
    "..AAA.........................................BBB.",
    "..AAA.........................................BBB.",
    "..AAAAAA...................................BBBBBB.",
    "...AAAAA...................................BBBBB..",
    "..................................................",
    "..................................................",
]
HUD_EN_PNG = os.path.join(ROOT, "assets/maria/hud_en.png")


def silver_edit(drawn):
    from PIL import Image
    sheet = Image.open(HUD_EN_PNG).load()
    out = [[0] * 50 for _ in range(36)]
    for y, row in enumerate(drawn):
        for x, c in enumerate(row):
            out[y + 1][x + 2] = c
    for y, row in enumerate(SILVER_MAP):
        for x, s in enumerate(row):
            if s == ".":
                continue
            if s.isdigit():
                out[y][x] = int(s)
                continue
            o, (dx, dy) = SILVER_PIECES[VINE_SYMS.index(s)]
            a, b, c, d = VINE_ORI[o]
            out[y][x] = sheet[a * x + b * y + dx, c * x + d * y + dy] & 15
    return out


def write(data, img, vx, vy):
    H, W = len(img), len(img[0])
    hw = (W + 3) // 4
    for y in range(H):
        for hx in range(hw):
            off = chunk_offset(vx + hx, vy + y)
            assert struct.unpack_from("<H", data, off)[0] == 0, (vx + hx, vy + y)
            val = 0
            for k in range(4):
                x = hx * 4 + k
                if x < W:
                    val |= img[y][x] << (4 * k)
            struct.pack_into("<H", data, off, val)


def main():
    f1 = bytearray(open(F1_SRC, "rb").read())
    f2 = bytearray(open(F2_OUT, "rb").read())
    assert len(f1) == len(f2) == 0x42000
    write(f1, gold(f1), 552, 384)
    write(f2, bronze(f2), 532, 448)
    write(f2, vine(f2), 556, 424)
    write(f2, silver_edit(silver()), 992, 448)
    open(F1_OUT, "wb").write(f1)
    open(F2_OUT, "wb").write(f2)
    print("minimap frames: Gold in F_GAME, Bronze / Vine / Silver in F_GAME2")


if __name__ == "__main__":
    main()
