// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate resident module (resident.c): Alucard's minimap (Ultimate
// balance, Extra settings' Minimap row: game_mod.h MOD_ULT_MAP). A 9 x 6
// cell window of the SELECT map around the player's cell, drawn from the
// map's own picture: the castle map DRA keeps up to date in VRAM at
// 0x340, 0x100 (4 px per cell; src/dra/5087C.c func_800F1B08 paints each
// cell as it is seen), with the map screen's texture page and palette
// (src/dra/624DC.c InitFade: tpage 0x1D, clut 0x1C0, an index into
// g_ClutIds as for every Primitive), so it looks as the map does. The window
// stops at the map's edges (the dot moves instead). The Inverted Castle's cells
// are stored turned round in that picture (the map screen draws it rotated):
// the window samples it the same way. Drawn in play only (not on the SELECT
// map, in the pause menu, in the prologue, or where the map is not revealed),
// into this frame's buffers at the HUD's priority (5F60C.c: 0x1EE-0x1F0), under
// the fades (0x1FD).
#include <game.h>

extern bool g_canRevealMap; // src/dra/5087C.c

#define MAP_W 9 // cells
#define MAP_H 6
#define PAD 2 // the frame's lines (the map starts inside the third)
#define PIC_W (MAP_W * 4 + 1) // the cells and their last wall
#define PIC_H (MAP_H * 4 + 1)
#define BOX_W (PIC_W + PAD * 2 + 2) // 43
#define BOX_H (PIC_H + PAD * 2 + 2) // 31
// the HUD's (0xBF put it under the save rooms' foreground pillars,
// 2026-12-11): the area name banner goes over it instead (src/st/
// e_stage_name_us.h SN_PRI)
#define MINIMAP_OT 0x1F0
#define MAP_TPAGE 0x1D
#define MAP_CLUT 0x1C0 // (g_ClutIds' index)

// top left corner per place (MOD_ULT_MAP_PLACE: top right, bottom left,
// bottom right). Play draws lines 20-226 only (src/dra/42398.c
// func_800E34DC: clip y 0x14, h 0xCF; the bars above and below are black);
// the bottom ones end on line 224, with the enemy name bar (203-226)
#define PLACE_TOP_RIGHT 0
#define PLACE_BOTTOM_LEFT 1
#define PLACE_BOTTOM_RIGHT 2
#define BOX_BOTTOM_Y (225 - BOX_H)
static const s16 g_MinimapAt[3][2] = {
    {256 - BOX_W - 8, 24},
    {8, BOX_BOTTOM_Y},
    {256 - BOX_W - 8, BOX_BOTTOM_Y},
};

// the border colour sets (MOD_ULT_MAP_COLOR; the Minimap popup's Border
// row names them by their fill): the frame's three lines, outside in, then
// the fill's top colour (to black at the bottom, half-blended). The first is
// the enemy name bar's (src/st/popup.h); the others use the HUD's gold, the
// menus' silver and blue, and the castle's stone, crimson and purple
static const u8 g_MinimapColors[MOD_ULT_MAP_COLORS][4][3] = {
    {{82, 82, 41}, {156, 156, 123}, {8, 16, 41}, {0, 95, 0}},    // Natural
    {{66, 66, 90}, {189, 189, 214}, {8, 8, 49}, {16, 40, 160}},  // Blue
    {{99, 74, 24}, {222, 189, 107}, {41, 8, 8}, {128, 8, 24}},   // Crimson
    {{99, 74, 24}, {222, 189, 107}, {8, 16, 41}, {8, 32, 112}},  // Navy
    {{66, 66, 74}, {165, 165, 173}, {16, 8, 32}, {72, 24, 112}}, // Purple
    {{90, 58, 33}, {189, 140, 82}, {8, 24, 24}, {8, 80, 72}},    // Teal
    {{82, 82, 41}, {156, 156, 123}, {8, 16, 41}, {0, 95, 0}},    // Green
};
// a character frame's tint per Color (the GPU's texture shading: colour x
// tint / 128): Natural leaves it as drawn
static const u8 g_MinimapTints[MOD_ULT_MAP_COLORS][3] = {
    {128, 128, 128}, {100, 120, 200}, {200, 84, 84}, {100, 110, 170},
    {160, 100, 190}, {84, 160, 160},  {96, 168, 96}};

