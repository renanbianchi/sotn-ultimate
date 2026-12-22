// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate resident module (low part): the subtitle engine's half that
// watches the sound queues and finds each line in the language pack's
// subtitles block (game_mod.h MOD_SUB_PTR, tools/gen_subtitles.py); the
// drawing half is subtitles.c (the high part, which had no room for this).
#include <game.h>
#include <sfx.h>

#include "subtitles.h"

extern s16 g_sfxRingBufferWritePos;
// the voices (XA) and the other sound commands PlaySfx queues (dra_bss.h)
extern s16 g_SoundCommandRingBufferWritePos;
extern s16 g_SoundCommandRingBuffer[];
extern SfxRingBufferItem g_SfxRingBuffer[];
#define SFX_RING 0x100      // (dra.h MAX_SND_COUNT)
#define SUB_SFX_START 0x600 // (dra.h SFX_START: the sound ring holds id - it)

static s16 g_SubRead __attribute__((section(".data"))) = -1;
static s16 g_SubCmdRead __attribute__((section(".data"))) = -1;
// (not static: cc1 puts a static zero in .bss whatever its section)
s16 g_SubTimer __attribute__((section(".data"))) = 0;
s16 g_SubFrames __attribute__((section(".data"))) = 0;
u8 g_SubXa __attribute__((section(".data"))) = 0; // the line is a voice's
const char* g_SubText __attribute__((section(".data"))) = NULL;
const char* g_SubBox __attribute__((section(".data"))) = NULL;
// the line started during the Librarian's visit (kept for its whole time:
// the goodbye no longer moves as his menu closes)
u8 g_SubShop __attribute__((section(".data"))) = 0;
u8 g_SubWho __attribute__((section(".data"))) = 0;

// the sounds queued this frame, read where rumble.c reads them (input/pad.c,
// in DRA's ReadPads): the sound driver clears each ring entry it plays
// before the resident's frame code runs (GDB, 2026-12-10)
static void SubFind(s32 id) {
    u8* pack = MOD_SUB_PTR;
    const ModSub* m = (const ModSub*)(pack + 8);
    const ModSub* end = m + *(u16*)(pack + 4);

    if ((u32)pack - MOD_LANG_AREA >= MOD_LANG_AREA_LEN - 8 || ((u32)pack & 3) ||
        *(u32*)pack != SUB_MAGIC) {
        return;
    }
    for (; m < end; m++) {
        // (who's top bit: only with Missing lines Japanese, the PS1 dub's
        // Japanese fills: tools/gen_subtitles.py FILL_JP)
        if (id == m->id && (m->stage == 0xFF || g_StageId == m->stage) &&
            (MOD_STATUS_FLAGS & m->mask) == m->value &&
            (!(m->who & 0x80) || (MOD_ULT_FLAGS2 & MOD_ULT_FILL_JP))) {
            g_SubText = (const char*)pack + m->text;
            g_SubBox = m->box ? (const char*)pack + m->box : NULL;
            g_SubShop = MOD_LIB_SHOP_ON();
            g_SubWho = m->who & 0x7F;
            g_SubTimer = g_SubFrames = m->frames;
            g_SubXa = id < SUB_SFX_START;
        }
    }
}

// the page of the line shown now: past each page mark whose start frame
// has come (the line's frames gone by: g_SubFrames - g_SubTimer)
const char* ModSubPage(void) {
    const u8* s = (const u8*)g_SubText;
    const u8* page = s;
    s32 t = (g_SubFrames - g_SubTimer) >> 1;

    for (; *s; s++) {
        if (*s == SUB_PAGE) {
            if (s[1] > t) {
                break;
            }
            page = s += 2;
            s--;
        }
    }
    return (const char*)page;
}

void ModSubScan(void) {
    s32 w = g_sfxRingBufferWritePos;

    if (g_SubRead < 0) {
        g_SubRead = w;
    }
    while (g_SubRead != w) {
        SubFind(g_SfxRingBuffer[g_SubRead].sndId + SUB_SFX_START);
        g_SubRead = (g_SubRead + 1) & (SFX_RING - 1);
    }
    w = g_SoundCommandRingBufferWritePos;
    if (g_SubCmdRead < 0) {
        g_SubCmdRead = w;
    }
    while (g_SubCmdRead != w) {
        // a voice stopped (sound command 0x90: the confessional's when
        // Alucard stands up, src/st/dai/e_confessional.c ModStopPrayer)
        // ends a voice's line with it; sound lines (Maria's) go on
        if (g_SoundCommandRingBuffer[g_SubCmdRead] == SET_UNK_90 && g_SubXa) {
            g_SubTimer = 0;
        }
        SubFind(g_SoundCommandRingBuffer[g_SubCmdRead]);
        g_SubCmdRead = (g_SubCmdRead + 1) & (SFX_RING - 1);
    }
}
