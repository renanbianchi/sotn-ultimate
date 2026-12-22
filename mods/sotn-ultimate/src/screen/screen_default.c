// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate resident module: the Screen option before the player picks one
// (fullscreen.c: what Full does).
#include <game.h>

// the Screen's default (game_mod.h MOD_ULT_SCREEN_SET): Classic, the bars,
// on every balance until the player picks one in Extra settings
// (2026-12-19; Ultimate was Full before, so a save from then may hold Full
// unchosen); a change applied at once (DRA's display set-up, as the menu's
// exit does)
void func_800E34DC(s32 arg0);
// the two stage buffers (DRA's SetStageDisplayBuffer: 0,0 and 256,0)
static RECT g_ScreenAll = {0, 0, 512, 240};
void ModScreenDefault(void) {
    u8 f = MOD_ULT_FLAGS3;

    if (!(f & MOD_ULT_SCREEN_SET) && g_GameStep == Play_Default &&
        g_GameEngineStep == Engine_Normal) {
        f &= ~MOD_ULT_FULL_SCREEN;
        if (f != MOD_ULT_FLAGS3) {
            MOD_ULT_FLAGS3 = f;
            func_800E34DC(0);
            if (!(f & MOD_ULT_FULL_SCREEN)) {
                // back to the bars: rows the clip no longer reaches keep
                // what Full drew there (each buffer its own frame: they
                // flickered; player report 2026-12-03), so both stage buffers
                // go black once (the menu's exit clears them itself)
                ClearImage(&g_ScreenAll, 0, 0, 0);
            }
        }
    }
}
