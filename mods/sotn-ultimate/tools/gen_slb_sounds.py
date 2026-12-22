#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Saturn port mod: the Skeleton Leader's boss stage sound bank (the
Underground Garden's room 2 as a stage of its own, STAGE_TE5).

The build makes it with the builder's TypeScript
(mods/sotn-ultimate/tools/builder/src/stage_sounds.ts, key "slb"); this is
the same table on the Garden's Python builder
(mods/sotn-ultimate/tools/gen_gdn_sounds.py), as gen_rgdn_sounds.py: the
boss's two Saturn-only sounds (SD/SD_TEI.CRT, the Garden's stage bank) in
the slots of the PS1 stage ids its code plays (MOD_SFX_* in the generated
mods/sotn-ultimate/src/garden/slb/mod_slb_sfx.h), and the reward jingle's
instrument: SFX_BOSS_DEFEATED's notes 69..64 (vab 3, program 1, tone 14),
the Saturn's jingle instrument (SD_TEI v00) being this PS1 sample 6
semitones up (correlation 0.88), at half rate. Written as
build/us/SD_ZKTE5.VH/.VB (the unused TE5 stage's bank slot; lba_stage.c's
0x4A row loads TE5's).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_gdn_sounds as gs  # noqa: E402

gs.OUT = os.path.join(gs.ROOT, "build/us/SD_ZKTE5")
gs.HEADER = os.path.join(gs.ROOT, "mods/sotn-ultimate/src/garden/slb/mod_slb_sfx.h")
gs.LABEL = "slb"
gs.DESCRIPTION = "the boss stage's own sounds (its stage bank, build/us/SD_ZKTE5)"
gs.UNCAPPED = set()
gs.SOUNDS = [
    ("BOSS_BOMB", 0x8F7, 0x70B),
    ("BOSS_DEATH", 0x8F8, 0x72D),
]
gs.SATURN_PRIORITY = {}
gs.COPIES = []
gs.INSTRUMENTS = []
gs.PS1_TONES = [("disks/us/ST/WRP/SD_ZKWRP", 1, 14, 2)]
gs.PS1_PAIRS = False


def render(sid, cap):
    import saturn_sfx
    path = os.path.join(gs.WORK, "slb_%X_%d.wav" % (sid, cap))
    return saturn_sfx.render_to_wav(sid, path=path, max_rate=cap)


if __name__ == "__main__":
    for cap in gs.RATE_CAPS:
        if gs.build(render, gs.instrument, cap) is not None:
            break
    else:
        raise SystemExit("the boss stage's sounds don't fit its bank at any rate cap")
