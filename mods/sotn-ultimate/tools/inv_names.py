#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""SOTN Ultimate: the inverted castle's first-visit area name banners (the
retail game has none there), in English, made at build time from the
player's own disc with the shared banner font (banner_font.py; no game data
in the repository). Writes mods/sotn-ultimate/include/mod_inv_names.h:
per inverted stage, its compressed banner and a graphics bank for it (in
.text), its rows (40, or 63 for two lines) and its own "seen" castle flag.
src/st/e_stage_name_us.h loads it (mods/sotn-ultimate/src/ptbr/
stage_name_ptbr.h); the popup is placed by gen_mod_layouts.py.

Names: 2026-11-29 ("/" = the line break). The Reverse
Entrance gets none (the Entrance has none either: user)."""
import os
import sys

from banner_font import ROOT, decompress, compress, font, banner, image

# stage macro -> (name, its banner's "seen" flag: castle flag bytes no
# overlay uses, include/game.h; 0x2E0-0x2ED)
NAMES = {
    "RNO0": ("Black / Marble Gallery", 0x2E0),
    "RNO1": ("Reverse / Outer Wall", 0x2E1),
    "RLIB": ("Forbidden Library", 0x2E2),
    "RCAT": ("Floating / Catacombs", 0x2E3),
    "RNO2": ("Death Wing's Lair", 0x2E4),
    "RCHI": ("Reverse Mine", 0x2E5),
    "RDAI": ("Anti-Chapel", 0x2E6),
    "RNO4": ("Reverse Caverns", 0x2E7),
    "RARE": ("Reverse Colosseum", 0x2E8),
    "RTOP": ("Reverse Keep", 0x2E9),
    "RNZ0": ("Necromancy / Laboratory", 0x2EA),
    "RNZ1": ("Reverse / Clock Tower", 0x2EB),
    # our stages (the Saturn's inverted Garden and Prison)
    "RGDN": ("Hell Garden", 0x2EC),
    "RPRS": ("Soul Prison", 0x2ED),
}


def header(path):
    F = font()
    out = ["// Written by mods/sotn-ultimate/tools/inv_names.py: the inverted castle's",
           "// area name banners, from the player's disc", "", "#if 0"]
    for st, (name, flag) in NAMES.items():
        s, two = banner(F, name)
        px = image(s)
        z = compress(px)
        assert decompress(z, 0) == px, st
        out.append("#elif defined(STAGE_IS_%s) // %s" % (st, name.replace(" / ", " ")))
        out.append("#define MOD_INV_NAME_ROWS %d" % (63 if two else 40))
        out.append("#define MOD_INV_FLAG 0x%03X" % flag)
        # the bank: GFX_BANK_COMPRESSED, GFX_ENTRY(256, 64, 128, 128, the
        # banner), GFX_TERMINATE(); in .text (as the PT banners: .data must
        # keep its retail layout), an asm block (cc1-psx drops section
        # attributes)
        out.append("extern u_long* g_ModInvNameBank[];")
        out.append("extern u8 g_ModInvStageName[];")
        out.append('__asm__(".pushsection .text\n.align 2\ng_ModInvNameBank:\n"')
        # (VRAM x 64, y 256; RNZ0's at x 384: include/mod/banner_page.h)
        x = 384 if st == "RNZ0" else 64
        out.append('        ".word 4, 0x%08X, 0x00800080, g_ModInvStageName, -1\n"'
                   % (x << 16 | 0x100))
        out.append('        "g_ModInvStageName:\n"')
        for k in range(0, len(z), 16):
            out.append('        ".byte %s\n"' % ",".join("0x%02X" % b for b in z[k:k + 16]))
        out.append('        ".popsection\n");')
    out += ["#else", "#define MOD_INV_NAME_NONE", "#endif", ""]
    text = "\n".join(out)
    if not os.path.exists(path) or open(path).read() != text:
        open(path, "w").write(text)
    print("mod_inv_names.h: %d banners" % len(NAMES))


if __name__ == "__main__":
    header(sys.argv[1] if len(sys.argv) > 1 else
           os.path.join(ROOT, "mods/sotn-ultimate/include/mod_inv_names.h"))
