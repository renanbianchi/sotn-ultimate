#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""SOTN Ultimate: the staff roll's additions, scrolled before Konami's
closing lines (the copyright block): the versions' own credits the US roll
lacks (the Japanese cast and staff, the PSP's 2007 English cast and ending
theme, the Saturn port's staff) and the mod's thanks. User-approved mock,
2026-11-30.

Writes build/us/mod/credits/credits.bin (appended to ARC_F2.BIN after the
pause menu's code by build_disc.sh; the resident module reads it into
DEMO_KEY_PTR before the ending: src/credits/credits.c) and
mods/sotn-ultimate/include/mod_credits.h (its place and size, and where the
retail script's copyright block starts: the hook).

The text is the retail credits' script (src/st/sel/credits.c): an op and a
left offset (x = 24 + 4 * offset px), then ASCII drawn with the BIOS font
as full-width characters 12 px apart. CREDITS_SECTION: 12 px gap, then the
line; CREDITS_ENTRY: 6 px; CREDITS_SUBTEXT: none (empty: a blank line)."""
import os
import re
import struct
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../.."))
OUT_BIN = os.path.join(ROOT, "build/us/mod/credits/credits.bin")
OUT_H = os.path.join(ROOT, "mods/sotn-ultimate/include/mod_credits.h")
MAGIC = 0x31524443  # "CDR1"
CX = 178            # the lines' centre (where Konami's are)
MAXW = 29           # characters a line holds (x 24 .. 372)
COL = 15            # the team grid's second column, characters from the first

# include/cutscene.h's CSOP_* values, read below
OPS = {}


def ops():
    """include/cutscene.h's CreditOpcode values"""
    txt = open(os.path.join(ROOT, "include/cutscene.h")).read()
    body = txt[txt.index("CSOP_END_CREDITS"):txt.index("} CreditOpcode")]
    for n, name in enumerate(re.findall(r"(CSOP_\w+)", body)):
        OPS[name] = n
    for k in ("CSOP_SUBTEXT", "CSOP_ENTRY", "CSOP_SECTION", "CSOP_END_CREDITS"):
        assert k in OPS, k


L = []  # (op, text, x offset or None = centred)


def blank():
    L.append(("CSOP_SUBTEXT", "", 0))


def title(t):
    L.append(("CSOP_SECTION", t, None))


def names(*rows):
    for r in rows:
        L.append(("CSOP_ENTRY", r, None))


def grid(lst, colw=14):
    """two fixed columns: names that fit side by side, the first column at
    the grid's left; a longer name on its own, centred"""
    left = max(0, round((CX - 24 - 6 * (colw * 2 + 1)) / 4))
    i = 0
    while i < len(lst):
        a = lst[i]
        if len(a) > colw:
            L.append(("CSOP_ENTRY", a, None))
            i += 1
            continue
        if i + 1 < len(lst) and len(lst[i + 1]) <= colw:
            L.append(("CSOP_ENTRY", a.ljust(colw + 1) + lst[i + 1], left))
            i += 2
        else:
            L.append(("CSOP_ENTRY", a, left))
            i += 1


def content():
    blank()
    title("-Japanese Cast-")
    names("RYOUTAROH OKIAYU", "KIYOYUKI YANADA", "CHISA YOKOYAMA", "NORIO WAKAMOTO",
          "RIKA FUKAMI", "MASAHARU SATOH", "HEKIRU SHIINA", "JYOUJI YANAMI")
    blank()
    title("-Japanese Version-")
    names("HIROSHI YOGIASHI", "TAKASHI TATEISHI", "HARUHIKO INABA", "JUNICHI MURAKAMI",
          "TARO MIYAKE")
    title("-Cooperation-")
    names("AONI PRODUCTION", "ARTS VISION", "81 PRODUCE", "SIGMA SEVEN")
    title("-Studio-")
    names("CENTRAL STUDIO", "STUDIO24")
    blank()
    title("-English Cast (2007)-")
    names("YURI LOWENTHAL", "DAVID VINCENT", "MICHELLE RUFF", "PATRICK SEITZ",
          "JESSICA STRAUS", "TONY OLIVER", "KYLE HEBERT", "KAREN STRASSMAN")
    title("-Ending Theme (PSP)-")
    names('“MOURNFUL SERENADE"', "MICHIRU YAMANE")
    blank()
    title("-Sega Saturn Version-")
    title("-Program-")
    names("NOBUSHIGE TAKAKI", "YASUHIRO MASUOKA", "AKIHIRO SHIMIZ", "HIDETO IMAI")
    title("-Support Program-")
    names("HIROAKI ATSUMI", "YOICHI HAYAMA", "KAZUO TANIGUCHI", "NORIHIDE SUGIMOTO")
    title("-Design-")
    names("YOSHICHIKA SUZUKI", "NAOYA TANABE", "YASUKO MURAOKA", "HIROSHI MIYATA",
          "YUKI MIYAGI")
    title("-Sound Staff-")
    names("H.SUZUKI", "(SOUND DIRECTION)", "Y.IWATA(PROGRAM)", "T.OHSONO(MUSIC)",
          "J.KARASHIMA", "(MUSIC/SOUND EFFECT)", "K.OKADA(MUSIC)")
    title("-Product Design-")
    names("TSUKASA HIYOSHI")
    title("-Special Thanks-")
    names("MASAKI TANAKA", "ATSUSHI MISHIMA", "NAZHA KONDO", "SATOKO HAYASHI",
          "TAKAHIRO NAKAYAMA", "TOYOHIRO YAMADA", "NORIKO UCHIDA", "SACHIKO HARA")
    title("-Producer-")
    names("HIROYUKI FUKUI")
    title("-Director-")
    names("HIROSHI MIYATA")
    names("KCE NAGOYA")
    blank()
    blank()
    title("-SOTN Ultimate-")
    names("BelaLugosiIsDead")
    # (the mod's testers; 2026-12-11)
    title("-Testers-")
    names("Paulo_Ricardo92")
    blank()
    title("-Special Thanks-")
    blank()
    title("-sotn-decomp team-")
    team = ["Xeeynamo", "bismurphy", "sozud", "gamezter", "JoshSchreuder", "hohle",
            "PancakeFriday", "christianpaez", "eibrunocorrea", "sonicdcer",
            "ProjectOblivion", "Onenutmcgee", "joshlory", "synamaxmusic", "ser-pounce",
            "mkst", "SestrenExsis", "mrmidi", "cram0", "mathisto", "DerpPrincess",
            "frog404", "rossimo", "TomoshibiAkira", "thekiss1864", "dezgeg", "Pyromuffin",
            "amelenty", "flafmg", "roeming", "MottZilla", "NotExactlySiev", "Max-Clark",
            "Mc-muffin", "piratesephiroth", "bryanr1992", "Tegoliro", "OlivierDoriath",
            "jakealbert", "MrSynAckSter", "syrofx", "nyxojaele", "gretfrage", "xanderhall",
            "Mamotromico", "1superchip", "Xm3Ga", "shresthasurav", "Eunonti4815162342",
            "ayushrakesh", "bhargavshirin", "mishrasamiksha", "AngheloAlf", "Rainchus",
            "smb123w64gb", "TalicZealot", "kpanicc"]
    assert len(team) == len(set(team)) == 57
    # (the names that fit a column, in order; the longer ones after, centred)
    grid([n for n in team if len(n) <= 14])
    names(*[n for n in team if len(n) > 14])
    title("-Decomp tools-")
    grid(["matt-kempster", "ethteck", "simonlindholm", "nanaian"])
    title("-Emulator-")
    names("DuckStation (Stenzek)")
    title("-Translations-")
    names("Knight0fDragon", "Gemini   throughhim413", "Tom")
    title("-Gameplay mods-")
    # (aquagon, aquagon-drag on GitHub: his sotn-ultimate-v2 fixes; the
    # nickname he uses, 2026-12-10)
    names("Sakitoshi", "gledson999", "aquagon")
    # (his Quality Hack v1.3: the Screen "Full" option; 2026-12-03)
    title("-Quality Hack-")
    names("paul_met")
    # (his PS1-proportioned rips of the Saturn stages: the Garden's and the
    # Prisons' column tables, torches, decorations, door; 2026-12-14)
    title("-PS1 sprite proportions-")
    names("Soldjermon")
    title("-Information sources-")
    names("The Castlevania Wiki", "Sega Retro", "Redump")
    blank()
    blank()
    names("And most of all,", "thank YOU for playing!")
    blank()


OK = set("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 ,/.-()'&\"")


def encode(text):
    """the credits' own ASCII where it maps (credits.c func_801B78BC);
    anything else as its Shift-JIS character (a byte with the top bit
    set starts one: drawn as is), e.g. "!" and the opening quote"""
    out = bytearray()
    for ch in text:
        if ch in OK:
            out += ch.encode("ascii")
        else:
            b = {"!": "！", "_": "＿"}.get(ch, ch).encode("cp932")
            assert len(b) == 2 and b[0] & 0x80, ch
            out += b
    return bytes(out)


def script():
    out = bytearray()
    for op, text, x in L:
        assert len(text) <= MAXW, text
        if x is None:
            x = max(0, round((CX - 24 - 6 * len(text)) / 4))
        out += bytes([OPS[op], x]) + encode(text)
    return bytes(out)


def tail_offset():
    """the byte offset, in SEL's cutscene_credits, of the two blank lines
    before the copyright line (CREDITS_SECTION(0) twice, then
    CREDITS_SECTION(3) and the (C) glyph, 0x9F 0x54)"""
    txt = open(os.path.join(ROOT, "src/st/sel/gen/us/credits.h"), encoding="utf-8").read()
    toks = re.findall(r"'(\\'|\\\\|[^'])'|(0x[0-9A-Fa-f]+)|(END_CREDITS)\(\)|(CREDITS_\w+)\((\d+)\)", txt)
    pos, marks = 0, []
    for ch, hx, end, op, arg in toks:
        if ch:
            pos += 1
        elif hx:
            marks.append((pos, "hex", int(hx, 16)))
            pos += 1
        elif end:
            pos += 1
        else:
            marks.append((pos, op, int(arg)))
            pos += 2
    for k, (p, kind, v) in enumerate(marks):
        if kind == "CREDITS_SECTION" and v == 3 and k + 1 < len(marks) and \
                marks[k + 1][1] == "hex" and marks[k + 1][2] == 0x9F:
            a, b = marks[k - 2], marks[k - 1]
            assert a[1] == b[1] == "CREDITS_SECTION" and a[2] == b[2] == 0, (a, b)
            return a[0]
    sys.exit("gen_credits: the copyright line not found in credits.h")


def main():
    ops()
    content()
    s = script()
    # the text for the roll's code (src/credits/credits_roll.c; its file,
    # build/us/mod/credits/credits.bin, is build_credits.sh's): DEMO_KEY_PTR's
    # 8 KB read whole (the Bestiary's file follows it in ARC_F2.BIN)
    size = 0x2000
    os.makedirs(os.path.dirname(OUT_BIN), exist_ok=True)
    rows = ["// Written by mods/sotn-ultimate/tools/gen_credits.py (the roll's text)",
            "static const u8 g_CrScript[%d] = {" % len(s)]
    for k in range(0, len(s), 24):
        rows.append("    " + ", ".join(str(c) for c in s[k:k + 24]) + ",")
    rows.append("};")
    open(os.path.join(os.path.dirname(OUT_BIN), "credits_script.h"), "w").write("\n".join(rows) + "\n")
    arc = "".join(open(os.path.join(ROOT, "mods/sotn-ultimate/include", n)).read()
                  for n in ["game_mod.h"] + ["mod/" + m for m in sorted(os.listdir(
                      os.path.join(ROOT, "mods/sotn-ultimate/include/mod")))])
    arc_len = int(re.search(r"#define MOD_ARC_F_LEN (0x[0-9A-Fa-f]+)", arc).group(1), 16)
    menu = int(re.search(r"#define MOD_CHARMENU_SIZE (0x[0-9A-Fa-f]+)", arc).group(1), 16)
    h = ["// Written by mods/sotn-ultimate/tools/gen_credits.py: the staff roll's",
         "// additions (src/credits/credits.c)",
         "#define MOD_CREDITS_MAGIC 0x%08X" % MAGIC,
         "#define MOD_CREDITS_MAGIC_STR \"0x%08X\"" % MAGIC,
         "// in ARC_F2.BIN after the pause menu's code: its sector there, its size",
         "#define MOD_CREDITS_SECTOR %d" % ((arc_len + menu) // 0x800),
         "#define MOD_CREDITS_SIZE 0x%X" % size,
         "// cutscene_credits' copyright block (two blank lines first)",
         "#define MOD_CREDITS_TAIL %d" % tail_offset(), ""]
    text = "\n".join(h)
    if not os.path.exists(OUT_H) or open(OUT_H).read() != text:
        open(OUT_H, "w").write(text)
    print("credits: %d lines, %d bytes of text (%d on disc with the code), hook at %d" % (
        len(L), len(s), size, tail_offset()))


if __name__ == "__main__":
    main()
