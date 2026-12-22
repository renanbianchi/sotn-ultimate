// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate: the staff roll's additions, the code with its text. Read
// from BIN/ARC_F2.BIN into DEMO_KEY_PTR before the ending's movie by the
// resident (src/credits/credits.c, which SEL calls through
// ModResHeader.credits: src/st/sel/ending.c, credits.c) and run from there:
// situational code out of the resident (2026-12-11, room for the pause
// menu's Bestiary). Built by mods/sotn-ultimate/tools/build_credits.sh
// against DRA's symbols, linked at DEMO_KEY_PTR, no .bss.
//
// - Its text (mods/sotn-ultimate/tools/gen_credits.py: the versions'
//   credits the US roll lacks and the mod's thanks, credits_script.h): the
//   roll reads it just before Konami's copyright block, then goes back.
// - Music, by dub: the PSP English dub opens with the PSP's ending theme
//   ("Mournful Serenade", MU_MOD_CREDITS_PSP), the others with "I Am the
//   Wind" (the PS1's and the Saturn's); when that one has ended (DRA's
//   playing id back to 0), the other follows. Our part scrolls 7/6 slower
//   (a frame in 7 skipped) so the roll ends with the second song, and the
//   fade waits for it to end (at most a minute).
#include <game.h>
#include <sfx.h>
#include "../../../../src/dra/mod_xa_music.h"
#include "../../include/mod_credits.h"
#include "credits_script.h" // g_CrScript (build/us/mod/credits)

extern s16 g_PlayingXaBgmId;         // the XA track playing (its id - 0x300)
extern s16 g_CdSoundCommandQueuePos; // music commands queued
void PlaySfx(s16 sfxId);

s32 CreditsRoll(s32 op, void* a, void* b);
// the header the resident reads (first, at DEMO_KEY_PTR)
__asm__(".text\n"
        ".word " MOD_CREDITS_MAGIC_STR "\n"
        ".word CreditsRoll\n");

static u8* g_CrReturn = (u8*)1; // where the retail script goes on, in ours
static s32 g_CrChain = 1;       // 0 before ours, 1 in it, 2 after
static s32 g_CrMusic = 1;       // 0 off, 1 first asked, 2 on, 3 second asked,
                                // 4 on, 5 both over
static u16 g_CrSecond = 1;      // the second song's id
static s32 g_CrSkip = 1;        // frames toward the skipped one
static s32 g_CrWait = 1;        // frames waited for the music after the roll
static s32 g_CrHold = 1;        // the roll over, the music still on
// (all set by START: non-zero here so they are .data, not .bss)

// the roll's music starts (STEP_CLEAR_SCREEN); staff: the "STAFF" name code
// (no ending before it: nothing playing)
static void ModCreditsStart(s32 staff) {
    s32 psp = !(MOD_STATUS_FLAGS & (MOD_FLAG_PS1_DUB | MOD_FLAG_JP_DUB));
    u16 first = psp ? MU_MOD_CREDITS_PSP : MU_STAFF_CREDITS;

    g_CrSecond = psp ? MU_STAFF_CREDITS : MU_MOD_CREDITS_PSP;
    if (staff || !g_PlayingXaBgmId) {
        PlaySfx(first);
    } else if (g_PlayingXaBgmId == g_CrSecond - 0x300) {
        // (the ending started the other one already: it goes first)
        g_CrSecond = first;
    }
    g_CrMusic = 1;
    g_CrChain = 0;
    g_CrReturn = NULL;
    g_CrSkip = 0;
    g_CrWait = 0;
    g_CrHold = 0;
}

static void ModCreditsMusic(void) {
    switch (g_CrMusic) {
    case 1:
    case 3:
        if (g_PlayingXaBgmId) {
            g_CrMusic++;
        }
        break;
    case 2:
        if (!g_PlayingXaBgmId && !g_CdSoundCommandQueuePos) {
            PlaySfx(g_CrSecond);
            g_CrMusic = 3;
        }
        break;
    case 4:
        if (!g_PlayingXaBgmId) {
            g_CrMusic = 5;
        }
        break;
    }
}

// the hold's end (or none): the next roll starts clean
static void ModCreditsReset(void) {
    g_CrHold = 0;
    g_CrMusic = 0; // (the resident reads the file again for the next ending)
}

// every frame of the roll: 1 skip the roll this frame (our part's pace, or
// the hold after it), 2 the hold is over (on to the fade)
static s32 ModCreditsFrame(void) {
    ModCreditsMusic();
    if (g_CrHold) {
        if (g_CrMusic >= 2 && g_CrMusic < 5 && ++g_CrWait < 60 * 60) {
            return 1;
        }
        ModCreditsReset();
        return 2;
    }
    if (g_CrChain == 1 && ++g_CrSkip >= 7) {
        g_CrSkip = 0;
        return 1;
    }
    return 0;
}

// before the roll reads its next byte: into our text at the copyright
// block, back at its end
static void ModCreditsChain(u8** cur, u8* base) {
    if (g_CrChain == 0 && *cur == base + MOD_CREDITS_TAIL) {
        if (sizeof(g_CrScript) > 1) {
            g_CrReturn = *cur;
            *cur = (u8*)g_CrScript;
            g_CrChain = 1;
        } else {
            g_CrChain = 2;
        }
    } else if (g_CrChain == 1 && *cur == (u8*)g_CrScript + sizeof(g_CrScript)) {
        *cur = g_CrReturn;
        g_CrChain = 2;
    }
}

// the roll is over; 1: hold it (the music still playing; FRAME ends it)
static s32 ModCreditsDone(void) {
    if (g_CrMusic >= 2 && g_CrMusic < 5) {
        g_CrHold = 1;
        return 1;
    }
    ModCreditsReset();
    return 0;
}

s32 CreditsRoll(s32 op, void* a, void* b) {
    switch (op) {
    case MOD_CREDITS_OP_START:
        ModCreditsStart((s32)a);
        return 0;
    case MOD_CREDITS_OP_FRAME:
        return ModCreditsFrame();
    case MOD_CREDITS_OP_CHAIN:
        ModCreditsChain((u8**)a, (u8*)b);
        return 0;
    case MOD_CREDITS_OP_DONE:
        return ModCreditsDone();
    }
    return 0;
}
