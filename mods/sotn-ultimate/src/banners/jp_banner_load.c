// SPDX-License-Identifier: AGPL-3.0-or-later
// Links into: the resident module (mods/sotn-ultimate/tools/build_resident.sh),
// called from input/pad.c ModPadRead in every game state.
//
// SOTN Ultimate: the Japanese dub's area name banners (include/mod/
// jp_banner.h). When an area with one (MOD_JPB_AREAS0/1: build/us/mod/
// resident/jp_banners.h) loads and the Japanese dub is on, its file (the
// popup's code and picture; slot g_StageId of BIN/ARC_F2.BIN's banner
// files, after the Bestiary's screen) is read into the demo-key buffer,
// borrowing the demo-key load as the Bestiary does. The area's own popup
// (entity 9 in every area with a banner: jp_banners.py checks) is held
// until the file is in, then started again under the file's code; if the
// buffer is taken while it shows (the Bestiary, the Screen option's live
// switch), it ends.
#include <game.h>
#include "../../../../src/dra/dra.h" // CdFile
#include <disk.h>
#include <lba.h>
#include "../../include/mod/jp_banner.h"
#include "../../include/mod_credits.h" // (the Bestiary's file follows)
#include "../bestiary/bestiary.h"
#include "jp_banners.h" // (build/us/mod/resident: jp_banners.py)

// the read: src/audio/cd_borrow.c
void ModCdBorrow(u32 loc, u32 size);
s32 ModCdBorrowDone(void);

// the files' first sector: after the Bestiary's (exit.c reads that one)
#define JPB_SECTOR                                                             \
    (OFF_BIN_ARC_F2 + MOD_CREDITS_SECTOR + MOD_CREDITS_SIZE / 0x800 +          \
     MOD_BEST_SIZE / 0x800)

static s16 g_JpbAsked = -1; // the area whose file was asked for

// the popup, held: nothing until its file is in
static void JpbWait(Entity* self) {}

void ModJpBanner(void) {
    Entity* e;
    u32 s = g_StageId;
    s32 ok, on;

#if defined(MOD_PTBR)
    return; // (its area names live in that buffer during play)
#endif
    if (ModCdBorrowDone()) { // (our read)
        return;
    }
    // (never in a demo: its input recording is in the same buffer,
    // DEMO_KEY_PTR; the Librarian's Tactics replayed the banner's bytes as
    // buttons, user/tester report 2026-12-16, GDB)
    on = g_GameState == Game_Play && g_DemoMode == Demo_None && s < 64 &&
         ((s < 32 ? MOD_JPB_AREAS0 >> s : MOD_JPB_AREAS1 >> (s - 32)) & 1) &&
         MOD_JP_DUB_ON();
    if (!on) {
        g_JpbAsked = -1; // (another area: read again on the way back)
    }
    ok = MOD_JPB_HEAD->magic == MOD_JPB_MAGIC && MOD_JPB_HEAD->stage == s;
    // read while the area loads (its last file in: DRA's Play_WaitStagePrg
    // waits for ours too, so the area's music starts after it; read in play,
    // it ended a playing track: 2026-12-14); in play only for the
    // first area of a save load, whose music starts after the read
    if (on && !ok && g_JpbAsked != s &&
        (g_GameStep == Play_Default || g_GameStep == Play_WaitStagePrg) &&
        g_CdStep == CdStep_None && !g_IsUsingCd) {
        g_JpbAsked = s;
        MOD_JPB_HEAD->magic = 0;
        ModCdBorrow(JPB_SECTOR + s * MOD_JPB_SECTORS, MOD_JPB_SIZE);
        return;
    }
    for (e = &g_Entities[STAGE_ENTITY_START];
         e < &g_Entities[TOTAL_ENTITY_COUNT]; e++) {
        if ((u32)e->pfnUpdate - MOD_JPB_ADDR < MOD_JPB_SIZE
                ? !ok
                : on && e->entityId == 9) {
            // the file's popup with its code gone, or the area's own: its
            // primitives freed; ended, or held / started under the file's
            if (e->flags & FLAG_HAS_PRIMS) {
                g_api.FreePrimitives(e->primIndex);
            }
            e->flags = 0;
            e->step = 0;
            e->pfnUpdate = !on ? NULL : ok ? MOD_JPB_HEAD->entity : JpbWait;
            if (!on) {
                e->entityId = 0;
            }
        }
    }
}
