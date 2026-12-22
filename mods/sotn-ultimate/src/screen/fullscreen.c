// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate resident module: Screen "Full" (no black bars), from
// paul_met's Quality Hack v1.3 (used with his permission).
//
// Code values: he changes a few dozen immediates so fades, water, weather,
// backgrounds and the Cross pillars reach the whole 240-row screen; here
// each one is set in the loaded code while Full is on (game_mod.h
// MOD_FULL_SCREEN) and put back for Classic, so the overlays' sources stay
// as they are. The table (build/us/mod/resident/fullscreen_patches.h) comes
// from mods/sotn-ultimate/tools/fullscreen_patches.txt resolved against
// this build. Called first every frame of play (resident.c ModResFrame),
// which is before the frame's stage load or entity updates: an overlay
// loaded during a frame has its values before anything in it runs. An
// instruction is only written when it holds the other value exactly (same
// opcode and registers), so another overlay's code at that address is
// never touched.
//
// Area tiles: his redrawn tiles at the top and bottom of rooms are in
// copies of the area files (BIN/FS.BIN, tools/gen_fullscreen_stages.py
// from tools/fullscreen_tiles.txt). While Full is on, DRA's stage table
// points each area at its copy (fullscreen_stages.h); cd.c's own sectors
// for BO6RIC2 and CENP are code values (fullscreen_stage_patches.h). Areas
// with new tiles drawn (tools/fullscreen_tiles_mod.txt warp) get their
// tileset's copy the same way (gfxOff). A
// sector is only switched when it holds the other one, so whatever else
// changes the table keeps its say. The next area loaded uses it.
//
// The area already loaded switches too (ModFsLive): when the setting
// changes in the pause menu, what its copy changes (BIN/FS.BIN, after the
// copies: fullscreen_diffs.h) is read into DEMO_KEY_PTR by borrowing the
// demo-key load (as credits.c), 8 KB at a time, and swapped into the area
// in RAM (a halfword only while it holds the other version: a broken wall,
// an opened cover keep theirs) and its tileset in VRAM (and g_Clut[0] for
// its palettes). User 2026-12-05: leaving the area to see the change looked
// like a bug.
#include <game.h>
#include <disk.h>

// a code value, packed in 8 bytes (12 before; 2026-12-19, resident
// space). The generated rows are FS_PATCH(address, the instruction's upper
// half (opcode, registers), its immediate retail, its immediate with Screen:
// Full, g_StageId: 0xFF any (DRA), 0xFE Richter's games (RIC)). The word
// holds the stage, the upper half's index in g_ModFsHi and the address
// (0x80000000-0x801FFFFC, >> 2). An upper half not listed below fails the
// build (FS_HI_<it> undefined): add it to both
typedef struct {
    u32 w; // stage << 24 | FS_HI_ index << 19 | (address >> 2 & 0x7FFFF)
    u16 classic;
    u16 full;
} ModFsPatch;
static const u16 g_ModFsHi[] = {
    0x3402, 0x3403, 0x3404, 0x3405, 0x3406, 0x3408, 0x340B, 0x340C,
    0x340E, 0x3411, 0x3412, 0x2446, 0x24C6, 0x2522, 0x2666};
#define FS_HI_0x3402 0
#define FS_HI_0x3403 1
#define FS_HI_0x3404 2
#define FS_HI_0x3405 3
#define FS_HI_0x3406 4
#define FS_HI_0x3408 5
#define FS_HI_0x340B 6
#define FS_HI_0x340C 7
#define FS_HI_0x340E 8
#define FS_HI_0x3411 9
#define FS_HI_0x3412 10
#define FS_HI_0x2446 11
#define FS_HI_0x24C6 12
#define FS_HI_0x2522 13
#define FS_HI_0x2666 14
#define FS_PATCH(addr, hi, classic, full, stage)                               \
    {                                                                          \
        (stage) << 24 | FS_HI_##hi << 19 | ((addr) >> 2 & 0x7FFFF), classic,   \
            full                                                               \
    }

static const ModFsPatch g_ModFsPatches[] = {
#include "fullscreen_patches.h"
#include "fullscreen_stage_patches.h"
};

