#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""SOTN Ultimate: the JP dub's text pack (the 2009 fan retranslation's item,
relic, spell, enemy names and descriptions, romhacking.net #1427).

Input (not in the repo: game text): disks/jp_retrans/DRA.BIN, the Japanese
DRA.BIN with that patch applied. Without it the pack is empty and the JP dub
shows the PSP wording, as before.

Output: build/us/jp_retrans.bin, MOD_LANG_AREA_LEN bytes, appended to
BIN/ULTIMATE.BIN by build_resident.sh; read at boot into MOD_LANG_AREA
(resident.c ModResBoot). The resident's ModDubTextApply (pause_menu/
dub_text.c) points each listed DRA name / description at the pack's string
while the JP dub is on, and back at retail otherwise.

Only strings that fit the original PS1 font and boxes go in (user decision
2026-12-09: no retranslation fonts): a name no longer than the longest US
name of its kind (the menus' fixed 8 px font), a description no longer than
the longest US description of its kind, menu words no longer than their own
US word. Accents the PS1 font lacks become plain letters. Entries the mod
fixes itself (gen_menu_text.py FIXED) keep the mod's text.

The tables' places in the patched DRA and the patch's encodings were worked
out by Gerardo (aquagon-drag, sotn-ultimate-v2 tools/text_rt.py), credited;
his name choices (rt_names.py: Trevor, Valmanway) are applied too.

Strings that don't fit use our own shorter wording, or the US text, as chosen
with the author row by row (jp_retrans_wording.py WORDING); one marker style
throughout ((use), (sell): MARKERS).

Pack: u32 magic "JPRT", u32 count, count x {u32 field address, u32 text,
u32 retail (0 here: the resident keeps the field's retail value there)},
then the strings.
"""
import os, struct, subprocess, sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "../../.."))
RT_DRA = os.path.join(ROOT, "disks/jp_retrans/DRA.BIN")
US_DRA = os.path.join(ROOT, "disks/us/DRA.BIN")
MOD_ELF = os.path.join(ROOT, "build/us/dra.elf")
OUT = os.path.join(ROOT, "build/us/jp_retrans.bin")
REPORT = os.path.join(ROOT, "build/us/jp_retrans.txt")
sys.path.insert(0, os.path.dirname(__file__))
import gen_menu_text  # noqa: E402  (FIXED: the mod's own text fixes)
from jp_retrans_wording import WORDING, MARKERS, RENAME  # noqa: E402  (our wording, names)
import gen_subtitles  # noqa: E402  (the subtitle lines: part of the pack)

AREA, AREA_LEN = 0x801F0000, 0x7800  # game_mod.h MOD_LANG_AREA(_LEN)
MAGIC = 0x54524A50  # "PJRT"
BASE = 0x800A0000
RT_SHA1 = "3d038c447f75bb705fd39e8744c150959da9208c"

# --- the patch's encodings ----------------------------------------------------
ENC8_SUB = {0x07: ",", 0x1B: "'", 0x20: "è", 0x3B: "à", 0x3C: "è", 0x3D: "é", 0x3E: "ì",
            0x3F: "ò", 0x40: "ù", 0x5B: "ä", 0x5C: "ō", 0x5D: "ū", 0x5E: "ü", 0x5F: " ",
            0x60: "ae", 0x61: "ë", 0x62: "il", 0x63: "ll", 0x64: "li", 0x65: "a ", 0x66: "e ",
            0x68: "o ", 0x69: " d", 0x6A: "el", 0x6C: "di", 0x6D: " c", 0x6E: "ti", 0x6F: "ri"}
ENC12_SET = " !\"(),'àèéìòùÈ:?-.0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"
ENC12_EXTRA = {0x70: "+", 0x72: "↓", 0x73: "↑", 0x74: "→", 0x75: "↘", 0x77: "%"}
PLAIN = str.maketrans("àäèéëìòōùūüÈ", "aaeeeioouuuE")

# --- the US encodings -----------------------------------------------------------
# _S: char - 0x20, ends 0xFF 0 (the 8 px menu font); C: ASCII letters and
# space, Shift-JIS for the rest (the description renderer)
S_CHARS = set(" !\"#$%&'()+,-./0123456789:=?ABCDEFGHIJKLMNOPQRSTUVWXYZ[]_abcdefghijklmnopqrstuvwxyz~")
SJIS = {",": b"\x81\x43", ".": b"\x81\x44", ":": b"\x81\x46", "?": b"\x81\x48", "!": b"\x81\x49",
        "/": b"\x81\x5E", "'": b"\x81\x66", "\"": b"\x81\x68\x81\x68", "(": b"\x81\x69",
        ")": b"\x81\x6A", "[": b"\x81\x6D", "]": b"\x81\x6E", "+": b"\x81\x7B", "-": b"\x81\x7C",
        "%": b"\x81\x93", "→": b"\x81\xA8", "←": b"\x81\xA9", "↑": b"\x81\xAA", "↓": b"\x81\xAB",
        "↘": b"\x81\xAD"}  # (↘: the resident's own glyph, dub_text.c ModKrom)
for _d in range(10):
    SJIS[str(_d)] = bytes([0x82, 0x4F + _d])
UNSJIS = {v[:2]: k for k, v in SJIS.items()}


def u32(d, o):
    return struct.unpack_from("<I", d, o)[0]


class Rt:
    def __init__(self, d):
        self.d = d
        self.dte = [(d[0x40C50 + 2 * i], d[0x40C51 + 2 * i]) for i in range(128)]

    def enc8(self, p):
        o, s = p - BASE, ""
        while self.d[o] not in (0, 0xFF):
            c = self.d[o]
            s += ENC8_SUB[c] if c in ENC8_SUB else chr(c + 0x20)
            o += 1
        return s

    def g12(self, c):
        return ENC12_EXTRA.get(c) or ENC12_SET[c - 0x20]

    def enc12(self, p):
        o, s = p - BASE, ""
        while self.d[o]:
            c = self.d[o]
            if c == 1:
                s += "\n"
            elif c >= 0x80:
                s += self.g12(self.dte[c - 0x80][0]) + self.g12(self.dte[c - 0x80][1])
            else:
                s += self.g12(c)
            o += 1
        return s


def us_text(d, base, p):
    """(text, kind) of a US string: kind 's' (_S) or 'c'"""
    o = p - base
    ff = d.find(b"\xff", o)
    if 0 <= ff and ff - o < 40 and all(b < 0x60 for b in d[o:ff]):
        return "".join(chr(b + 0x20) for b in d[o:ff]), "s"
    s, i = "", o
    while d[i]:
        if d[i] >= 0x80:
            pr = d[i:i + 2]
            s += UNSJIS.get(pr, "\x7f")
            i += 4 if pr == b"\x81\x68" else 2
        else:
            s += chr(d[i])
            i += 1
    return s, "c"


def encode(text, kind):
    if kind == "s":
        if not all(c in S_CHARS for c in text):
            return None
        return bytes(ord(c) - 0x20 for c in text) + b"\xff\0"
    out = b""
    for c in text:
        if c in SJIS:
            out += SJIS[c]
        elif c == " " or c.isascii() and c.isalpha():
            out += c.encode()
        else:
            return None
    return out + b"\0"


def mod_syms():
    nm = subprocess.run(["mipsel-linux-gnu-nm", MOD_ELF], capture_output=True, text=True,
                        check=True).stdout
    return {l.split()[2]: int(l.split()[0], 16) for l in nm.splitlines() if len(l.split()) == 3}


def mod_dra(syms):
    """the mod's DRA as linked (from dra.elf: DRA.BIN is written later)"""
    b = OUT + ".dra"
    subprocess.run(["mipsel-linux-gnu-objcopy", "-O", "binary", MOD_ELF, b], check=True)
    d = open(b, "rb").read()
    os.remove(b)
    return d


# (name, JP table, US table, count, stride, mod symbol,
#  [(field offset, label, RT encoding)], JP index -> mod index)
TABLES = [
    ("equip", 0x4B70, 0x4B04, 217, 0x34, "g_EquipDefs", [(0, "name", 8), (4, "desc", 12)],
     lambda i: i if i < 169 else i + 7),
    ("acc", 0x7784, 0x7718, 90, 0x20, "g_AccessoryDefs", [(0, "name", 8), (4, "desc", 12)],
     lambda i: i),
    ("spell", 0x8418, 0x8410, 28, 0x1C, "g_SpellDefs", [(0, "name", 12), (8, "desc", 12)],
     lambda i: i),
    ("relic", 0x8728, 0x8720, 30, 0x10, "g_RelicDefs", [(0, "name", 12), (4, "desc", 12)],
     lambda i: i),
    ("enemy", 0x8908, 0x8900, 400, 0x28, "g_EnemyDefs", [(0, "name", 8)], lambda i: i),
]
GEN_TABLE = {"equip": 0, "acc": 1, "enemy": 2, "relic": 3}


# menu entries that aren't words: the placeholders drawn in the 8 px menu
# font's own dot glyphs (19: a locked System row, "....."; 41: an empty Time
# attack entry). The retranslation's "----" there drew as garbage
# (2026-12-10): retail's stay
MENU_KEEP = {19, 41}

SMALL = {"of", "the", "a", "an", "and", "to", "in", "on"}


def title(text):
    """title case as the retranslation writes names (2026-12-09: the
    US names kept on the JP dub follow it): each word's first letter, small
    words after the first stay lower case"""
    w = text.split(" ")
    return " ".join(x if (k and x in SMALL) else x[:1].upper() + x[1:] for k, x in enumerate(w))


def longest(text):
    return max(len(x) for x in text.split("\n"))


def write_area(blob):
    """the area's image: the text, the subtitles block (4-aligned) after it,
    the block's address in the last word (game_mod.h MOD_SUB_PTR)"""
    blob += bytes(-len(blob) % 4)
    subs = gen_subtitles.build()
    at = AREA + len(blob)
    blob += subs
    assert len(blob) <= AREA_LEN - 4, "language pack %d bytes > %d" % (len(blob), AREA_LEN - 4)
    open(OUT, "wb").write(blob + bytes(AREA_LEN - 4 - len(blob)) + struct.pack("<I", at))
    return len(blob)


def main():
    if not os.path.exists(RT_DRA):
        write_area(b"")
        print("jp_retrans: no %s, empty pack (JP dub keeps the PSP wording)"
              % os.path.relpath(RT_DRA, ROOT))
        return
    import hashlib
    rtd = open(RT_DRA, "rb").read()
    if hashlib.sha1(rtd).hexdigest() != RT_SHA1:
        sys.exit("FAIL jp_retrans: %s is not the patched Japanese DRA.BIN" % RT_DRA)
    rt, us = Rt(rtd), open(US_DRA, "rb").read()
    syms = mod_syms()
    mod = mod_dra(syms)
    fixed = {(t, i, f) for t, i, f, _ in gen_menu_text.FIXED}
    # the PSP wording the JP dub has had (gen_menu_text.py DUB, written in
    # place): where the retranslation keeps the US text, the JP dub keeps
    # the PSP word, title-cased
    psp = {(t, i, f): p for t, i, f, _, p, _ in gen_menu_text.DUB}

    cand = []  # (label, field address, text bytes, us text, rt text)
    limit = {}
    rows = []
    for name, jo, uo, n, st, sym, fields, to_mod in TABLES:
        for i in range(n):
            m = to_mod(i)
            for off, label, enc in fields:
                rp = u32(rtd, jo + i * st + off)
                r = rt.enc8(rp) if enc == 8 else rt.enc12(rp)
                for a, b in RENAME:
                    r = r.replace(a, b)
                r = r.translate(PLAIN)
                u, kind = us_text(us, BASE, u32(us, uo + i * st + off))
                # the mod's record must hold the same US string
                field = syms[sym] + m * st + off
                mu, _ = us_text(mod, BASE, u32(mod, field - BASE))
                assert mu == u, ("mod record differs", name, i, m, label, u, mu)
                limit[(name, label)] = max(limit.get((name, label), 0), longest(u))
                rows.append((name, i, m, label, field, kind, u, r))
    for i in range(85):
        u, kind = us_text(us, BASE, u32(us, 0x8258 + 4 * i))
        r = rt.enc8(u32(rtd, 0x82C4 + 4 * i))
        for a, b in RENAME:
            r = r.replace(a, b)
        r = r.translate(PLAIN)
        field = syms["g_MenuStr"] + 4 * i
        mu, _ = us_text(mod, BASE, u32(mod, field - BASE))
        if mu != u:
            continue  # a word the mod changed itself (it keeps the mod's)
        if i in MENU_KEEP:
            continue
        rows.append(("menu", i, i, "word", field, kind, u, r))

    entries, report, skipped = [], [], {}
    for name, i, m, label, field, kind, u, r in rows:
        why = None
        lim = len(u) if name == "menu" else limit[(name, label)]
        gt = GEN_TABLE.get(name)
        key = (gt, m, 0 if label == "name" else 4)
        wk = (name, i, label)
        if wk in WORDING:  # chosen with the author, row by row
            r = WORDING[wk] or (title(u) if label == "name" else u)
        for a, b in MARKERS:
            r = r.replace(a, b)
        if wk in WORDING and longest(r) > lim:
            sys.exit("FAIL jp_retrans: wording %s too long (%d > %d): %s" % (wk, longest(r), lim, r))
        if wk not in WORDING and label == "name" and key in psp and (r == u or longest(r) > lim):
            r = title(psp[key])  # (the PSP word, as the list shows it)
        if wk not in WORDING and label == "name" and longest(r) > lim:
            r = title(u)  # too long: the US name, in the list's style
        if r == u:
            continue
        if "\n" in r:
            why = "two lines"
        elif longest(r) > lim:
            why = "too long (%d > %d)" % (longest(r), lim)
        elif gt is not None and key in fixed and wk not in WORDING:
            # (the mod's own fix of the US string wins over the
            # retranslation; our chosen wording wins over both)
            why = "the mod fixes this one"
        b = None if why else encode(r, kind)
        if not why and b is None:
            why = "a character the PS1 font lacks"
        if why:
            skipped[why.split(" (")[0]] = skipped.get(why.split(" (")[0], 0) + 1
            report.append("SKIP %-5s %3d %-4s %-24s | %s | %s" % (name, i, label, why, u, r))
            continue
        entries.append((field, b))
        report.append("TAKE %-5s %3d %-4s | %s -> %s" % (name, i, label, u, r))

    head = 8 + 12 * len(entries)
    blob, body = struct.pack("<II", MAGIC, len(entries)), b""
    for field, b in entries:
        blob += struct.pack("<III", field, AREA + head + len(body), 0)
        body += b
    blob += body
    write_area(blob)
    open(REPORT, "w", encoding="utf-8").write("\n".join(report) + "\n")
    print("jp_retrans: %d strings, %d bytes of %d (skipped: %s)"
          % (len(entries), len(blob), AREA_LEN,
             ", ".join("%s %d" % kv for kv in sorted(skipped.items()))))


if __name__ == "__main__":
    main()
