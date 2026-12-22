#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""SOTN Ultimate: the Japanese dub's area name banners (include/mod/
jp_banner.h, 2026-12-13). Made at build time from the player's own
discs, no game data in the repository:

- the US disc's leftover Japanese banners (its stage files keep seven:
  Colosseum, Catacombs, Abandoned Mine, Royal Chapel, Nightmare, Long
  Library, Castle Keep), as they are (the Mine's two halves joined);
- the Saturn's banners (Alchemy Lab, Marble Gallery, Olrox, Cursed Prison):
  their kanji line scaled to the PS1 size;
- the rest composed: kanji cut from those banners, else the Saturn's
  KANJI.FON (16x16, smoothed and slanted); the English line from the
  originals' letters, and letters drawn here in their style.

The Japanese names are read from the discs (the US file select's leftover
Japanese save-screen list in ST/SEL/SEL.BIN, the Saturn TITLE.PRG's for its
own areas) by offset; the two no disc has (時計塔, and our 逆さ時計塔: 
2026-12-13) are spelled by their Shift-JIS codes.

usage: jp_banners.py table OUT.h          the resident's area bits
       jp_banners.py files BLOB.elf BLOB.bin OUT.bin [PREVIEW.png]
                                          MOD_JPB_SIZE files, slot g_StageId
"""
import os
import re
import struct
import subprocess
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "../../.."))
sys.path.insert(0, HERE)

JPB_ADDR = 0x801E8000
JPB_MAGIC = 0x3142504A
JPB_SIZE = 4 * 0x800
PIC_MAX = 0x0C00

US_SEL = os.path.join(ROOT, "disks/us/ST/SEL/SEL.BIN")
SAT_TITLE = os.path.join(ROOT, "disks/saturn/TITLE.PRG")


def jp(ref):
    """a Japanese name: ("sel"|"sat", offset, bytes) or ("sjis", hex)"""
    if ref[0] == "sjis":
        return bytes.fromhex(ref[1]).decode("cp932")
    if ref[0] == "cat":
        return "".join(jp(r) for r in ref[1:])
    d = open(US_SEL if ref[0] == "sel" else SAT_TITLE, "rb").read()
    return d[ref[1]:ref[1] + ref[2]].decode("cp932")


# area: (key, stage id, area file, its banner's flag (None: castle_flags.h
# <KEY>_STAGE_FLAG, "inv": mod_inv_names.h), name, English, art)
# art: ("us", stage) the US disc's Japanese banner as it is; ("sat",) the
# Saturn banner's kanji line (by name); ("comp",) composed


def areas():
    clock = ("sjis", "8E9E8C769383")  # 時計塔
    ids = stage_ids()
    return [(a[0], ids[a[0]]) + a[2:] for a in [
        # the US disc's originals
        ("are", None, None, ("sel", 0x27F84, 6), "Colosseum", ("us", "are")),
        ("cat", None, None, ("sel", 0x27FC8, 8), "Catacomb", ("us", "cat")),
        ("chi", None, None, ("sjis", "E08193B9"), "Abandoned Pit to the Catacomb", ("us", "chi")),
        ("dai", None, None, ("sel", 0x27FA8, 6), "Royal Chapel", ("us", "dai")),
        ("dre", None, None, ("sjis", "88AB96B2"), "Nightmare", ("us", "dre")),
        ("lib", None, None, ("sel", 0x27FD4, 6), "Long Library", ("us", "lib")),
        ("top", None, None, ("sel", 0x27F74, 12), "Castle Keep", ("us", "top")),
        # the Saturn's banners
        ("no0", None, None, ("sel", 0x27FE8, 12), "Marble Gallery", ("sat",)),
        ("no2", None, None, ("sel", 0x27FB8, 14), "Olrox's Room", ("sat",)),
        ("nz0", None, None, ("sel", 0x27F68, 10), "Alchemy Laboratory", ("sat",)),
        ("prs", None, 0xF8, ("sat", 0x3D84, 12), "Cursed Prison", ("sat",)),
        # composed
        ("no1", None, None, ("sel", 0x27FDC, 8), "Outer Wall", ("comp",)),
        ("no4", None, None, ("sel", 0x27F8C, 8), "Underground Caverns", ("comp",)),
        ("nz1", None, None, clock, "Clock Tower", ("comp",)),
        ("gdn", None, 0xF0, ("sat", 0x3D94, 8), "Underground Garden", ("comp",)),
        # the inverted castle (their Japanese save-screen names)
        ("rno0", None, "inv", ("sel", 0x27F58, 12), "Black Marble Gallery", ("comp",)),
        ("rno1", None, "inv", ("sel", 0x27F4C, 10), "Reverse Outer Wall", ("comp",)),
        ("rlib", None, "inv", ("sel", 0x27F40, 10), "Forbidden Library", ("comp",)),
        ("rcat", None, "inv", ("sel", 0x27F34, 8), "Floating Catacombs", ("comp",)),
        ("rno2", None, "inv", ("sel", 0x27F28, 8), "Death Wing's Lair", ("comp",)),
        ("rchi", None, "inv", ("sel", 0x27F20, 4), "Reverse Mine", ("comp",)),
        ("rdai", None, "inv", ("sel", 0x27F14, 10), "Anti-Chapel", ("comp",)),
        ("rno4", None, "inv", ("sel", 0x27EF8, 8), "Reverse Caverns", ("comp",)),
        ("rare", None, "inv", ("sel", 0x27EEC, 8), "Reverse Colosseum", ("comp",)),
        ("rtop", None, "inv", ("sel", 0x27EDC, 12), "Reverse Keep", ("comp",)),
        ("rnz0", None, "inv", ("sel", 0x27ECC, 12), "Necromancy Laboratory", ("comp",)),
        ("rnz1", None, "inv", ("cat", ("sel", 0x27EDC, 4), clock), "Reverse Clock Tower", ("comp",)),
        ("rgdn", None, "inv", ("sat", 0x3D78, 8), "Hell Garden", ("comp",)),
        ("rprs", None, "inv", ("sat", 0x3D6C, 8), "Soul Prison", ("comp",)),
    ]]


# --- the area files: stage ids, popup entity ids, flags ---------------------

def stage_ids():
    """STAGE_<KEY> values from include/game.h and mod/stages.h"""
    ids = {}
    for line in open(os.path.join(ROOT, "include/game.h")):
        m = re.match(r"\s*STAGE_(\w+) = (0x[0-9A-Fa-f]+|\d+),", line)
        if m:
            ids[m.group(1).lower()] = int(m.group(2), 0)
    for line in open(os.path.join(ROOT, "include/game.h")):
        m = re.match(r"\s*STAGE_R(\w+) = STAGE_(\w+) \| STAGE_INVERTEDCASTLE_FLAG", line)
        if m and m.group(2).lower() in ids:
            ids["r" + m.group(1).lower()] = ids[m.group(2).lower()] | 0x20
    for line in open(os.path.join(ROOT, "mods/sotn-ultimate/include/mod/stages.h")):
        m = re.match(r"#define MOD_STAGE_(\w+) (0x[0-9A-Fa-f]+)", line)
        if m:
            ids[m.group(1).lower()] = int(m.group(2), 16)
    return ids


def elf_of(key):
    mod = os.path.join(ROOT, "build/us/mod", key, "st%s.elf" % key)
    return mod if os.path.exists(mod) else os.path.join(ROOT, "build/us/st%s.elf" % key)


def syms(elf):
    out = subprocess.run(["mipsel-linux-gnu-nm", elf], capture_output=True, text=True, check=True).stdout
    return {p[2]: int(p[0], 16) for p in (l.split() for l in out.splitlines()) if len(p) == 3}


def elf_word(elf, addr):
    """the 32-bit word at a virtual address of a little-endian ELF"""
    d = open(elf, "rb").read()
    phoff, = struct.unpack_from("<I", d, 0x1C)
    phentsize, phnum = struct.unpack_from("<HH", d, 0x2A)
    for i in range(phnum):
        t, off, va, _, filesz = struct.unpack_from("<IIIII", d, phoff + i * phentsize)
        if t == 1 and va <= addr < va + filesz:
            return struct.unpack_from("<I", d, off + addr - va)[0]
    raise KeyError(hex(addr))


def popup_id(key):
    """the area's banner popup's entity id: its place in EntityUpdates + 1"""
    elf = elf_of(key)
    s = syms(elf)
    fn, tab = s["EntityStageNamePopup"], s["EntityUpdates"]
    for i in range(0x100):
        if elf_word(elf, tab + 4 * i) == fn:
            return i + 1
    raise SystemExit("jp_banners: %s has no popup in EntityUpdates" % key)


def flag_of(key, f):
    if isinstance(f, int):
        return f
    if f == "inv":
        h = open(os.path.join(ROOT, "mods/sotn-ultimate/include/mod_inv_names.h")).read()
        m = re.search(r"STAGE_IS_%s\)[^\n]*\n(?:[^\n]*\n)*?#define MOD_INV_FLAG (0x[0-9A-Fa-f]+)" % key.upper(), h)
        return int(m.group(1), 16)
    for line in open(os.path.join(ROOT, "include/castle_flags.h")):
        m = re.search(r"\b%s_STAGE_FLAG = (\d+)" % key.upper(), line)
        if m:
            return int(m.group(1))
    raise SystemExit("jp_banners: no flag for " + key)


def table(out):
    """the areas with a banner: g_StageId bits (0-31, 32-63)"""
    m = [0, 0]
    for key, stage, *_ in areas():
        if popup_id(key) != 9:
            raise SystemExit("jp_banners: %s's popup is entity %d, not 9" % (key, popup_id(key)))
        assert stage < 64
        m[stage >> 5] |= 1 << (stage & 31)
    open(out, "w").write(
        "// Generated by mods/sotn-ultimate/tools/jp_banners.py: the areas with a\n"
        "// Japanese-dub banner (include/mod/jp_banner.h), g_StageId bits; their\n"
        "// files are slot g_StageId (each one's popup is entity 9, checked)\n"
        "#define MOD_JPB_AREAS0 0x%08Xu\n#define MOD_JPB_AREAS1 0x%08Xu\n" % tuple(m))


# --- the pictures ------------------------------------------------------------

import gdn_assets as ga  # noqa: E402  (the Saturn disc)
import banner_font as bf  # noqa: E402


def resize(g, h):
    gh, gw = g.shape
    w = max(1, round(gw * h / gh))
    im = Image.fromarray((np.clip(g, 0, 1) * 255).astype(np.uint8)).resize((w, h), Image.LANCZOS)
    return np.clip(np.array(im, float) / 255, 0, 1)


def us_jp(st):
    """the US disc's Japanese banner (its 128x128 page, extracted from the
    player's disc), 0..1"""
    f = {"dai": "gfx_stage_name_jp_sm_psx.png", "cat": "gfx_stage_name_jp.png",
         "chi": "bn_gfx_stage_name_jp_sm.png"}.get(st, "gfx_stage_name_jp_sm.png")
    a = np.array(Image.open(os.path.join(ROOT, "assets/st", st, f)).convert("L")).astype(float) / 240
    if st != "chi":
        return a[:40]
    # the Mine's: one long banner in two halves (rows 0-39, 40-79), the
    # first ending in the cut-off start of a letter the second starts with
    top, bot = a[:40], a[40:80]
    e = top[22:38].max(axis=0) > 0.05
    x = 127
    while x > 0 and not e[x]:
        x -= 1
    while x > 0 and e[x]:
        x -= 1
    while x > 0 and not e[x - 1]:
        x -= 1
    b0 = np.nonzero(bot[22:38].max(axis=0) > 0.05)[0][0]
    eng = np.hstack([top[22:38, :x], np.zeros((16, 4)), bot[22:38, b0:]])

    def ink(b):
        xs = np.nonzero(b.max(axis=0) > 0.05)[0]
        return b[:, xs[0]:xs[-1] + 1]
    kan = np.hstack([ink(top[0:20]), np.zeros((20, 2)), ink(bot[0:20])])
    eng = ink(eng)
    w = min(250, max(eng.shape[1], kan.shape[1]) + 10)
    out = np.zeros((40, w))
    out[0:20, (w - kan.shape[1]) // 2:(w - kan.shape[1]) // 2 + kan.shape[1]] = kan
    out[22:38, (w - eng.shape[1]) // 2:(w - eng.shape[1]) // 2 + eng.shape[1]] = eng
    out[21, 2:w - 2] = 176 / 240
    return out


def cut_even(band, n):
    """a kanji line cut into n glyphs, each cut in the widest empty gap near
    its even boundary (the gap between two characters: a narrower one can
    be inside one, e.g. before the dot of 下, 2026-12-13); else the
    least-ink column"""
    ink = band.sum(axis=0)
    xs = np.nonzero(band.max(axis=0) > 0.05)[0]
    x0, x1 = xs[0], xs[-1] + 1
    empty = band.max(axis=0) <= 0.05
    cuts = [x0]
    for k in range(1, n):
        e = x0 + (x1 - x0) * k / n
        lo, hi = max(x0 + 1, int(e - 6)), min(x1 - 1, int(e + 7))
        best, x = None, lo
        while x < hi:
            if empty[x]:
                a = x
                while x < hi and empty[x]:
                    x += 1
                key = (x - a, -abs((a + x) / 2 - e))
                if best is None or key > best[0]:
                    best = (key, (a + x) // 2)
            x += 1
        if best is None:
            lo = int(e - 4)
            best = (None, lo + int(np.argmin(ink[lo:int(e + 5)])))
        cuts.append(best[1])
    cuts.append(x1)
    return [(cuts[i], cuts[i + 1]) for i in range(n)]


def split_kanji(band, n):
    """the line's n characters as images: each stroke (an ink shape) goes
    to the slot (cut_even) holding its centre, faint edge pixels with the
    stroke they touch, so a stroke past a cut stays with its character
    (下's dot went with the next one, 2026-12-13)"""
    slots = cut_even(band, n)
    h, w = band.shape
    owner = -np.ones((h, w), int)
    for pts in comps(band, 0.3):
        cx = sum(b for _, b in pts) / len(pts)
        k = next((i for i, (a, b) in enumerate(slots) if a <= cx < b), n - 1)
        for y, x in pts:
            owner[y, x] = k
    for y in range(h):
        for x in range(w):
            if band[y, x] > 0 and owner[y, x] < 0:
                near = owner[max(0, y - 1):y + 2, max(0, x - 1):x + 2]
                near = near[near >= 0]
                owner[y, x] = near[0] if len(near) else next(
                    (i for i, (a, b) in enumerate(slots) if a <= x < b), n - 1)
    out = []
    for k in range(n):
        g = np.where(owner == k, band, 0)
        xs = np.nonzero(g.max(axis=0) > 0)[0]
        out.append(g[:, xs[0]:xs[-1] + 1] if len(xs) else g[:, :1])
    return out


REL = {**{c: 0.45 for c in "ilj'"}, **{c: 0.62 for c in "frt-I"}, **{c: 1.5 for c in "mwMW"}}


def words_of(eb, thr=0.15, gap=3):
    xs = np.nonzero(eb.max(axis=0) > thr)[0]
    out = [[xs[0], xs[0] + 1]]
    for x in xs[1:]:
        if x - out[-1][1] >= gap:
            out.append([x, x + 1])
        else:
            out[-1][1] = x + 1
    return out


def dp_cut(band, x0, x1, text):
    """letters cut at low-ink columns, widths near their share (serif type
    touches: no gaps to cut at)"""
    ink = band.sum(axis=0)
    rel = [REL.get(c, 1.2 if c.isupper() else 1.0) for c in text]
    unit = (x1 - x0) / sum(rel)
    exp = [r * unit for r in rel]
    n = len(text)
    D, B = {(0, x0): 0.0}, {}
    for k in range(n):
        nd = {}
        for (kk, xs), cst in D.items():
            lo = max(xs + 2, int(xs + exp[k] * 0.55))
            hi = min(x1, int(xs + exp[k] * 1.6) + 1)
            for xe in range(lo, hi + 1):
                if (k == n - 1) != (xe == x1):
                    continue
                c = cst + (ink[xe] if xe < x1 else 0) * 3 + ((xe - xs) - exp[k]) ** 2 * 0.15
                if c < nd.get((k + 1, xe), 1e18):
                    nd[(k + 1, xe)] = c
                    B[(k + 1, xe)] = xs
        D = nd
    if (n, x1) not in D:
        return None
    cuts, x = [x1], x1
    for k in range(n, 0, -1):
        x = B[(k, x)]
        cuts.append(x)
    cuts = cuts[::-1]
    return [(cuts[i], cuts[i + 1]) for i in range(n)]


def letters_dp(eb, text):
    words = text.split(" ")
    wr = words_of(eb)
    if len(wr) != len(words):
        return None
    out = []
    for w, (a, b) in zip(words, wr):
        cs = dp_cut(eb, a, b, w)
        if cs is None:
            return None
        out += [(ch, eb[:, c0:c1]) for ch, (c0, c1) in zip(w, cs)]
    return out


def comps(g, thr):
    ink = g > thr
    h, w = ink.shape
    seen = np.zeros_like(ink)
    out = []
    for y in range(h):
        for x in range(w):
            if ink[y, x] and not seen[y, x]:
                st, pts = [(y, x)], []
                seen[y, x] = True
                while st:
                    a, b = st.pop()
                    pts.append((a, b))
                    for da in (-1, 0, 1):
                        for db in (-1, 0, 1):
                            c, d = a + da, b + db
                            if 0 <= c < h and 0 <= d < w and ink[c, d] and not seen[c, d]:
                                seen[c, d] = True
                                st.append((c, d))
                out.append(pts)
    return out


def clean(g):
    """a letter's own strokes: its main shape, pieces of 6+ px or within its
    columns (i/j dots); faint pixels only touching them (neighbours' serif
    bits go)"""
    cs = comps(g, 0.3)
    if not cs:
        return g
    main = max(cs, key=lambda p: sum(g[a, b] for a, b in p))
    mx0, mx1 = min(b for _, b in main), max(b for _, b in main)
    out = np.zeros_like(g)
    for p in cs:
        inside = sum(1 for _, b in p if mx0 <= b <= mx1) / len(p)
        if p is main or len(p) >= 6 or (inside >= 0.6 and len(p) >= 2):
            for a, b in p:
                out[a, b] = g[a, b]
    strong = out > 0
    h, w = g.shape
    for y in range(h):
        for x in range(w):
            if 0 < g[y, x] <= 0.3 and not strong[y, x] and \
                    strong[max(0, y - 1):y + 2, max(0, x - 1):x + 2].any():
                out[y, x] = g[y, x]
    xs = np.nonzero(out.max(axis=0) > 0.05)[0]
    return out[:, xs[0]:xs[-1] + 1] if len(xs) else out


BASE = 11  # the English line's baseline row (of 16)


def settle(c, g, xtop):
    """a letter on the baseline; g j p q y by the top of their body"""
    ys = np.nonzero(g.max(axis=1) > 0.12)[0]
    if not len(ys) or c in "'-":
        return g
    dy = xtop - ys[0] if c in "gjpqy" else BASE - ys[-1]
    out = np.zeros((16, g.shape[1]))
    for y in range(16):
        if 0 <= y - dy < g.shape[0]:
            out[y] = g[y - dy]
    return out


def drawn(rows):
    v = {" ": 0, ".": 0.3, ":": 0.6, "#": 1.0}
    g = np.zeros((16, max(len(r) for r in rows)))
    for y, r in enumerate(rows):
        for x, ch in enumerate(r):
            g[2 + y, x] = v[ch]
    return g


# letters neither source has, drawn here in the originals' style (2-px
# stems, serifs; user-reviewed 2026-12-13)
DRAWN = {
    "B": [":###:. ", ".#  .#:", ".#   #:", ".#  .#.", ".###:  ", ".#  .#:", ".#   :#", ".#   :#", ".#  .#:", ":####: "],
    "k": [" .:    ", "##     ", ":#     ", ":#  :#:", ":# .#. ", ":#.#.  ", ":##:   ", ":#.#.  ", ":# .#. ", "##: :#:"],
    "S": ["  :##:#", " :#. .#", " ##    ", " :##.  ", "  .:##.", "     :#", ".    .#", "#.   :#", "#:..:#.", ".:##:. "],
    "W": ["#:  :#:  :#", ":#  .#.  #.", ".#. :#: .#.", " #: ### :# ", " :#.#.#.#: ", " .###.###. ", "  ##: :##  ", "  :#   #:  ", "  .#   #.  ", "   :   :   "],
    "C": ["  .:##:#", " :#:  :#", ".#:    .", ":#      ", "##      ", "##      ", ":#      ", ".#:    .", " :#:  :#", "  .:##:."],
    "O": ["  .:#:.  ", " :#: :#: ", ".#:   :#.", ":#     #:", "##     ##", "##     ##", ":#     #:", ".#:   :#.", " :#: :#: ", "  .:#:.  "],
    "D": [":###:.  ", ".#  .:#.", ".#    :#", ".#    .#", ".#     #", ".#     #", ".#    .#", ".#    :#", ".#  .:#.", ":###:.  "],
    "H": [":#:  :#:", ".#    #.", ".#    #.", ".#    #.", ".######.", ".#    #.", ".#    #.", ".#    #.", ".#    #.", ":#:  :#:"],
    "U": [":#:  :#:", ".#    #.", ".#    #.", ".#    #.", ".#    #.", ".#    #.", ".#    #.", ".#.  .#.", " :#..#: ", "  .##.  "],
    "T": ["#######", ":. # .:", "   #   ", "   #   ", "   #   ", "   #   ", "   #   ", "   #   ", "   #   ", "  :#:  "],
    "E": [":#####", ".#   :", ".#    ", ".#  . ", ".####.", ".#  . ", ".#    ", ".#    ", ".#   :", ":#####"],
    "F": [":#####", ".#   :", ".#    ", ".#  . ", ".####.", ".#  . ", ".#    ", ".#    ", ".#    ", ":#:   "],
}

# the sources' kanji and English (what each banner shows)
US_SRC = {"are": (("sel", 0x27F84, 6), "Colosseum"), "cat": (("sel", 0x27FC8, 8), "Catacomb"),
          "chi": (("sjis", "E08193B9"), "Abandoned Pit to the Catacomb"),
          "dai": (("sel", 0x27FA8, 6), "Royal Chapel"), "dre": (("sjis", "88AB96B2"), "Nightmare"),
          "lib": (("sel", 0x27FD4, 6), "Long Library"), "top": (("sel", 0x27F74, 12), "Castle Keep")}
# (Saturn area file, its banner's sprite bank: two 128x48 halves)
SAT_SRC = [("STAGE_16", 0x060E8FA8, ("sat", 0x3D84, 12), "Cursed Prison"),
           ("STAGE_02", 0x060EE92C, ("sel", 0x27F68, 10), "Alchemy Laboratory"),
           ("STAGE_03", 0x060F6244, ("sel", 0x27FE8, 12), "Marble Gallery"),
           ("STAGE_07", 0x060E9DBC, ("sel", 0x27F74, 12), "Castle Keep"),
           ("STAGE_10", 0x060F22C4, ("sel", 0x27FB8, 14), "Olrox's Room")]


class Font:
    def __init__(self):
        self.kanji, self.eng, self.line = {}, {}, {}
        for st, (ref, en) in US_SRC.items():
            a = us_jp(st)
            band = a[3:20]
            kj = jp(ref)
            for ch, g in zip(kj, split_kanji(band, len(kj))):
                self.kanji.setdefault(ch, g)
            for ch, g in letters_dp(a[22:38], en) or ():
                self.eng.setdefault(ch, g)
        for name, bank, ref, en in SAT_SRC:
            st = ga.SaturnStage(os.path.join(ga.SAT, name + ".PRG"), os.path.join(ga.SAT, name + ".CHR"),
                                os.path.join(ga.SAT, "0.BIN"))
            a = np.hstack([np.array(st.image(bank, i)[2], float) / 15 for i in (0, 1)])
            rule = int(np.argmax((a > 0.3).sum(axis=1)[:44]))
            kb = a[:rule - 1]
            kj = jp(ref)
            ys = np.nonzero(kb.max(axis=1) > 0.05)[0]
            xs = np.nonzero(kb.max(axis=0) > 0.05)[0]
            self.line[kj] = kb[ys[0]:ys[-1] + 1, xs[0]:xs[-1] + 1]
            for ch, g in zip(kj, split_kanji(kb, len(kj))):
                ys = np.nonzero(g.max(axis=1) > 0.05)[0]
                if ch not in self.kanji:
                    self.kanji[ch] = resize(g[ys[0]:ys[-1] + 1], 15)
            # (the Saturn's English is the PS1's size)
            eb = a[rule + 2:]
            top = np.nonzero(eb.max(axis=1) > 0.2)[0][0]
            eb = eb[max(0, top - 2):][:16]
            for ch, g in letters_dp(eb, en) or ():
                self.eng.setdefault(ch, g)
        for c in list(self.eng):
            self.eng[c] = clean(self.eng[c])
        xtop = int(np.nonzero(self.eng["o"].max(axis=1) > 0.12)[0][0])
        made = {}
        y = self.eng.get("y")
        if y is not None:
            y = settle("y", y, xtop)
            v = y.copy()
            v[12:] = 0
            xs = np.nonzero(v.max(axis=0) > 0.05)[0]
            made["v"] = v[:, xs[0]:xs[-1] + 1]
            w = made["v"].shape[1]
            made["w"] = np.maximum(np.hstack([made["v"], np.zeros((16, w - 3))]),
                                   np.hstack([np.zeros((16, w - 3)), made["v"]]))
        made["-"] = np.zeros((16, 5))
        made["-"][8, 1:4] = 0.85
        for c, rows in DRAWN.items():
            made[c] = drawn(rows)
        for c in list(self.eng):
            self.eng[c] = settle(c, self.eng[c], xtop)
        for c, g in made.items():
            g = settle(c, clean(g), xtop)
            if c in DRAWN or c not in self.eng:
                self.eng[c] = g
        self.fon = open(os.path.join(ga.SAT, "KANJI.FON"), "rb").read()

    def fon_glyph(self, ch):
        """KANJI.FON (16x16 1-bit, JIS order) smoothed to 15 rows, slanted
        like the banners' kanji"""
        e = ch.encode("euc_jp")
        i = (e[0] - 0xA1) * 94 + (e[1] - 0xA1)
        b = self.fon[i * 32:(i + 1) * 32]
        g = np.array([[(b[y * 2 + x // 8] >> (7 - x % 8)) & 1 for x in range(16)] for y in range(16)], float)
        big = np.array(Image.fromarray((g * 255).astype(np.uint8)).resize((48, 48), Image.NEAREST)
                       .resize((48, 48), Image.BOX), float) / 255
        sl = np.zeros((48, 52))
        for y in range(48):
            dx = int(round((47 - y) * 3 / 47))
            sl[y, dx:dx + 48] = big[y]
        return resize(sl, 15)

    def banner(self, kj, en):
        """the 256x40 banner: kanji (rows 4-18), the rule (21), English (22-37)"""
        if kj in self.line:
            kl = resize(self.line[kj], 15)
        else:
            gs = [self.kanji.get(ch) if ch in self.kanji else self.fon_glyph(ch) for ch in kj]
            kl = np.zeros((15, sum(g.shape[1] for g in gs) + len(gs) - 1))
            x = 0
            for g in gs:
                kl[:g.shape[0], x:x + g.shape[1]] = np.maximum(kl[:g.shape[0], x:x + g.shape[1]], g[:15])
                x += g.shape[1] + 1
        parts = []
        for ch in en:
            if ch == " ":
                parts.append(np.zeros((16, 4)))
            elif ch in self.eng:
                g = self.eng[ch][:16]
                parts.append(np.vstack([g, np.zeros((16 - g.shape[0], g.shape[1]))]))
            else:
                raise SystemExit("jp_banners: no letter %r (%s)" % (ch, en))
        # (1 px between letters, as the originals: cut to their ink they
        # touched, an l and an o read as a b; 2026-12-13)
        gap = np.zeros((16, 1))
        el = np.hstack([q for i, g in enumerate(parts) for q in ((g,) if i == 0 else (gap, g))])
        if el.shape[1] > 240 or kl.shape[1] > 240:
            raise SystemExit("jp_banners: %s is %d px wide (240 at most)" % (en, max(el.shape[1], kl.shape[1])))
        img = np.zeros((40, 256))

        def put(a, y):
            x = 128 - a.shape[1] // 2
            img[y:y + a.shape[0], x:x + a.shape[1]] = np.maximum(img[y:y + a.shape[0], x:x + a.shape[1]], a)
        put(kl, 4)
        put(el, 22)
        rw = min(244, max(kl.shape[1], el.shape[1]) + 8)
        img[21, 128 - rw // 2:128 - rw // 2 + rw] = 176 / 240
        return img


def picture(font, area):
    key, stage, flag, name, en, art = area
    if art[0] == "us":
        a0 = us_jp(art[1])
        xs = np.nonzero(a0.max(axis=0) > 0)[0]
        img = np.zeros((40, 256))
        w = xs[-1] - xs[0] + 1
        img[:, 128 - w // 2:128 - w // 2 + w] = a0[:, xs[0]:xs[-1] + 1]
        return img
    return font.banner(jp(name), en)


def page(img):
    """the 128x128 4bpp page: the left half rows 0-39, the right 64-103"""
    px = np.zeros((128, 128), int)
    q = np.clip(np.rint(img * 15), 0, 15).astype(int)
    px[0:40] = q[:, :128]
    px[64:104] = q[:, 128:]
    return [int(v) for v in px.flatten()]


def files(blob_elf, blob_bin, out, preview=None):
    blob = open(blob_bin, "rb").read()
    s = syms(blob_elf)
    pic_off = s["g_JpbPic"] - JPB_ADDR
    assert struct.unpack_from("<I", blob, 0)[0] == JPB_MAGIC
    font = Font()
    shots = []
    slots = [bytes(JPB_SIZE)] * (1 + max(a[1] for a in areas()))
    for idx, area in enumerate(areas()):
        key, stage, flag, *_ = area
        img = picture(font, area)
        shots.append(img)
        pic = bf.compress(page(img))
        if len(pic) > PIC_MAX:
            raise SystemExit("jp_banners: %s picture %d bytes > %d" % (key, len(pic), PIC_MAX))
        f = bytearray(blob)
        xs = np.nonzero(img.max(axis=0) > 0.05)[0]
        margin = max(0, min(int(xs[0]), 256 - int(xs[-1]) - 1)) if len(xs) else 0
        struct.pack_into("<BBH", f, 4, margin, stage, flag_of(key, flag))
        f[pic_off:pic_off + len(pic)] = pic
        if len(f) > JPB_SIZE:
            raise SystemExit("jp_banners: %d bytes > MOD_JPB_SIZE" % len(f))
        slots[stage] = bytes(f) + bytes(JPB_SIZE - len(f))
    data = b"".join(slots)
    open(out, "wb").write(data)
    if preview:
        sheet = np.vstack([np.vstack([a, np.full((4, 256), 0.25)]) for a in shots])
        Image.fromarray((sheet * 255).astype(np.uint8)).resize((512, sheet.shape[0] * 2), Image.NEAREST).save(preview)
    print("jp_banners: %d areas, %d bytes (blob %d, picture at +0x%X)" % (len(shots), len(data), len(blob), pic_off))


if __name__ == "__main__":
    if sys.argv[1] == "table":
        table(sys.argv[2])
    else:
        files(*sys.argv[2:])