typedef struct {
    u16 classic; // the area file's sector
    u16 full;    // its copy's, in BIN/FS.BIN
    u8 stage;    // g_StageId (0xFF ends the table)
    u8 gfx;      // 1: its tileset (F_xx.BIN, new tiles drawn in), not code
} ModFsStage;

static const ModFsStage g_ModFsStages[] = {
#include "fullscreen_stages.h"
    {0, 0, 0xFF, 0},
};

// covers the game opens (tools/fullscreen_tiles_mod.txt uncover): while the
// foreground cell holds a tile (the prologue's secret stairs wrote theirs),
// the background cells have the area's own tiles again, else the cover
typedef struct {
    u16* bg;  // the first background cell
    u16* fg;  // the foreground cell that tells
    u8 stage; // g_StageId (0xFF ends the table)
    u8 rows;
    u8 cols;
    u8 when0; // 1: open while the cell is empty (IFZERO), 0: while it isn't
    u16 w;    // the layer's width in tiles
    u16 orig[16];
    u16 cover[16];
} ModFsUncover;

static const ModFsUncover g_ModFsUncovers[] = {
#include "fullscreen_uncover.h"
    {NULL, NULL, 0xFF},
};

// sprites hidden until the same kind of trigger (tools/fullscreen_tiles_mod.txt
// hide): the entities run by pfn draw nothing (animCurFrame 0, theirs kept
// here by entity slot) while Full is on and the cell says closed
typedef struct {
    void* pfn;
    u16* fg;
    u8 stage;
    u8 when0;
} ModFsHide;

static const ModFsHide g_ModFsHides[] = {
#include "fullscreen_hide.h"
    {NULL, NULL, 0xFF},
};

// the switch in place: an area's records in BIN/FS.BIN
// (gen_fullscreen_stages.py)
typedef struct {
    u16 sector; // the first
    u8 stage;   // g_StageId (0xFF ends the table)
    u8 count;   // sectors
} ModFsDiff;

static const ModFsDiff g_ModFsDiffs[] = {
#include "fullscreen_diffs.h"
    {0, 0xFF, 0},
};

extern struct {
    s32 loc; // its sector
    s32 cb;
    s32 size;      // bytes
} g_LbaBinDemokey; // src/dra/cd.c (the load borrowed)

// (.data, no BSS: the first member is never 0)
static struct {
    u8 stage;   // the area in RAM
    s8 full;    // the version it holds (-1: not known yet)
    u8 reading; // a chunk being read
    u8 next;    // the next chunk (4 sectors)
    u8 want;    // the version going in
    u8 reqStage;
    s32 demoLoc; // the demo-key file's own sector
} g_ModFsLive = {0xFF, -1, 0, 0, 0, 0xFF, 0};

#define MOD_FS_BUF ((u8*)DEMO_KEY_PTR)
#define MOD_FS_CHUNK 4

int LoadImage(RECT* rect, u_long* p);
int DrawSync(int mode);

static const ModFsDiff* ModFsDiffOf(u8 stage) {
    const ModFsDiff* d;

    for (d = g_ModFsDiffs; d->stage != 0xFF; d++) {
        if (d->stage == stage) {
            return d;
        }
    }
    return NULL;
}

// one chunk's records: {where, n, 0, n Classic halfwords, n Full ones}
static void ModFsApply(s32 sectors, s32 toFull) {
    u8* p;
    u32 where;
    u16* c;
    u16* f;
    u16* dst;
    u16* src;
    RECT r;
    s32 k, i, n, vram = 0;

    for (k = 0; k < sectors; k++) {
        p = MOD_FS_BUF + k * 0x800;
        while ((where = *(u32*)p) != 0) {
            n = *(u16*)(p + 4);
            c = (u16*)(p + 8);
            f = c + n;
            if (where >> 28 == 1) {
                src = toFull ? f : c;
                r.x = where & 0x3FF;
                r.y = (where >> 10) & 0x1FF;
                r.w = n;
                r.h = 1;
                LoadImage(&r, (u_long*)src);
                vram = 1;
                if (where & (1 << 27)) {
                    dst = &g_Clut[0][(r.y - 0xF0) * 0x100 + (r.x - 0x200)];
                    for (i = 0; i < n; i++) {
                        dst[i] = src[i];
                    }
                }
            } else {
                dst = (u16*)where;
                for (i = 0; i < n; i++) {
                    if (dst[i] == (toFull ? c[i] : f[i])) {
                        dst[i] = toFull ? f[i] : c[i];
                    }
                }
            }
            p += 8 + n * 4;
        }
    }
    if (vram) {
        DrawSync(0); // (the buffer is read again before the next chunk)
    }
}

