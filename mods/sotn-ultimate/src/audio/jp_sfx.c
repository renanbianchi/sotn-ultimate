// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate resident module: the JP sound banks' choice, out of DRA
// (no room: src/dra/cd.c UpdateCd calls it through ModResHeader.jpSfx,
// mods/sotn-ultimate/src/disc/cd_mod_files.h ModJpSfx).
//
// The JP dub's version of the PSP dub's stage / familiar bank psp (its
// SFX_PSP.BIN sector + 1): its sector, -1 for the retail bank, 0 for the
// PSP one (the Japanese clips are the same, or no JP dub). Also with the PS1
// dub's Missing lines Japanese (game_mod.h MOD_FILL_JP): the Pixie's and the
// Nose Demon's banks, the only ones the PS1 dub asks for (cd.c)
#include <game.h>
#include <lba.h>

#ifndef OFF_BIN_JP_SD
#define OFF_BIN_JP_SD 0 // (the first compile, as in src/dra/cd.c)
#endif

// psp 0: Castle Center's bank with the PS1 dub (cd.c): the PSP boss's
// Japanese clips with Missing lines Japanese (cd_mod_files.h
// MOD_JP_SD_CENP), else 0 (cd.c's choice stays)
#define MOD_JP_SD_CENP 158
s32 ModResJpSfx(s32 psp) {
    u16(*p)[2];

    if (!psp) {
        return OFF_BIN_JP_SD && (MOD_STATUS_FLAGS & MOD_FLAG_MARIA_BOSS_PSP) &&
                       MOD_FILL_JP()
                   ? OFF_BIN_JP_SD + MOD_JP_SD_CENP
                   : 0;
    }
    if (!OFF_BIN_JP_SD || !(MOD_JP_DUB_ON() || MOD_FILL_JP()) ||
        g_ModDub.jp.magic != MOD_JP_MAGIC) {
        return 0;
    }
    for (p = g_ModDub.jp.sfx; (*p)[0]; p++) {
        if ((*p)[0] == psp) {
            return (*p)[1] == 0xFFFF ? -1 : OFF_BIN_JP_SD - 1 + (*p)[1];
        }
    }
    return 0;
}
