#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""SOTN Ultimate: the subtitles pack (src/subtitles/subtitles.c).

The lines the subtitle engine shows: a voice or sound id, how long the line
stays up, where it plays, who says it (the band goes over that one's head)
and its text ('\\n' starts a second row; a row holds 30 characters on the
256-wide play screen). A block of the language pack: tools/gen_jp_retrans.py
puts it after the JP text and its address in the area's last word
(game_mod.h MOD_SUB_PTR), so the resident keeps only the engine; another
language's pack would carry its own lines the same way:

  "SUB1", u16 count, u16 0, then count entries {u16 id, u16 frames, u8 stage,
  u8 flags mask, u8 flags value (MOD_STATUS_FLAGS & mask == value), u8 who,
  u16 text, u16 box text (0: none); offsets from the block's start}, then
  the texts (0-ended).

The box text: the line rewrapped for the free box beside the Librarian's
chair (rows up to 190, 13 characters a row), shown there while his menus
fill the rest of the screen.

The lines (2026-12-10; Japanese transcribed):
  - the Saturn Maria fight's spoken battle clips (Saturn SD_TMARI voices,
    Japanese in every dub);
  - the Librarian's voice-only lines and Alucard's in the shop, with the JP
    dub (its PSP Japanese takes 170a-180a; the other dubs say them in
    English).
The subtitles idea comes from the SOTN Ultimate add-on (Gerardo, aquagon-drag).
"""
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from familiar_subtitles import FAMILIAR_LINES  # noqa: E402  (Gerardo / aquagon's)

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "../../.."))
ROW_MAX = 30
BOX_MAX = 13  # subtitles.c SUB_BOX_*

# where: (stage, MOD_STATUS_FLAGS mask, value); who: subtitles.c SUB_W_*
STAGE_CEN, STAGE_LIB, STAGE_DAI = 0x08, 0x02, 0x06  # include/game.h
FLAG_MARIA_BOSS_PSP, FLAG_JP_DUB = 0x04, 0x20  # mod/characters.h, mod/dubs.h
SAT_MARIA = (STAGE_CEN, FLAG_MARIA_BOSS_PSP, 0)  # the Saturn boss fight
LIB_JP = (STAGE_LIB, FLAG_JP_DUB, FLAG_JP_DUB)  # the Long Library, JP dub
DAI_JP = (STAGE_DAI, FLAG_JP_DUB, FLAG_JP_DUB)  # the Royal Chapel, JP dub
W_NONE = 0  # no speaker: low in the middle
# the small box at the bottom between the minimap's two bottom places (17
# characters a row; the priest, 2026-12-11)
W_LOW = 4
W_FAMILIAR = 5  # the familiar (always entity 4)
ANY_JP = (0xFF, FLAG_JP_DUB, FLAG_JP_DUB)  # any area (stage 0xFF), JP dub
# the PS1 dub with Extra settings "Missing lines" Japanese (MOD_ULT_FILL_JP):
# the voices it fills with the Japanese takes (mod/options.h MOD_XA_FILL:
# the Nose Demon's 0x45E-0x46F, the Half-Faerie's 0x4A1-0x4D7). who | FILL_JP
# asks the engine for that option too
FLAG_PS1_DUB = 0x08  # mod/dubs.h
ANY_PS1 = (0xFF, FLAG_PS1_DUB | FLAG_JP_DUB, FLAG_PS1_DUB)
FILL_JP = 0x80
FILLED = [(0x45E, 0x46F), (0x4A1, 0x4D7)]
LOW_MAX = 17
W_MARIA, W_LIBRARIAN, W_ALUCARD = 1, 2, 3


def cen_sfx(name):
    """an id from src/st/cen/mod_cen_sfx.h (gen_cen_sounds.py)"""
    h = open(os.path.join(ROOT, "src/st/cen/mod_cen_sfx.h")).read()
    return int(re.search(r"#define %s (0x[0-9A-Fa-f]+)" % name, h).group(1), 16)


LINES = [
    # (id, frames, where, who, text[, box text])
    (cen_sfx("MOD_SFX_MB_DASH"), 90, SAT_MARIA, W_MARIA, "Guardian Knuckle!"),
    (cen_sfx("MOD_SFX_MB_HOLY"), 90, SAT_MARIA, W_MARIA, "O Lord, pass judgment!"),
    (cen_sfx("MOD_SFX_MB_SUMMON"), 100, SAT_MARIA, W_MARIA,
     "Everyone, lend me\nyour strength!"),
    # the Librarian (src/st/lib/e_shop.c; 0x3B9: his visit script's greeting,
    # 0x3B7 the same take)
    (0x3B9, 280, LIB_JP, W_LIBRARIAN, "Oh, Lord Alucard...\nWhat else may I do for you?",
     "Oh, Lord\nAlucard...\nWhat else may\nI do for you?"),
    (0x3B7, 280, LIB_JP, W_LIBRARIAN, "Oh, Lord Alucard...\nWhat else may I do for you?",
     "Oh, Lord\nAlucard...\nWhat else may\nI do for you?"),
    (0x3A9, 90, LIB_JP, W_ALUCARD, "I'm interested in this.",  # NA_VO_AL_INTERESTED
     "I'm\ninterested\nin this."),
    (0x3B3, 195, LIB_JP, W_LIBRARIAN, "Then please, have a look\nat this.",
     "Then please,\nhave a look\nat this."),
    (0x3AD, 190, LIB_JP, W_LIBRARIAN, "Thank you very much.",  # NA_VO_ML_THANKS
     "Thank you\nvery much."),
    (0x3AE, 100, LIB_JP, W_LIBRARIAN, "Well then...", "Well then..."),
    (0x3B2, 160, LIB_JP, W_LIBRARIAN, "Please do come again.",  # NA_VO_ML_FAREWELL
     "Please do\ncome again."),
    # the confessional priest's prayer (src/st/dai/e_confessional.c UNK_4E7,
    # its JP take fats1a, 6.5 s): text and page starts (frames) from the
    # SOTN Ultimate add-on (Gerardo, aquagon-drag: mod_confess_sub.h),
    # checked against the recording (pauses at 2.9 s and 5.5 s); rewrapped for the
    # small bottom box, the blessing split in two at "the Son" (~4.2 s)
    (0x4E7, 420, DAI_JP, W_LOW, [
        (0, "Feel free to rest\nhere for a while."),
        (174, "In the name\nof the Father,"),
        (252, "the Son, and the\nHoly Spirit."),
        (330, "Amen."),
    ]),
]


# the familiars' lines (tools/familiar_subtitles.py)
for _fam in FAMILIAR_LINES.values():
    for _sid, _frames, _text in _fam:
        LINES.append((_sid, _frames, ANY_JP, W_FAMILIAR, _text))
        if any(lo <= _sid <= hi for lo, hi in FILLED):
            LINES.append((_sid, _frames, ANY_PS1, W_FAMILIAR | FILL_JP, _text))


def build():
    """the block's bytes (4-aligned)"""
    head = struct.pack("<4sHH", b"SUB1", len(LINES), 0)
    ent_len = 12 * len(LINES)
    texts = b""
    ents = b""
    seen = {}
    def put(text, limit):
        nonlocal texts
        if isinstance(text, list):  # pages: (start frame, text)
            for row in "\n".join(t for _, t in text).split("\n"):
                assert len(row) <= limit, "subtitle row too long: %s" % row
            enc = text[0][1].encode("ascii")
            for start, t in text[1:]:
                assert 0 < start < 512 and start % 2 == 0, start
                enc += bytes([1, start // 2]) + t.encode("ascii")
            key = enc
            if key not in seen:
                seen[key] = len(head) + ent_len + len(texts)
                texts += enc + b"\0"
            return seen[key]
        for row in text.split("\n"):
            assert len(row) <= limit, "subtitle row too long (%d > %d): %s" % (len(row), limit, row)
            assert all(0x20 <= ord(c) < 0x7F for c in row), "not ASCII: %s" % row
        if text not in seen:
            seen[text] = len(head) + ent_len + len(texts)
            texts += text.encode("ascii") + b"\0"
        return seen[text]

    for line in LINES:
        sid, frames, where, who, text = line[:5]
        if who == W_LOW:
            for _, t in (text if isinstance(text, list) else [(0, text)]):
                for row in t.split("\n"):
                    assert len(row) <= LOW_MAX, "bottom box row too long: %s" % row
        box = put(line[5], BOX_MAX) if len(line) > 5 else 0
        ents += struct.pack("<HHBBBBHH", sid, frames, where[0], where[1], where[2], who,
                            put(text, ROW_MAX), box)
    block = head + ents + texts
    block += bytes(-len(block) % 4)
    print("subtitles: %d lines, %d bytes" % (len(LINES), len(block)))
    return block


if __name__ == "__main__":
    build()