static void ModFsLive(u32 full) {
    const ModFsDiff* d;
    s32 n;

    if (g_ModFsLive.reading) {
        if (g_CdStep != CdStep_None) {
            return; // (still reading)
        }
        g_LbaBinDemokey.loc = g_ModFsLive.demoLoc;
        g_LbaBinDemokey.size = 0x2000;
        g_ModFsLive.reading = 0;
        d = ModFsDiffOf(g_ModFsLive.reqStage);
        if (d == NULL || g_StageId != g_ModFsLive.reqStage ||
            *(u32*)MOD_FS_BUF == 0xFFFFFFFF ||
            (g_GameState != Game_MainMenu &&
             !(g_GameState == Game_Play && g_GameStep == Play_Default))) {
            return; // (another area now, or the read failed: asked again)
        }
        n = d->count - g_ModFsLive.next * MOD_FS_CHUNK;
        ModFsApply(n < MOD_FS_CHUNK ? n : MOD_FS_CHUNK, g_ModFsLive.want);
        if (++g_ModFsLive.next * MOD_FS_CHUNK >= d->count) {
            g_ModFsLive.full = g_ModFsLive.want;
            g_ModFsLive.next = 0;
        }
        return;
    }
    // an area loads only outside play and the pause menu: it holds the
    // version the stage table pointed at then
    // (never in a demo: its input recording is in DEMO_KEY_PTR too,
    // 2026-12-16)
    if ((g_GameState != Game_MainMenu &&
         !(g_GameState == Game_Play && g_GameStep == Play_Default)) ||
        g_ModFsLive.stage != g_StageId || g_DemoMode != Demo_None) {
        g_ModFsLive.stage = g_StageId;
        g_ModFsLive.full = full;
        g_ModFsLive.next = 0;
        return;
    }
    if (g_ModFsLive.next == 0) {
        if (g_ModFsLive.full == (s8)full) {
            return;
        }
        g_ModFsLive.want = full;
    }
    d = ModFsDiffOf(g_StageId);
    if (d == NULL) {
        g_ModFsLive.full = full;
        return;
    }
    if (g_CdStep != CdStep_None || g_IsUsingCd) {
        return; // (the menu's own loads first)
    }
    n = d->count - g_ModFsLive.next * MOD_FS_CHUNK;
    *(u32*)MOD_FS_BUF = 0xFFFFFFFF;
    g_ModFsLive.demoLoc = g_LbaBinDemokey.loc;
    g_LbaBinDemokey.loc = d->sector + g_ModFsLive.next * MOD_FS_CHUNK;
    g_LbaBinDemokey.size = (n < MOD_FS_CHUNK ? n : MOD_FS_CHUNK) * 0x800;
    g_LoadOvlIdx = 0; // (not the pause menu's: DEMO_KEY_PTR)
    g_LoadFile = CdFile_DemoKey;
    g_CdStep = CdStep_LoadInit;
    g_ModFsLive.reqStage = g_StageId;
    g_ModFsLive.reading = 1;
}

#define MOD_FS_ENTITIES TOTAL_ENTITY_COUNT
// (.data, no BSS: slot 0 is the player, never one of these entities)
static s16 g_ModFsFrames[MOD_FS_ENTITIES] = {1};

