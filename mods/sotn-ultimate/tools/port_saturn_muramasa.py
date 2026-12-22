#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# Saturn port mod: add the Saturn Muramasa's sword wave to weapon 56.
#
# The PS1's Muramasa swing throws a ring of nine fading quads that follow
# Alucard (src/weapon/w_056.c func_ptr_80170004). The Saturn's throws a red
# crescent instead: WEAPON0 slot 56, sprite frames 81-91 of its first bank,
# drawn from its images 6-9 (as is or flipped upside down) in palette 8. The
# C (w_056.c, Saturn balance) draws them as frames 81-91 of w_056_1.
#
# The art page (assets/weapon/f_056.png; f1_056.png for the left hand) has no
# room for the whole images (64 rows tall), but its bottom 40 rows of the left
# half are empty in retail: each image, narrowed to PS1 proportions (narrow()
# below), is cut into bands of 8 rows trimmed to
# their content and the bands packed there; a frame draws an image as one
# part per band. Upside-down copies are not stored: their parts use the part
# flip (flag 1, src/dra/4B758.c) with the bands in reverse order.
#
# The palette goes to clut 23 of the hand's 24 (w_056 uses 0-6 and 10-18);
# its colours are mods/sotn-ultimate/src/items/weapon/mod/w_056_saturn.h,
# which the C loads into the clut when it throws a crescent.
#
# Idempotent: clears the strip and truncates the animset back to its 81
# retail frames before adding.
import json
import os
import sys

import png

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import port_saturn_weapon as P  # noqa: E402

ROOT = P.ROOT
PNGS = [os.path.join(ROOT, "assets/weapon/f_056.png"),
        os.path.join(ROOT, "assets/weapon1/f1_056.png")]
ANIM = os.path.join(ROOT, "assets/weapon/w_056_1.animset.json")
HDR = os.path.join(ROOT, "mods/sotn-ultimate/src/items/weapon/mod/w_056_saturn.h")
RETAIL_FRAMES = 81
FRAMES = range(81, 92)
IMAGES = (6, 7, 8, 9)
SAT_PAL = 8
CLUT = 23
STRIP_X, STRIP_Y, STRIP_W, STRIP_H = 1, 88, 127, 40  # (column 0 stays free)
BAND = 8

sw = P.SaturnWeapon(56)
bank, table, _ = sw.bank_list[0]


def narrow(rows):
    """To 4 of every 5 columns, each taking the brightest of the columns it
    covers (palette 8 runs dark to bright with the index). Sampling column
    centres (PsxSpriteSheet._pixels) broke the darker pixels the Saturn art
    has along the crescent's inner edge into loose dark specks."""
    w = len(rows[0])
    nw = w * 4 // 5
    spans = [(x * w // nw, max(x * w // nw + 1, -(-(x + 1) * w // nw)))
             for x in range(nw)]
    return [[max(r[a:b]) for a, b in spans] for r in rows]


# the bands: image -> [(y in the image, x0, rows trimmed to x0..)]
bands = {}
for img in IMAGES:
    rows = narrow(sw.image(bank, img)[2])
    bands[img] = []
    for y in range(0, len(rows), BAND):
        band = rows[y:y + BAND]
        xs = [x for x in range(len(rows[0])) if any(r[x] for r in band)]
        if xs:
            bands[img].append((y, xs[0], [r[xs[0]:xs[-1] + 1] for r in band]))

# shelf packing, widest first
strip = [[0] * STRIP_W for _ in range(STRIP_H)]
shelves = [0] * (STRIP_H // BAND)  # used width of each shelf
placed = {}  # (img, y) -> (u, v)
for img, y, x0, rows in sorted(((i, y, x0, r) for i in IMAGES for y, x0, r in bands[i]),
                               key=lambda t: -len(t[3][0])):
    w = len(rows[0])
    s = next((k for k, used in enumerate(shelves) if used + w <= STRIP_W), None)
    assert s is not None, "the crescent doesn't fit the free strip"
    for yy, r in enumerate(rows):
        strip[s * BAND + yy][shelves[s]:shelves[s] + w] = r
    placed[(img, y)] = (STRIP_X + shelves[s], STRIP_Y + s * BAND)
    shelves[s] += w

for path in PNGS:
    width, height, pix, meta = png.Reader(filename=path).read()
    pix = [list(r) for r in pix]
    assert (width, height) == (256, 128) and meta.get("bitdepth") == 8, path
    for y in range(STRIP_H):
        pix[STRIP_Y + y][STRIP_X:STRIP_X + STRIP_W] = strip[y]
    with open(path, "wb") as f:
        png.Writer(width, height, palette=meta["palette"], bitdepth=8).write(f, pix)

# the frames (positions narrowed from the parts' edges, as PsxSpriteSheet.frame)
frames = json.load(open(ANIM))[:RETAIL_FRAMES]
assert len(frames) == RETAIL_FRAMES
for i in FRAMES:
    parts = []
    for attr, cx, cy, img in sw.frame(table, i):
        assert attr & 0x10 == 0 and attr >> 8 == SAT_PAL, (i, hex(attr))
        iw, ih = sw.image(bank, img)[:2]
        left = round((cx - iw / 2) * 4 / 5)
        top = cy - ih // 2
        flip = 1 if attr & 0x20 else 0
        for y, x0, rows in bands[img]:
            u, v = placed[(img, y)]
            w, h = len(rows[0]), len(rows)
            parts.append({
                "flags": flip, "x": left + x0,
                "y": top + (ih - y - h if flip else y),
                "width": w, "height": h, "clut": CLUT, "tileset": 0,
                "left": u, "top": v, "right": u + w, "bottom": v + h,
            })
    # (the PS1 draws a frame's first part on top: PsxSpriteSheet.frame)
    frames.append(parts[::-1])
with open(ANIM, "w") as f:
    json.dump(frames, f, indent=2)

colours = [0 if j == 0 else P.psx_colour(c, False)
           for j, c in enumerate(sw.palettes(bank)[SAT_PAL])]
os.makedirs(os.path.dirname(HDR), exist_ok=True)
with open(HDR, "w") as f:
    f.write("// generated by mods/sotn-ultimate/tools/port_saturn_muramasa.py\n")
    f.write("#define W056_SAT_CLUT %d\n" % CLUT)
    f.write("#define W056_SAT_FRAME0 %d\n" % FRAMES[0])
    f.write("static u16 w056_sat_colours[16] = {%s};\n"
            % ", ".join("0x%04X" % c for c in colours))
print("w_056: Saturn crescent, %d bands, shelves %s" % (len(placed), shelves))
