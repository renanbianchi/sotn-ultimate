// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate: the character sound banks (mods/sotn-ultimate/docs/
// sound_banks.md). A stage's bank per character / version, from the table
// builder/node/char_banks.ts generates (src/st/sel/mod_char_banks.h): the
// first row of the stage whose players include this one gives its PS1 and
// PSP-dub banks, written into DRA's stage table (src/dra/lba_stage.c), which
// DRA's loader reads (src/dra/cd.c). Applied every frame SEL's menu runs
// (src/st/sel/select.c: every way into a game passes there) and by the pause
// menu's costume / version switch (charmenu.c). Any other way to change the
// character or version mid-game must call ModCharBanksApply too.
// One copy, in the resident's high part (char_banks.c, header entry
// charBanks; 2026-12-19, SEL / charmenu space): SEL and charmenu call
// it there, they had a copy each
#ifndef MOD_CHAR_BANKS_APPLY_H
#define MOD_CHAR_BANKS_APPLY_H
#ifndef MOD_CHAR_BANKS_IMPL
#define ModCharBanksApply() (MOD_RES->charBanks())
#else
#include <lba_us.h>
#include "../../../../../src/dra/mod_psp_sfx.h"
#include "../../../../../src/st/sel/mod_char_banks.h"
#ifndef OFF_BIN_NO3RIDE
#define OFF_BIN_NO3RIDE 0 // (a first compile: the disc layout comes later)
#endif
#ifndef OFF_BIN_SFX_PSP
#define OFF_BIN_SFX_PSP 0
#endif

typedef struct {
    u8 stage; // (0: the table's end)
    u8 who;   // MOD_WHO_* of the players it is for
    u32 vh;   // the PS1-dub bank's sector (Lba.vhOff)
    s32 psp; // the PSP-dub bank (Lba.name: its SFX_PSP.BIN-relative sector + 1)
} ModCharBank;

// DRA's g_StagesLba (tools/build_disc.sh checks the address)
#define MOD_STAGES_LBA ((Lba*)0x800A3AD8)

static const ModCharBank g_ModCharBanks[] = {MOD_CHAR_BANKS{0}};

// this game's player variant (MOD_WHO_*)
static s32 ModCharWho(void) {
    if (g_PlayableCharacter == PLAYER_ALUCARD) {
        return MOD_WHO_ALUCARD;
    }
    if (g_PlayableCharacter == PLAYER_RICHTER) {
        return MOD_RIC_COSTUME2() ? MOD_WHO_RICHTER_SAT : MOD_WHO_RICHTER;
    }
    return MOD_MARIA_PSP() ? MOD_WHO_MARIA_PSP : MOD_WHO_MARIA_SAT;
}

void ModCharBanksApply(void) {
#if OFF_BIN_NO3RIDE != 0
    const ModCharBank* r;
    Lba* l;
    s32 who = ModCharWho();
    s32 done = 0;
    s32 st;

    // (the row's address worked out once: room for the swap's music step)
    for (r = g_ModCharBanks; (st = r->stage); r++) {
        if (st != done && (r->who & who)) {
            l = &MOD_STAGES_LBA[st];
            l->vhOff = r->vh;
            l->name = (char*)r->psp;
            done = st;
        }
    }
#endif
    ModCharSwapMusic(); // (char_banks.c: after a costume swap)
}
#endif
#endif