static void ModFsHideSprites(u32 full) {
    const ModFsHide* h;
    Entity* e;
    s32 i, open;

    for (h = g_ModFsHides; h->stage != 0xFF; h++) {
        if (h->stage != g_StageId) {
            continue;
        }
        // (when0 bit 1: a castle flag, a byte: IFFLAG)
        open = h->when0 & 2 ? *(u8*)h->fg : *h->fg;
        open = !full || ((h->when0 & 1) ? open == 0 : open != 0);
        for (i = 0, e = g_Entities; i < MOD_FS_ENTITIES; i++, e++) {
            if (e->pfnUpdate != h->pfn) {
                continue;
            }
            if (!open) {
                if (e->animCurFrame) {
                    g_ModFsFrames[i] = e->animCurFrame;
                    e->animCurFrame = 0;
                }
            } else if (g_ModFsFrames[i]) {
                if (!e->animCurFrame) {
                    e->animCurFrame = g_ModFsFrames[i];
                }
                g_ModFsFrames[i] = 0;
            }
        }
    }
}

void FlushCache(void);

static s32 g_ModFsSet = -1;   // the setting the stage table was last set for
static s32 g_ModFsState = -1; // and the game state then

void ModFullScreen(void) {
    const ModFsPatch* p;
    const ModFsStage* s;
    u32* w;
    s32 i;
    // the setting: Full only once chosen (the default is Classic,
    // resident.c ModScreenDefault; an area can load before play starts, a
    // save's load, a new game, so an unchosen Full bit of an older save is
    // not trusted)
    u32 full = (MOD_ULT_FLAGS3 & (MOD_ULT_SCREEN_SET | MOD_ULT_FULL_SCREEN)) ==
               (MOD_ULT_SCREEN_SET | MOD_ULT_FULL_SCREEN);
    s32 dirty = 0;

    for (p = g_ModFsPatches; p < &g_ModFsPatches[LEN(g_ModFsPatches)]; p++) {
        u32 stage = p->w >> 24;
        u32 hi = g_ModFsHi[p->w >> 19 & 0x1F] << 16;

        if (stage == 0xFE ? g_PlayableCharacter != PLAYER_RICHTER
                          : stage != 0xFF && stage != g_StageId) {
            continue;
        }
        w = (u32*)(0x80000000 | (p->w & 0x7FFFF) << 2);
        if (*w == (hi | (full ? p->classic : p->full))) {
            *w = hi | (full ? p->full : p->classic);
            dirty = 1;
        }
    }
    if (dirty) {
        FlushCache(); // (the instruction cache may hold the old ones)
    }
    // (in play only: while an area loads, its RAM holds another's data)
    if (g_GameState == Game_Play && g_GameStep == Play_Default) {
        ModFsHideSprites(full);
    }
    if (full && g_GameState == Game_Play && g_GameStep == Play_Default) {
        const ModFsUncover* c;
        const u16* src;
        u16* p;
        s32 i, j;

        for (c = g_ModFsUncovers; c->stage != 0xFF; c++) {
            if (c->stage != g_StageId) {
                continue;
            }
            // (when0 bit 1: a castle flag, a byte: IFFLAG)
            i = c->when0 & 2 ? *(u8*)c->fg : *c->fg;
            src = ((c->when0 & 1) ? i == 0 : i != 0) ? c->orig : c->cover;
            for (i = 0; i < c->rows; i++) {
                p = c->bg + i * c->w;
                for (j = 0; j < c->cols; j++, p++) {
                    if (*p != src[i * c->cols + j]) {
                        *p = src[i * c->cols + j];
                    }
                }
            }
        }
    }
    // (every stage id whose DRA table entry loads the file: the area's
    // aliases, the demos' and load stages' ids, have one entry between them.
    // Only when the setting or the game state changes: the whole sweep each
    // frame dropped the game to 30 fps)
    if (full != g_ModFsSet || g_GameState != g_ModFsState) {
        g_ModFsSet = full;
        g_ModFsState = g_GameState;
        for (s = g_ModFsStages; s->stage != 0xFF; s++) {
            for (i = 0; i < 0x60; i++) {
                w = s->gfx ? &MOD_STAGE_GFX(i) : &MOD_STAGE_OVL(i);
                if (*w == (full ? s->classic : s->full)) {
                    *w = full ? s->full : s->classic;
                }
            }
        }
    }
    ModFsLive(full);
}
