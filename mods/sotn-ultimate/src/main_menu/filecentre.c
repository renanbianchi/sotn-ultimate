// SPDX-License-Identifier: AGPL-3.0-or-later
// Links into: the resident module (mods/sotn-ultimate/tools/build_resident.sh),
// called from input/pad.c ModPadRead in every game state.
//
// SOTN Ultimate: the memory card screens (SEL, g_GameState Game_MainMenu:
// File Select, Copy, Erase, Name Change's file list, loading a save, the
// card questions) centred like the Player Select and Sound
// (2026-12-07, preview approved). Retail draws them centred on x ~192 of the
// 384 px buffer, ~9 px right of the picture's centre, with positions spread
// over many SEL functions, and SEL is full (its overlay ends at 0x801E0000).
// So while one is up, both buffers' drawing offset moves 9 px left (cards,
// boxes, texts, tips, tile layers) and the menu background's three strips
// (SEL InitMainMenuBackgroundAndFadeMask: GT4, tpage 0x89-0x8B, clut 0x210)
// 9 px right, so the gargoyle stays put.
//
// Timing: DRA's loop runs SEL's Update, builds the frame's packets, then
// ReadPads (this) and only then sets the drawing environment and draws. So
// the decision is made for the frame already built, from what it shows: a
// card screen step with SEL's main-menu decoration ("Select your destiny")
// hidden. SEL swaps screens on different frames per path (into File Select
// one frame after the step changes, back to the menu in the same one: the
// step alone made the menu jump 9 px for a frame; user video 2026-12-07).
// When the shift changes, the background quads already built for this
// frame (their polyGT4 packets) are moved by hand to match.
#include <game.h>

#define FILE_DX 9
#define BG_TPAGE 0x89
#define BG_CLUT 0x210
// "Select your destiny" (SEL InitMainMenuUI GFX_UNK_0)
#define DESTINY_TPAGE 0xD
#define DESTINY_CLUT 0x201
#define DESTINY_X 0xD8

static s32 g_FileDx = 0; // the strips' shift, as built in this frame
static s32 g_FileOfs = 0;
static Primitive* g_FileBg = NULL;
static Primitive* g_FileDestiny = NULL;
// ReadPads calls ModPadRead once per pad port, twice a frame: this runs at
// the first
static u32 g_FileTick = 0xFFFFFFFF;

static s32 IsBgStrip(Primitive* p, s32 i) {
    return p && p->type == PRIM_GT4 && p->tpage == BG_TPAGE + i &&
           p->clut == BG_CLUT;
}

static s32 IsDestiny(Primitive* p) {
    return p && p->type == PRIM_GT4 && p->tpage == DESTINY_TPAGE &&
           p->clut == DESTINY_CLUT && p->x0 == DESTINY_X;
}

// the card screens' engine steps (src/st/sel/sel.h): File Select 0x30-0x41,
// Copy 0x50-0x60, Erase 0x70-0x80, Name Change 0x90-0xA0 (its name entry
// 0x94-0x95 too), loading a save 0x100-0x104, the card questions
// 0x200-0x2FF, and New Game's name entry 0x10-0x11 (Upd_Eng_0x10 / 17): it
// was left as retail, so going from File Select to it the screen moved 9 px
// back
static s32 CardStep(u32 s) {
    return s - 0x10 < 2 || s - 0x30 < 0x80 || s - 0x100 < 0x200;
}

