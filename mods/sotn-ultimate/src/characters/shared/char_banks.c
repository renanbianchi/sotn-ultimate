// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate resident module (high part): the character sound banks'
// table and its apply, for SEL and the pause menu (char_banks.h), and the
// Entrance's music after a costume / version swap
#include <game.h>
#include <disk.h>
#include <sfx.h>

u32 ModStageMusic(void);  // src/dra/5087C.c: the stage's music, per player
bool func_80131F68(void); // DRA: the music still stopping
void PlaySfx(s32 id);     // (DRA's takes an s16: the same register)
void SsUtAllKeyOff(short mode);

// A costume / version swap from Richter's or Maria's pause menu
// (2026-12-19): the Entrance (NO3 / NP3) picks its music by the player
// only as the stage loads, so the old song went on; its sound bank holds
// the song's loop cache (sound_banks.md), so the old one's had no join.
// Their menu sets g_ModDub.swapMusic when the song changes. Once the
// swap's files are in and the CD is free (both g_CdStep and the sound
// system's g_IsUsingCd, as the Dub change's reload waits: a load started
// with the music's stop in the same frame hung at CdStep_5, GDB):
// the stage's bank for the new player (the table, applied every frame)
// loads with the old song still on, as the Dub change's does; then the
// old song stops and the new one starts from its beginning, retail's
// way (5087C.c MENU_STEP_EXIT_BEGIN: the stop each frame until done).
// Run by ModCharBanksApply, every frame of the resident's ModResFrame
static inline void ModCharSwapMusic(void) {
    s32 st = g_ModDub.swapMusic;

    if (!st || (g_ModDub.charSwap | g_CdStep | g_IsUsingCd)) {
        return;
    }
    if (st == 1) {
        SsUtAllKeyOff(0);
        // (the stage's row: the menu's exit leaves g_LoadOvlIdx at the
        // familiar's, menu.c; 0x7E read the wrong row and hung GDB)
        g_LoadOvlIdx = g_StageId;
        g_LoadFile = CdFile_StageSfx;
        g_CdStep = CdStep_LoadInit;
        g_ModDub.swapMusic = 2;
        return;
    }
    PlaySfx(SET_STOP_MUSIC);
    if (!func_80131F68()) { // (the old song stopped)
        g_ModDub.swapMusic = 0;
        PlaySfx(currentMusicId = ModStageMusic());
    }
}

#define MOD_CHAR_BANKS_IMPL
#include "char_banks.h"
