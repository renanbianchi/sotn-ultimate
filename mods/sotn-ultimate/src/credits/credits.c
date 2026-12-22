// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate resident module: the staff roll's additions (SEL calls it
// through ModResHeader.credits; src/st/sel/ending.c, credits.c). Here only
// the read and the calls: the code itself is in the file read, with its
// text (src/credits/credits_roll.c, 2026-12-11).
//
// - Its text (mods/sotn-ultimate/tools/gen_credits.py: the versions'
//   credits the US roll lacks and the mod's thanks) is in ARC_F2.BIN after
//   the pause menu's code; it is read into DEMO_KEY_PTR (8 KB, untouched
//   through the endings: GDB, 2026-11-12) by borrowing the demo-key load,
//   before the ending's movie (the CD free: no XA to break).
// - The roll reads it just before Konami's copyright block, then goes back.
// - Music, by dub: the PSP English dub opens with the PSP's ending theme
//   ("Mournful Serenade", MU_MOD_CREDITS_PSP), the others with "I Am the
//   Wind" (the PS1's and the Saturn's); when that one has ended (DRA's
//   playing id back to 0), the other follows. Our part scrolls 7/6 slower
//   (a frame in 7 skipped) so the roll ends with the second song, and the
//   fade waits for it to end (at most a minute).
#include <game.h>
#include <disk.h>
#include <lba.h>
#include <sfx.h>
#include "../../include/mod_credits.h"

extern struct {
    s32 loc; // its sector
    s32 cb;
    s32 size;      // bytes
} g_LbaBinDemokey; // src/dra/cd.c (the load borrowed)

typedef struct {
    u32 magic;
    s32 (*roll)(s32 op, void* a, void* b); // credits_roll.c CreditsRoll
} ModCreditsBlock;
#define BLOCK ((ModCreditsBlock*)DEMO_KEY_PTR)

static s32 g_CrLoad = 0;    // 0 not asked, 1 reading, 2 done
static s32 g_CrDemoLoc = 0; // the demo-key file's own sector

static s32 ModCreditsLoad(void) {
    if (g_CrLoad == 2) {
        return 0;
    }
    if (g_CdStep != CdStep_None) {
        return 1;
    }
    if (g_CrLoad == 0) {
        g_CrDemoLoc = g_LbaBinDemokey.loc;
        g_LbaBinDemokey.loc = OFF_BIN_ARC_F2 + MOD_CREDITS_SECTOR;
        g_LbaBinDemokey.size = MOD_CREDITS_SIZE;
        BLOCK->magic = 0; // (a failed read: the retail roll)
        g_LoadOvlIdx = 0; // (not the pause menu's: DEMO_KEY_PTR)
        g_LoadFile = CdFile_DemoKey;
        g_CdStep = CdStep_LoadInit;
        g_CrLoad = 1;
        return 1;
    }
    g_LbaBinDemokey.loc = g_CrDemoLoc;
    g_LbaBinDemokey.size = 0x2000;
    g_CrLoad = 2;
    return 0;
}

s32 ModCredits(s32 op, void* a, void* b) {
    s32 r;

    if (op == MOD_CREDITS_OP_LOAD) {
        return ModCreditsLoad();
    }
    if (g_CrLoad != 2 || BLOCK->magic != MOD_CREDITS_MAGIC) {
        return 0; // (the retail roll)
    }
    r = BLOCK->roll(op, a, b);
    if ((op == MOD_CREDITS_OP_FRAME && r == 2) ||
        (op == MOD_CREDITS_OP_DONE && !r)) {
        g_CrLoad = 0; // (the roll is over: the next ending reads it again)
    }
    return r;
}