// The stage's corner text (src/st/popup.h BottomCornerText: the enemy
// name, right-aligned, ends at x 250; the item / relic names, left-aligned,
// start at x 1; both on lines 203-226) sits where a bottom minimap is: it
// moves beside it, once per new text (its primitives keep their place
// until the timer frees them; a new text starts the timer again at 0x130)
#define CORNER_SHIFT (BOX_W + 6)

// the Minimap popup's Frame (MOD_ULT_MAP_LINES clear): the character's own
// frame, its HUD's art and palette, centred on the box (2 px wider each way
// at most), in an empty part of the VRAM its game's F_GAME / F_GAME2 loads
// (tools/gen_minimap_frames.py; texture page 0x18)
typedef struct {
    u8 u, v, w, h;
    u8 ox, oy; // its top left corner, px left of / above the box
    u8 tpage;
    u8 pad;
    u16 clut; // (g_ClutIds' index: the one its HUD draws with)
} MinimapFrame;
static const MinimapFrame g_MinimapFrames[4] = {
    {160, 128, 43, 31, 0, 0, 0x18, 0, 0x100}, // Alucard: Gold
    {80, 192, 47, 35, 2, 2, 0x18, 0, 0x101},  // Richter: Bronze
    // the Saturn Maria: Vine (her HUD's 0x108; the author's, its vines 4 px
    // further out on the right)
    {176, 168, 51, 35, 2, 2, 0x18, 0, 0x108},
    // the PSP Maria: Silver (the author's corner curls)
    {128, 192, 50, 36, 4, 3, 0x1F, 0, 0x101},
};
#define FRAME_TPAGE 0x18

// the header's: the character menu's Frame row names (charmenu.c MapName;
// Alucard's System screen has its own table, sysopt.c)
static const char* const g_MinimapColorName[MOD_ULT_MAP_COLORS] = {
    _S("Natural"), _S("Blue"), _S("Crimson"), _S("Navy"),
    _S("Purple"),  _S("Teal"), _S("Green")};
const char* ModResFrameName(s32 row, s32 v) {
    if (row == 3) {
        return g_MinimapColorName[v];
    }
    return v                                       ? _S("Lines")
           : g_PlayableCharacter == PLAYER_ALUCARD ? _S("Gold")
           : g_PlayableCharacter != PLAYER_MARIA   ? _S("Bronze")
           : MOD_MARIA_PSP()                       ? _S("Silver")
                                                   : _S("Vine");
}
static s32 g_CornerTimer = 0;

static void MinimapCornerText(s32 place, s32 grow) {
    Primitive* prim;
    s32 timer = g_unkGraphicsStruct.BottomCornerTextTimer;
    s32 dx;

    if (timer > g_CornerTimer &&
        g_unkGraphicsStruct.BottomCornerTextPrims >= 0) {
        prim = &g_PrimBuf[g_unkGraphicsStruct.BottomCornerTextPrims];
        // its first primitive is the box; left-aligned text starts at x 7
        dx = 0;
        if (prim->x0 == 7) {
            if (place == PLACE_BOTTOM_LEFT) {
                dx = CORNER_SHIFT + grow;
            }
        } else if (place == PLACE_BOTTOM_RIGHT) {
            dx = -CORNER_SHIFT - grow;
        }
        for (; dx && prim; prim = prim->next) {
            prim->x0 += dx;
            if (prim->type == PRIM_G4 || prim->type == PRIM_GT4) {
                prim->x1 += dx;
                prim->x2 += dx;
                prim->x3 += dx;
            }
        }
    }
    g_CornerTimer = timer;
}

static TILE* MinimapTile(
    OT_TYPE* ot, s32 x, s32 y, s32 w, s32 h, s32 r, s32 g, s32 b) {
    TILE* tile = &g_CurrentBuffer->tiles[g_GpuUsage.tile++];

    setTile(tile);
    setXY0(tile, x, y);
    setWH(tile, w, h);
    setRGB0(tile, r, g, b);
    AddPrim(ot, tile);
    return tile;
}