void ModFileCentre(void) {
    Primitive* p;
    s32 dx, i;

    if (g_Timer == g_FileTick) {
        return;
    }
    g_FileTick = g_Timer;
    dx = 0;
    if (g_GameState == Game_MainMenu && CardStep(g_GameEngineStep)) {
        if (!IsDestiny(g_FileDestiny)) {
            g_FileDestiny = NULL;
            for (p = g_PrimBuf; p < &g_PrimBuf[MAX_PRIM_COUNT]; p++) {
                if (IsDestiny(p)) {
                    g_FileDestiny = p;
                    break;
                }
            }
        }
        if (!g_FileDestiny || (g_FileDestiny->drawMode & DRAW_HIDE)) {
            dx = FILE_DX;
        }
    }
    if (!dx && !g_FileDx && !g_FileOfs) {
        return;
    }
    if (dx != g_FileDx && g_GameState == Game_MainMenu) {
        // this frame's background quads, built with the old shift
        POLY_GT4* q = g_CurrentBuffer->polyGT4;
        POLY_GT4* end = &g_CurrentBuffer->polyGT4[g_GpuUsage.gt4];
        for (; q < end; q++) {
            // (a built quad holds the palette's VRAM address, g_ClutIds of
            // the primitive's index: DRA RenderPrimitives)
            if (q->clut == g_ClutIds[BG_CLUT] &&
                (u32)((q->tpage & 0xF) - 9) < 3) {
                q->x0 += dx - g_FileDx;
                q->x1 += dx - g_FileDx;
                q->x2 += dx - g_FileDx;
                q->x3 += dx - g_FileDx;
            }
        }
    }
    // (set while shifted, and once on leaving: elsewhere the offset is what
    // SetDefDrawEnv gave, the clip's corner)
    g_GpuBuffers[0].draw.ofs[0] = g_GpuBuffers[0].draw.clip.x - dx;
    g_GpuBuffers[1].draw.ofs[0] = g_GpuBuffers[1].draw.clip.x - dx;
    // DRA now sets the frame's drawing environment before ReadPads (the
    // flip inside the vertical blank, src/dra/42398.c): on the frame the
    // shift changes it is set again, or the screen jumped 9 px for a frame
    // (player report 2026-12-20, loading a game)
    if (dx != g_FileDx) {
        PutDrawEnv(&g_CurrentBuffer->draw);
    }
    g_FileOfs = dx;
    if (dx && !IsBgStrip(g_FileBg, 0)) {
        g_FileBg = NULL;
        for (p = g_PrimBuf; p < &g_PrimBuf[MAX_PRIM_COUNT]; p++) {
            if (IsBgStrip(p, 0)) {
                g_FileBg = p;
                break;
            }
        }
    }
    for (p = g_FileBg, i = 0; i < 3 && IsBgStrip(p, i); i++, p = p->next) {
        p->x0 = p->x2 = i * 0x80 + dx;
        p->x1 = p->x3 = i * 0x80 + 0x80 + dx;
    }
    g_FileDx = dx;
}

// The colours' legend, beside the panel (2026-12-09, mocks approved):
// under the right card, a "Balance" heading, then a grey-ringed round dot
// of each tint and its balance in SEL's 8x8 font (the tips' glyphs: clut
// 0x196, texture page 0x1E) tinted the same, rows 12 px apart. Drawn with
// the label, once a frame (the copy screen's two panels ask twice); on
// every screen with the panel: the file list, save, copy and erase.
static const char g_LegUlt[] = _S("Ultimate");
static const char g_LegSat[] = _S("Saturn");
static const char g_LegPs1[] = _S("PS1/Classic");
static const char g_LegHead[] = _S("Balance");
static const char* const g_LegText[3] = {g_LegUlt, g_LegSat, g_LegPs1};
// (Ultimate gold, Saturn blue, PS1/Classic white; 2026-12-18)
static const u32 g_LegRgb[3] = {0x9A7830, 0x3C64C8, 0x808080};
// the squares: the glyphs' white (about 216) under each tint
static const u32 g_LegFill[3] = {0xFFCA51, 0x65A9FF, 0xD8D8D8};
static GpuBuffer* g_LegDrawn = NULL;
// (SEL's 384 px buffer, before this file's 9 px shift: under the right
// card, ending inside its edge)
#define LEG_SQ_X 258
#define LEG_TX 272
#define LEG_HEAD_Y 181 // (the card ends at ~174)
#define LEG_Y 195
#define LEG_STEP 12
// the dot (10 x 10, its ring 1 px): each row's span, ring then fill
// (x0 in the high nibble, x1 low; 0: none)
static const u8 g_LegRing[10] = {
    0x36, 0x18, 0x18, 0x09, 0x09, 0x09, 0x09, 0x18, 0x18, 0x36};
