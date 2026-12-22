// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate resident module: the demos (the title's and the Librarian's
// tactics): the rules they play with, and the PSP Maria's gear.
#include <game.h>

void func_800E34DC(s32 arg0); // DRA: the display set up for the Screen

// Demos (the title's, the Librarian's tactics) play with the retail rules:
// their keys were recorded with them (Richter's double jump took the
// backflip's double Jump and the Dracula demo lost sync, player report
// 2026-12-08). The PS1 balance flag (Classic) is set while one plays and the
// player's own value put back after (the next frame of play out of it).
// The Screen too: Full's code values include the Cross pillars' speed (3 to
// 10 a frame), so boss Richter's Holy Cross hit Alucard before the Richter
// Tactic's mist (player report 2026-12-19; GDB vs retail): Classic while one
// plays (the bits in g_DemoBal with the balance's 0x40), the display set
// again in play after it when Full comes back
#define DEMO_SCR (MOD_ULT_FULL_SCREEN | MOD_ULT_SCREEN_SET)
static s8 g_DemoBal __attribute__((section(".data"))) = -1;
static u8 g_DemoDisp = 0;
void ModDemoBalance(void) {
    if (g_DemoMode != Demo_None) {
        if (g_DemoBal < 0) {
            g_DemoBal = (MOD_STATUS_FLAGS & MOD_FLAG_PS1_BALANCE) |
                        (MOD_ULT_FLAGS3 & DEMO_SCR);
        }
        MOD_STATUS_FLAGS |= MOD_FLAG_PS1_BALANCE;
        MOD_ULT_FLAGS3 =
            (MOD_ULT_FLAGS3 & ~MOD_ULT_FULL_SCREEN) | MOD_ULT_SCREEN_SET;
    } else if (g_DemoBal >= 0) {
        MOD_STATUS_FLAGS = (MOD_STATUS_FLAGS & ~MOD_FLAG_PS1_BALANCE) |
                           (g_DemoBal & MOD_FLAG_PS1_BALANCE);
        MOD_ULT_FLAGS3 = (MOD_ULT_FLAGS3 & ~DEMO_SCR) | (g_DemoBal & DEMO_SCR);
        g_DemoDisp = g_DemoBal & MOD_ULT_FULL_SCREEN;
        g_DemoBal = -1;
    } else if (
        g_DemoDisp && g_GameState == Game_Play && g_GameStep == Play_Default &&
        g_GameEngineStep == Engine_Normal) {
        g_DemoDisp = 0;
        func_800E34DC(0);
    }
}

// The PSP's Maria Tactics demo (DRA demo.c slot 26 -> CEN, the only demo
// there): the PSP's demo gear for it (its DemoGameInit, STAGE_CEN; DRA has
// no room for it), set through the playback's loading steps, before the
// stage and the weapon load. Called from the pad hook (input/pad.c), which
// runs in every state: the tactics load through the Now Loading screen,
// where ModResFrame doesn't run, and CEN's file (the PSP fight or the
// Saturn's) is picked there (2026-12-17: Boss Maria = Saturn played
// the demo against the Saturn fight)
void ModTacticsGear(void) {
    PlayerStatus* st = &g_Status;

    if (g_DemoMode != Demo_Playback || g_StageId != STAGE_CEN ||
        g_GameStep == Play_Default) {
        return;
    }
    // (the Leather Shield and 30 hearts are DemoGameInit's defaults)
    st->equipment[LEFT_HAND_SLOT] = ITEM_BASTARD_SWORD;
    st->subWeapon = 2;
    st->statsBase[0] = 20;
    st->statsBase[2] = 20;
    // her fight is the PSP's (BIN/CENP.BIN, src/dra/cd.c), whatever the
    // select screen set; the demo's end restores the save's flags
    st->saveName[11] |= MOD_FLAG_MARIA_BOSS_PSP;
}
