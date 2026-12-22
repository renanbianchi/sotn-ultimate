// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate: the Castle Entrance's intro forest (map column 0 row 46 in
// play for every character, 18 screens wide; GDB 2026-12-18, Alucard and
// Maria) with Screen Full on the Ultimate balance: Alucard's is his castle
// flag (MOD_ULT_ON), Richter's and the Marias' the Balance (MOD_RIC_ULTIMATE:
// the PS1-balance bit clear), so each character's own is tested:
// its big front trees over the parallax layers fill about 4 screens a
// frame, so the 240 rows Full draws (paul_met's Quality Hack) went past the
// frame and the run slowed to 30 fps there (GDB, 2026-12-18). There
// the drawing stops at row 207, as retail's (Classic) height holds 60, and
// the rows under it are a black bar: the sky and the canopy keep Full's top.
// Each frame from NO3's Update (src/st/st_update.h; the resident has no
// room for it): both buffers' clip, the two stage buffers cleared once when
// it shortens; back to 240 out of the room (the pause menu's exit rewrites
// the clip: set again on the next frame)
#define FOREST_ROWS 207

// (Alucard's Ultimate: its byte alone, which only his games set; the
// forest is the new game's first area, its Balance as just chosen. NO3 has
// no room for more)
// the two stage buffers (DRA's SetStageDisplayBuffer: 0,0 and 256,0;
// .rodata: NO3's .data stays retail's; DRA's own copy, g_Vram, isn't linked
// to the stages)
static const RECT g_ForestScreen = {0, 0, 512, 240};

static __inline__ void ModForestBar(void) {
    s32 h;

    if (!MOD_FULL_SCREEN()) {
        return; // (Classic: DRA's own bars)
    }
    // Ultimate: the PS1-balance bit clear (Alucard's Ultimate is built on
    // the Saturn balance, which clears it too) and Alucard's Ultimate flag,
    // or Richter / a Maria (their Balance is the bit alone)
    h = 0xF0;
    if (!g_Tilemap.left && g_Tilemap.top == 46 && !MOD_PS1_BALANCE() &&
        ((MOD_ULT_FLAGS & MOD_ULT_ON) | g_PlayableCharacter)) {
        h = FOREST_ROWS;
    }
    if (g_GpuBuffers[0].draw.clip.h == h) {
        return;
    }
    g_GpuBuffers[0].draw.clip.h = g_GpuBuffers[1].draw.clip.h = h;
    if (h != 0xF0) {
        // (once, as it shortens: the forest's first frame, out of the
        // loading screen; nothing draws under the clip after)
        ClearImage((RECT*)&g_ForestScreen, 0, 0, 0);
    }
}
