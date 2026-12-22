#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""The PSP's Maria Tactics demo: build/us/DEMOKEY.BIN is
the PS1's BIN/DEMOKEY.BIN with slot 26 (MARIA_TACTICS, filler on the PS1)
replaced by the PSP's (its BIN/DEMOKEY.BIN, 0x2000 bytes a slot: 5509 frames
of the Maria fight in CEN, src/dra/demo.c demo_stages). Read from the
player's discs (disks/us, disks/psp); nothing of it is stored in the repo.
Without the PSP disc the retail file is used as is."""
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
SLOT, LEN = 26, 0x2000
ps1 = os.path.join(ROOT, "disks/us/BIN/DEMOKEY.BIN")
psp = os.path.join(ROOT, "disks/psp/BIN/DEMOKEY.BIN")
out = os.path.join(ROOT, "build/us/DEMOKEY.BIN")


def main():
    d = bytearray(open(ps1, "rb").read())
    if not os.path.exists(psp):
        print("psp tactics: no PSP disc, retail DEMOKEY.BIN")
        if os.path.exists(out):
            os.remove(out)
        return
    q = open(psp, "rb").read()
    slot = q[SLOT * LEN:(SLOT + 1) * LEN]
    if len(slot) != LEN or len(d) < (SLOT + 1) * LEN:
        sys.exit("FAIL psp tactics: DEMOKEY.BIN sizes")
    # the PSP's mist is L+R (include/game.h BTN_MIST): its keys hold
    # L1 (0x4, the PS1's mist) for the mist, with a few frames of 0x2 (the
    # PS1's R2, its wolf) where one shoulder landed first / let go last; the
    # PSP waited for the pair, the PS1 turned into the wolf (user test,
    # 2026-12-11). No other key of the demo uses 0x2: cleared
    slot = bytearray(slot)
    for i in range(0, LEN - 2, 3):
        if slot[i] == 0xFF and slot[i + 1] == 0xFF:
            break
        slot[i] &= ~0x02 & 0xFF
    d[SLOT * LEN:(SLOT + 1) * LEN] = slot
    open(out, "wb").write(d)
    print("psp tactics: DEMOKEY.BIN slot %d from the PSP's" % SLOT)


if __name__ == "__main__":
    main()