static s32 MinimapClamp(s32 v, s32 lo, s32 hi) {
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

void ModMinimap(void) {
    OT_TYPE* ot;
    const u8(*colors)[3];
    POLY_GT4* poly;
    POLY_G4* fill;
    DR_MODE* drMode;
    s32 i;
    s32 place, cx, cy, wx, wy, x, y, u0, v0, u1, v1;
    const MinimapFrame* fr = NULL;
    s32 grow = 0;

    if (!MOD_MINIMAP_GAME()) {
        return;
    }
    if (!MOD_ULT_MAP_ON()) {
        return;
    }
    place = MOD_ULT_MAP_PLACE();
    if (place > PLACE_BOTTOM_RIGHT) {
        // (3: bottom right as saved while bottom left was the default)
        place = PLACE_BOTTOM_RIGHT;
    }
    colors = g_MinimapColors[MOD_ULT_MAP_COLOR() < MOD_ULT_MAP_COLORS
                                 ? MOD_ULT_MAP_COLOR()
                                 : 0];
    // (also through a spell's freeze, Engine_5: it vanished whenever Alucard
    // cast one; not through the castle teleport's white screen, where it
    // showed over the white: Alucard's teleport step, every substep (0 is
    // the Library Card's warp, src/dra/6E42C.c: it flickered through its
    // white screen, player report 2026-12-11), Richter's and the Marias'
    // init step (src/ric ric.h PL_S_INIT, 32); player report, v1.6 beta)
    // (not in a demo either: the Librarian's tactics, the title's attract
    // mode; player report)
    if (g_GameStep != Play_Default ||
        (g_GameEngineStep != Engine_Normal && g_GameEngineStep != Engine_5) ||
        !g_canRevealMap || g_StageId == STAGE_ST0 || g_DemoMode != Demo_None ||
        // (nor while the Librarian's menus are up: the subtitles take the
        // bottom then, src/subtitles/subtitles.c; 2026-12-10)
        MOD_LIB_SHOP_ON()) {
        return;
    }
    if (PLAYER.step ==
        (g_PlayableCharacter == PLAYER_ALUCARD ? Player_Teleport : 32)) {
        return;
    }
    if (!(MOD_ULT_FLAGS & MOD_ULT_MAP_LINES)) {
        fr = &g_MinimapFrames[g_PlayableCharacter == PLAYER_ALUCARD ? 0
                              : g_PlayableCharacter != PLAYER_MARIA ? 1
                              : MOD_MARIA_PSP()                     ? 3
                                                                    : 2];
        grow = fr->w - BOX_W - fr->ox; // (its widest side: the text's room)
    }
    // (the corner text moves aside only while the minimap is drawn: not in
    // the prologue nor where the map is hidden; 2026-12-02)
    if (place == PLACE_BOTTOM_LEFT || place == PLACE_BOTTOM_RIGHT) {
        MinimapCornerText(place, grow);
    }
    if (g_GpuUsage.tile + 19 > MAX_TILE_COUNT ||
        g_GpuUsage.gt4 + 3 > MAX_POLY_GT4_COUNT ||
        g_GpuUsage.g4 >= MAX_POLY_G4_COUNT ||
        g_GpuUsage.drawModes >= MAX_DRAW_MODES) {
        return;
    }
    // the player's cell, as the SELECT map's cursor finds it (5087C.c
    // DrawMapCursor), and the window around it, kept inside the map (one
    // cell in from its edges: the picture is 256 px, the window's last wall
    // is one more)
    cx = g_Tilemap.left + (g_PlayerX >> 8);
    cy = g_Tilemap.top + (g_PlayerY >> 8);
    wx = MinimapClamp(cx - MAP_W / 2, 1, 63 - MAP_W);
    wy = MinimapClamp(cy - MAP_H / 2, 1, 63 - MAP_H);
    x = g_MinimapAt[place][0];
    y = g_MinimapAt[place][1];
    if (place != PLACE_TOP_RIGHT && fr) {
        y -= fr->h - BOX_H - fr->oy; // (a bigger frame stays above line 226)
    }
    ot = &g_CurrentBuffer->ot[MINIMAP_OT];

    // added last to first (a primitive added to an OT entry is drawn before
    // the ones added there earlier): the dot, the map, the frame, the
    // fill, its blend mode
    // the player's cell, blinking, on the middle of its inside (3 x 3
    // between the walls). MOD_ULT_MAP_DOT: one white pixel, or the SELECT
    // map cursor at its smallest (5087C.c DrawMapCursor: its round glow,
    // texture page 0x1A, g_ClutIds[0x170], half-blended, brightness 0xF0,
    // 3 x 3 on the cell's inside)
    if (g_Timer & 0x10) {
        i = x + 1 + PAD + (cx - wx) * 4 + 2; // (the middle pixel)
        cy = y + 1 + PAD + (cy - wy) * 4 + 2;
        if (MOD_ULT_MAP_DOT() == 0) {
            MinimapTile(ot, i, cy, 1, 1, 0xFF, 0xFF, 0xFF);
        } else {
            poly = &g_CurrentBuffer->polyGT4[g_GpuUsage.gt4++];
            setPolyGT4(poly);
            setSemiTrans(poly, true);
            setShadeTex(poly, false);
            setXY4(poly, i - 1, cy - 1, i + 2, cy - 1, i - 1, cy + 2, i + 2,
                   cy + 2);
            setUV4(poly, 0, 0, 32, 0, 0, 32, 32, 32);
            setRGB0(poly, 0xF0, 0xF0, 0xF0);
            setRGB1(poly, 0xF0, 0xF0, 0xF0);
            setRGB2(poly, 0xF0, 0xF0, 0xF0);
            setRGB3(poly, 0xF0, 0xF0, 0xF0);
            poly->tpage = 0x1A;
            poly->clut = g_ClutIds[0x170];
            AddPrim(ot, poly);
        }
    }

    // the character's frame, over the map (its corners reach in) and under
    // the dot
    if (fr) {
        poly = &g_CurrentBuffer->polyGT4[g_GpuUsage.gt4++];
        setPolyGT4(poly);
        setShadeTex(poly, true);
        u0 = x - fr->ox;
        v0 = y - fr->oy;
        setXY4(poly, u0, v0, u0 + fr->w, v0, u0, v0 + fr->h, u0 + fr->w,
               v0 + fr->h);
        setUV4(poly, fr->u, fr->v, fr->u + fr->w, fr->v, fr->u, fr->v + fr->h,
               fr->u + fr->w, fr->v + fr->h);
        poly->tpage = fr->tpage;
        poly->clut = g_ClutIds[fr->clut];
        i = MOD_ULT_MAP_COLOR() < MOD_ULT_MAP_COLORS ? MOD_ULT_MAP_COLOR() : 0;
        setShadeTex(poly, false);
        setRGB0(poly, g_MinimapTints[i][0], g_MinimapTints[i][1],
                g_MinimapTints[i][2]);
        setRGB1(poly, g_MinimapTints[i][0], g_MinimapTints[i][1],
                g_MinimapTints[i][2]);
        setRGB2(poly, g_MinimapTints[i][0], g_MinimapTints[i][1],
                g_MinimapTints[i][2]);
        setRGB3(poly, g_MinimapTints[i][0], g_MinimapTints[i][1],
                g_MinimapTints[i][2]);
        AddPrim(ot, poly);
    }

    poly = &g_CurrentBuffer->polyGT4[g_GpuUsage.gt4++];
    setPolyGT4(poly);
    setShadeTex(poly, true);
    if (!(g_StageId & STAGE_INVERTEDCASTLE_FLAG)) {
        u0 = wx * 4;
        v0 = wy * 4;
        u1 = u0 + PIC_W;
        v1 = v0 + PIC_H;
    } else {
        // cell c is stored at 63 - c, turned round: read right to left and
        // bottom to top
        u0 = (64 - wx) * 4;
        v0 = (64 - wy) * 4;
        u1 = u0 - PIC_W;
        v1 = v0 - PIC_H;
    }
    setXY4(poly, x + 1 + PAD, y + 1 + PAD, x + 1 + PAD + PIC_W, y + 1 + PAD,
           x + 1 + PAD, y + 1 + PAD + PIC_H, x + 1 + PAD + PIC_W,
           y + 1 + PAD + PIC_H);
    setUV4(poly, u0, v0, u1, v0, u0, v1, u1, v1);
    poly->tpage = MAP_TPAGE;
    poly->clut = g_ClutIds[MAP_CLUT];
    AddPrim(ot, poly);

    // the frame: three lines, outside in (the chosen colour set; Lines)
    for (i = 0; !fr && i < 3; i++) {
        MinimapTile(ot, x + i, y + i, BOX_W - i * 2, 1, colors[i][0],
                    colors[i][1], colors[i][2]);
        MinimapTile(ot, x + i, y + BOX_H - 1 - i, BOX_W - i * 2, 1,
                    colors[i][0], colors[i][1], colors[i][2]);
        MinimapTile(ot, x + i, y + i + 1, 1, BOX_H - 2 - i * 2, colors[i][0],
                    colors[i][1], colors[i][2]);
        MinimapTile(ot, x + BOX_W - 1 - i, y + i + 1, 1, BOX_H - 2 - i * 2,
                    colors[i][0], colors[i][1], colors[i][2]);
    }

    // the fill: the set's colour at the top to black, half-blended with
    // the scene (blend mode 0), as the enemy name bar's
    fill = &g_CurrentBuffer->polyG4[g_GpuUsage.g4++];
    setPolyG4(fill);
    setSemiTrans(fill, true);
    // (a character's frame: up to its inside edge, 2 px in)
    i = fr ? 2 : 3;
    setXY4(fill, x + i, y + i, x + BOX_W - i, y + i, x + i, y + BOX_H - i,
           x + BOX_W - i, y + BOX_H - i);
    setRGB0(fill, colors[3][0], colors[3][1], colors[3][2]);
    setRGB1(fill, colors[3][0], colors[3][1], colors[3][2]);
    setRGB2(fill, 0, 0, 0);
    setRGB3(fill, 0, 0, 0);
    AddPrim(ot, fill);
    drMode = &g_CurrentBuffer->drawModes[g_GpuUsage.drawModes++];
    SetDrawMode(drMode, 0, 0, MAP_TPAGE, NULL);
    AddPrim(ot, drMode);
}

// The map screen's completion on Ultimate: the rooms
// x 1000 / 942 as the file list's, to one decimal, at most the Saturn's
// 211.2% (MOD_MAP_PCT_MAX), in the menu font (texture page 0x1E,
// g_ClutIds[0x196]: menu.c MenuDrawChar) with a shadow. Bottom right: the
// picture is drawn 1:1 (624DC.c SetMapOpacity: y + 1), there the castle has
// no rooms; the inverted castle's is turned round (x 255 - u, y 240 - v),
// so the same spot shows its picture's u 5-53 v 24-32, the castle's
// empty top left (both checked on a 137% map)
#define PCT_X 250 // its right edge
#define PCT_Y 208
static void MapPctGlyph(OT_TYPE* ot, s32 ch, s32 x, s32 y, s32 c) {
    POLY_GT4* poly = &g_CurrentBuffer->polyGT4[g_GpuUsage.gt4++];
    s32 u = (ch & 0xF) * 8;
    s32 v = (ch >> 4) * 8;

    setPolyGT4(poly);
    setShadeTex(poly, false);
    setRGB0(poly, c, c, c);
    setRGB1(poly, c, c, c);
    setRGB2(poly, c, c, c);
    setRGB3(poly, c, c, c);
    setXY4(poly, x, y, x + 8, y, x, y + 8, x + 8, y + 8);
    setUV4(poly, u, v, u + 8, v, u, v + 8, u + 8, v + 8);
    poly->tpage = 0x1E;
    poly->clut = g_ClutIds[0x196];
    AddPrim(ot, poly);
}

// the map's picture is painted when a game starts or the castle changes
// (DRA's func_800F2120): a balance switch in the menus repaints it, so the
// room colours (ModResMapCell) come and go with Ultimate and their Room
// colors option (g_MapColored: the picture's state, the first game's
// painted again once)
void func_800F2120(void);
static s8 g_MapColored = -1;

// The Shaft room's cell (inverted (31,32), the Reverse Center): the only
// map cell a finished game never has. The game marks the cell under the
// player, and the fights there come after the last save, so a cleared
// file came back one short of every cell (1995 of 1996, the author's
// 100% save, 2026-12-11). A cleared game (SAVE_FLAG_CLEAR: 3 on a file
// cleared again in a replay) that freed Richter (SHAFT_ORB_DEFEATED: the
// good ending's way, not Richter's) gets it, every balance; its picture
// is painted with the inverted castle's (func_800F2120 repaints the castle
// changing).
#define SHAFT_X 31
#define SHAFT_Y 32
void func_800F1B08(s32 x, s32 y, s32 arg2);
void ModMapShaftCell(void) {
    u8* c = &g_CastleMap[(SHAFT_X >> 2) + SHAFT_Y * 16 +
                         2 * 4 * WIDTH_OF_MAP_ROW_IN_BYTES];
    u8 bit = 1 << ((3 - (SHAFT_X & 3)) * 2);

    if (g_GameState != Game_Play || !(g_GameClearFlag & SAVE_FLAG_CLEAR) ||
        !g_CastleFlags[SHAFT_ORB_DEFEATED] || (*c & bit)) {
        return;
    }
    *c |= bit;
    g_RoomCount++;
    if (g_StageId & STAGE_INVERTEDCASTLE_FLAG) {
        func_800F1B08(SHAFT_X, SHAFT_Y, 0);
    }
}

void ModMapPercent(void) {
    char s[8];
    OT_TYPE* ot;
    u32 v;
    s32 i, n, x;

    n = MOD_MINIMAP_GAME() != 0;
    i = n && !(MOD_ULT_FLAGS3 & MOD_ULT_ROOM_COLORS_OFF);
    if (i != g_MapColored && g_GameStep == Play_Default &&
        g_GameEngineStep == Engine_Normal && g_StageId != STAGE_ST0) {
        g_MapColored = i;
        func_800F2120();
    }
    if (!n || g_GameStep != Play_Default || g_GameEngineStep != Engine_Map ||
        !g_canRevealMap) {
        return;
    }
    v = g_RoomCount;
    if (v > MOD_MAP_ROOMS) {
        v = MOD_MAP_ROOMS;
    }
    // the file list's own sum (ModFileTag below, then SEL's x 1000 / 942),
    // so both show the same tenth (211.0% here against 211.1% there for
    // 1995 cells, 2026-12-11); 211.2% = every cell
    v = v * MOD_MAP_ROOMS_SAT / MOD_MAP_ROOMS * 1000 / 942;
    i = 7;
    s[i] = 0;
    s[--i] = '%';
    s[--i] = '0' + v % 10;
    s[--i] = '.';
    v /= 10;
    do {
        s[--i] = '0' + v % 10;
        v /= 10;
    } while (v);
    n = 7 - i;
    if (g_GpuUsage.gt4 + n * 2 > MAX_POLY_GT4_COUNT) {
        return;
    }
    ot = &g_CurrentBuffer->ot[OTSIZE - 1];
    x = PCT_X - n * 8;
    // (a primitive added to an OT entry is drawn before the ones added
    // there earlier: the text, then its shadow under it)
    for (n = i; s[n]; n++) {
        // (brightened: the font's own grey looked behind the map's lines)
        MapPctGlyph(ot, s[n] - 0x20, x + (n - i) * 8, PCT_Y, 0xA0);
    }
    for (n = i; s[n]; n++) {
        MapPctGlyph(ot, s[n] - 0x20, x + (n - i) * 8 + 1, PCT_Y + 1, 0);
    }
}

// SEL's file list (2026-12-02; SEL has no room, so its memcard.c /
// select.c call this). op 0, a save read (a: its SaveData): its tag into
// the summary's kind (bits 8-10: Ultimate, Alucard's PS1 balance, the PSP
// Maria / Richter's Saturn costume; bits 0-1 stay Clear / Replay), its rooms
// at most the Saturn's 211.2%. From the save's own bytes as the game reads
// them back: the flags byte saveName[11] (MOD_STATUS_FLAGS), Richter's
// costume word (D_80097C40), the Ultimate castle flag; "SAT4" and unmodded
// saves hold the retail layout, earlier mod saves the expanded one (0x14
// later). op 2 (a: SEL's text id, 6 or 0xA: the panel): the label's text
// for SEL's big font, returned (its digits must be Shift-JIS: "１"), the
// character's version or, Alucard's, Clear / Replay / his name (as the
// Saturn's list); drawn here tinted by the balance (gold Ultimate, white
// Classic / Saturn, blue PS1, deeper since 2026-12-15; the red ALL beside it
// was dropped, 2026-12-02). The label is the third row of the panel's text
// sprite (select.c GFX_UNK_16 / 20: name, place, label; texture page 6, v 0x60
// / 0xA0, its y set before): that sprite is cut to two rows, the third drawn
// here
#define TAG_ULT 0x100
#define TAG_PS1 0x200
#define TAG_ALT 0x400
static void FileDrMode(OT_TYPE* ot, s32 tpage) {
    DR_MODE* dr = &g_CurrentBuffer->drawModes[g_GpuUsage.drawModes++];

    SetDrawMode(dr, 0, 0, tpage, NULL);
    AddPrim(ot, dr);
}

static SPRT* FileSprt(
    OT_TYPE* ot, s32 x, s32 y, s32 w, s32 h, s32 u, s32 v, s32 clut, u32 rgb) {
    SPRT* sp = &g_CurrentBuffer->sprite[g_GpuUsage.sp++];

    SetSprt(sp);
    setXY0(sp, x, y);
    setWH(sp, w, h);
    setUV0(sp, u, v);
    setRGB0(sp, rgb >> 16, (rgb >> 8) & 0xFF, rgb & 0xFF);
    sp->clut = g_ClutIds[clut];
    AddPrim(ot, sp);
    return sp;
}

// the colours' legend beside the panel: main_menu/filecentre.c (the
// resident's low part)
void ModFileLegend(OT_TYPE* ot);

s32 ModResFileTag(s32 op, void* a, void* p, s32 slot) {
    SaveSummary* sum = p;
    SaveData* save = a;
    OT_TYPE* ot = &g_CurrentBuffer->ot[0x20]; // (SEL's text's)
    Primitive* prim;
    u8* st;
    u8* mg;
    u8* ric;
    s32 d, tag, chr, i;
    u8 flags;
    u32 rgb;

    if (op == 0) {
        st = (u8*)&save->status;
        mg = st + sizeof(PlayerStatus) - 4;
        d = 0;
        tag = 0;
        if (mg[0] == 'S' && mg[1] == 'A' && mg[2] == 'T' && mg[3] != '4') {
            d = 0x14;
        }
        flags = st[0x22C + 11 + d];
        ric = st + 0x2DC + d;
        if (flags & MOD_FLAG_PS1_BALANCE) {
            tag = TAG_PS1;
        } else if (save->info.character != PLAYER_ALUCARD ||
                   (save->castleFlags[MOD_CF_ULTIMATE] & MOD_ULT_ON)) {
            tag = TAG_ULT;
        }
        if (save->info.character == PLAYER_MARIA
                ? (flags & MOD_FLAG_MARIA_PSP)
                : save->info.character == PLAYER_RICHTER &&
                      (ric[0] | ric[1] << 8 | ric[2] << 16 | ric[3] << 24) ==
                          MOD_RIC_COSTUME2_MAGIC) {
            tag |= TAG_ALT;
        }
        sum->kind[slot] |= tag;
        // (scaled so SEL's x 1000 / 942 shows 211.2% only for every cell)
        d = sum->nRoomsExplored[slot];
        if (d > MOD_MAP_ROOMS) {
            d = MOD_MAP_ROOMS;
        }
        sum->nRoomsExplored[slot] = d * MOD_MAP_ROOMS_SAT / MOD_MAP_ROOMS;
        return 0;
    }
    ModFileLegend(ot);
    tag = sum->kind[slot];
    chr = sum->character[slot];
    // the panel's text sprite
    d = (s32)a == 0xA ? 0xA0 : 0x60;
    for (i = 0, prim = g_PrimBuf; i < MAX_PRIM_COUNT; i++, prim++) {
        if (prim->type == PRIM_SPRT && prim->tpage == 6 &&
            prim->clut == 0x1A1 && prim->x0 == 0xA0 && prim->v0 == d &&
            prim->u1 == 0x70) {
            break;
        }
    }
    if (i == MAX_PRIM_COUNT || g_GpuUsage.sp + 4 > MAX_SPRT_COUNT ||
        g_GpuUsage.drawModes + 2 > MAX_DRAW_MODES) {
        goto label;
    }
    prim->v1 = 0x20; // (name and place: the label is drawn below)
    // (Ultimate gold, Saturn blue, PS1/Classic the panel's own white: so
    // Richter's and the Marias' Classic files stay white; 2026-12-18)
    rgb = tag & TAG_ULT ? 0x9A7830 : tag & TAG_PS1 ? 0x808080 : 0x3C64C8;
    FileSprt(ot, 0xA0, prim->y0 + 0x20, 0x70, 0x10, 0, d + 0x20, 0x1A1, rgb);
    FileDrMode(ot, 6);
label:
    if (chr == PLAYER_MARIA) {
        return (s32)(tag & TAG_ALT ? "Maria PSP" : "Maria SAT");
    }
    if (chr) {
        return (s32)(tag & TAG_ALT ? "Richter SAT" : "Richter PS\x82\x50");
    }
    return (s32)(tag & SAVE_FLAG_CLEAR    ? "Clear"
                 : tag & SAVE_FLAG_REPLAY ? "Replay"
                                          : "Alucard");
}

// The map's loading rooms (teal) and the rooms behind breakable walls
// (magenta) on Ultimate, once explored (2026-12-02: option A). The
// map palette (g_ClutIds[0x1C0]) has them unused: 1 is a room's blue, 4 a
// save room's red, 5 a warp room's orange, 9 teal, 11 magenta. DRA's
// func_800F1B08 passes an explored cell's picture (8 x 5, 4 bit, its walls
// on the edges) and its stored place: the inverted castle's map is stored
// turned round, so both castles share these places. Positions only: the
// loading rooms are the corridors two areas' room lists both hold, beside a
// teleport cell (not a boss stage's door, an elevator, a boss room:
// 2026-12-02); the secret rooms those behind the walls DRA's D_800A2BC0
// opens on the map (not the elevator, the demon switch, nor the centre's
// floor), the wall's own room not
// (the loading rooms first: MAP_NLOAD of them, then the secret rooms)
static const u8 g_MapCells[][2] = {
    {3, 44},
    {4, 28},
    {13, 22},
    {15, 41},
    {16, 38},
    {17, 19},
    {17, 36},
    {20, 36},
    {21, 26},
    {26, 22},
    {28, 38},
    {29, 12},
    {30, 25},
    {32, 49},
    {34, 44},
    {36, 21},
    {39, 10},
    {39, 12},
    {40, 26},
    {59, 21},
    {60, 14},
    {60, 17},
    {60, 25},
    // the Saturn areas' (player report, v1.6 beta: six not coloured): the
    // Underground Garden's second and the Cursed Prison's two, beside their
    // teleport cells (gen/rooms.c); the Hell Garden's and the Soul
    // Prison's are stored on the same places, turned round (63 - x, 63 - y)
    {3, 45},
    {27, 36},
    {36, 34},
    {10, 41},
    {11, 34},
    {12, 35},
    {12, 36},
    {19, 18},
    {19, 20},
    {20, 18},
    {20, 20},
    {30, 22},
    {31, 22},
    {32, 22},
    {34, 7},
    {35, 7},
    {35, 27},
    {36, 41},
    {39, 40},
    {39, 41},
    {42, 11},
    {50, 10},
    {51, 10},
    {51, 11},
    {52, 10},
    {52, 11}};
#define MAP_NLOAD 26
#define MAP_ROOM 1
#define MAP_LOAD 9    // teal
#define MAP_SECRET 11 // magenta

static s32 MapCellCol(s32 x, s32 y) {
    s32 i;

    for (i = 0; i < LEN(g_MapCells); i++) {
        if (g_MapCells[i][0] == x && g_MapCells[i][1] == y) {
            return i < MAP_NLOAD ? MAP_LOAD : MAP_SECRET;
        }
    }
    return 0;
}

void ModResMapCell(u8* buf, s32 x, s32 y) {
    s32 col, px, py, sh, l, r, u, d;
    u8* b;

    if (g_MapColored <= 0) {
        return;
    }
    col = MapCellCol(x, y);
    if (!col) {
        return;
    }
    // the room's blue in it (5 x 5: the edges are its neighbours' too). An
    // edge pixel only where the cell beyond is coloured alike: a room's
    // cells joined, with no blue line between (2026-12-02; a corner
    // where the diagonal cell is not the room's is a wall, never blue)
    // (the rows and columns from an edge only where the cell beyond is
    // coloured alike)
    l = MapCellCol(x - 1, y) != col;
    r = MapCellCol(x + 1, y) == col ? 5 : 4;
    u = MapCellCol(x, y - 1) != col;
    d = MapCellCol(x, y + 1) == col ? 5 : 4;
    for (py = u; py < d; py++) {
        for (px = l; px < r; px++) {
            b = &buf[py * 4 + px / 2];
            sh = (px & 1) * 4;
            if (((*b >> sh) & 0xF) == MAP_ROOM) {
                *b = (*b & ~(0xF << sh)) | (col << sh);
            }
        }
    }
}