static const u8 g_LegDot[10] = {
    0, 0x36, 0x27, 0x18, 0x18, 0x18, 0x18, 0x27, 0x36, 0};

// a glyph of SEL's 8x8 font (SEL DrawGlyph8x8), tinted
static void LegSprt(OT_TYPE* ot, s32 x, s32 y, u8 ch, u32 rgb) {
    SPRT* sp = &g_CurrentBuffer->sprite[g_GpuUsage.sp++];

    SetSprt(sp);
    setXY0(sp, x, y);
    setWH(sp, 8, 8);
    setUV0(sp, (ch & 0xF) * 8, (ch & 0xF0) / 2);
    setRGB0(sp, rgb >> 16, (rgb >> 8) & 0xFF, rgb & 0xFF);
    sp->clut = g_ClutIds[0x196];
    AddPrim(ot, sp);
}

static void FileTile(OT_TYPE* ot, s32 x, s32 y, s32 w, s32 h, u32 rgb) {
    TILE* t = &g_CurrentBuffer->tiles[g_GpuUsage.tile++];

    SetTile(t);
    setXY0(t, x, y);
    setWH(t, w, h);
    setRGB0(t, rgb >> 16, (rgb >> 8) & 0xFF, rgb & 0xFF);
    AddPrim(ot, t);
}

// the text in the 8x8 font from x, tinted
static void LegText(OT_TYPE* ot, s32 x, s32 y, const char* s, u32 rgb) {
    const u8* c;

    for (c = (const u8*)s; *c != 0xFF; c++, x += 8) {
        LegSprt(ot, x, y, *c, rgb);
    }
}

// the dot, its top-left (the ring's) at x, y
static void LegDot(OT_TYPE* ot, s32 x, s32 y, u32 rgb) {
    s32 r, v;

    // (AddPrim puts each in front: the fill first, over the ring)
    for (r = 0; r < 10; r++) {
        if ((v = g_LegDot[r])) {
            FileTile(ot, x + (v >> 4), y + r, (v & 0xF) - (v >> 4) + 1, 1, rgb);
        }
    }
    for (r = 0; r < 10; r++) {
        v = g_LegRing[r];
        FileTile(
            ot, x + (v >> 4), y + r, (v & 0xF) - (v >> 4) + 1, 1, 0x808080);
    }
}

void ModFileLegend(OT_TYPE* ot) {
    s32 i, y;

    // (not on the copy screen, SEL's steps 0x50-0x5F (Upd_Eng_FileCopy..):
    // its second panel sits where the legend goes, 2026-12-18)
    if ((g_GameEngineStep & 0xF0) == 0x50 || g_LegDrawn == g_CurrentBuffer ||
        g_GpuUsage.tile + 60 > MAX_TILE_COUNT ||
        g_GpuUsage.sp + 40 > MAX_SPRT_COUNT ||
        g_GpuUsage.drawModes + 1 > MAX_DRAW_MODES) {
        return;
    }
    g_LegDrawn = g_CurrentBuffer;
    LegText(ot, LEG_SQ_X - 1, LEG_HEAD_Y, g_LegHead, 0x808080);
    for (i = 0; i < 3; i++) {
        y = LEG_Y + i * LEG_STEP;
        LegText(ot, LEG_TX, y, g_LegText[i], g_LegRgb[i]);
        LegDot(ot, LEG_SQ_X - 1, y - 1, g_LegFill[i]);
    }
    {
        DR_MODE* dr = &g_CurrentBuffer->drawModes[g_GpuUsage.drawModes++];

        SetDrawMode(dr, 0, 0, 0x1E, NULL); // (first: the glyphs' page)
        AddPrim(ot, dr);
    }
}
