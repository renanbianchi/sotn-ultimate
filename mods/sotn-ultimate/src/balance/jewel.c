// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate resident module (resident.c): the Entrance's Jewel Sword
// room for Richter and the Marias with their Ultimate balance, both castles
//. Alucard opens its wall with the wolf and bat passes
// (src/st/e_jewel_sword_puzzle.h: steps bits 4 and 8, then the wall's tiles
// are written over the room's own data, which stays so until the stage
// reloads). Here, in the room with the wall, its closed tiles (3 columns of
// 5, the foreground and the first background layer) are kept first, as the
// grates the castle access takes out are (g_ModDub.grate: a switch to
// Classic, src/pause_menu/charmenu.c PopBalance, writes them back, so the wall
// shuts there and then); then the passes are marked done and the puzzle
// opens it, debris sound and map reveal as for Alucard. Until they are
// kept, the room's flags stay clear (the puzzle waits).
#include <game.h>

typedef struct {
    u8 stage;
    u8 left; // the room with the wall
    u8 top;
    u8 steps; // its castle flags
    u8 open;
    s16 start; // the wall's first tile, then column / row steps (the
    s8 col;    // puzzle's, mirrored in the reverse castle)
    s8 row;
} JewelWall;
static const JewelWall g_JewelWall[] = {
    {STAGE_NP3, 11, 40, JEWEL_SWORD_ROOM_STEPS, JEWEL_SWORD_ROOM_OPEN, 0x420, 1,
     0x30},
    {STAGE_NO3, 11, 40, JEWEL_SWORD_ROOM_STEPS, JEWEL_SWORD_ROOM_OPEN, 0x420, 1,
     0x30},
    {STAGE_RNO3, 50, 22, JEWEL_ROOM_STEPS, JEWEL_ROOM_OPEN, 0x1DF, -1, -0x30},
};
#define JEWEL_PASSES (4 | 8) // the wolf and bat passes
// the open wall (the puzzle's own, src/st/e_jewel_sword_puzzle.h
// rockTiles3[27..41] / rockTiles4[11..25], in its order: by column, then
// row), for a switch back to Ultimate in the room: the puzzle opens it once
// a visit, so the wall opens here as the grates go (at once)
static const u16 g_JewelOpenFg[15] = {
    0x06BA, 0x0000, 0x0000, 0x06BD, 0x06BF, 0x06BB, 0x0000, 0x0000,
    0x06BE, 0x06C0, 0x06BC, 0x0000, 0x0000, 0x06BD, 0x06C1};
static const u16 g_JewelOpenBg[15] = {
    0x034E, 0x0339, 0x0350, 0x032F, 0x0000, 0x034F, 0x033A, 0x0351,
    0x0330, 0x0000, 0x0350, 0x032F, 0x034E, 0x0339, 0x0000};
#define JEWEL_OPEN_TILE 0x06BA // the open wall's first tile (rockTiles3[27])
// frames in the room before its tiles are read (they may come a frame
// after its bounds: src/pause_menu/game_handlers_mod_access.h counts down 8)
#define JEWEL_SETTLED 6

// the tilemap is the wall room's now: g_ModDub.accessRoom is set later in
// the frame (DRA's castle access, after this), so on the frame the player
// leaves the room it still names it while the tilemap is the next room's
// (writing the wall there went past that room's layers: black squares in
// the reverse Entrance's Jewel Sword room, player report 2026-11-23)
static s32 JewelInRoom(const JewelWall* w) {
    return g_ModDub.accessRoom == (g_StageId << 16 | w->left << 8 | w->top) &&
           g_Tilemap.left == w->left && g_Tilemap.top == w->top &&
           g_Tilemap.hSize == 3 && g_Tilemap.vSize == 2 && // (its size:
           g_Tilemap.fg && g_BgLayers[0].layout; // the wall is inside)
}

static void JewelKeep(u16* layer, s32 k) {
    if (g_ModDub.grateCount < MOD_GRATE_MAX) {
        g_ModDub.grate[g_ModDub.grateCount].p = &layer[k];
        g_ModDub.grate[g_ModDub.grateCount++].v = layer[k];
    }
}

void ModJewelRoom(void) {
    const JewelWall* w;
    s32 i, j, k;

    if (g_PlayableCharacter == PLAYER_ALUCARD || MOD_PS1_BALANCE()) {
        return;
    }
    for (w = g_JewelWall; w < g_JewelWall + LEN(g_JewelWall); w++) {
        if (w->stage == g_StageId) {
            break;
        }
    }
    if (w == g_JewelWall + LEN(g_JewelWall)) {
        return;
    }
    if (g_ModDub.grateStage == (MOD_GRATE_MAGIC | g_StageId)) {
        g_CastleFlags[w->steps] |= JEWEL_PASSES; // (kept: open it)
        // still shut once the room has settled (a switch back to Ultimate
        // in it; the puzzle opened it on the way in, or does it first):
        // open it as the puzzle does
        if (JewelInRoom(w) && !g_ModDub.accessScan &&
            g_Tilemap.fg[w->start] != JEWEL_OPEN_TILE) {
            for (i = 0; i < 3; i++) {
                for (j = 0; j < 5; j++) {
                    k = w->start + i * w->col + j * w->row;
                    g_Tilemap.fg[k] = g_JewelOpenFg[i * 5 + j];
                    g_BgLayers[0].layout[k] = g_JewelOpenBg[i * 5 + j];
                }
            }
            g_CastleFlags[w->open] |= 1;
        }
        return;
    }
    g_CastleFlags[w->steps] &= ~JEWEL_PASSES;
    g_CastleFlags[w->open] = 0;
    if (!JewelInRoom(w) || g_ModDub.accessScan > JEWEL_SETTLED ||
        g_Tilemap.fg[w->start] == JEWEL_OPEN_TILE) {
        return;
    }
    g_ModDub.grateStage = MOD_GRATE_MAGIC | g_StageId;
    g_ModDub.grateCount = 0;
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 5; j++) {
            k = w->start + i * w->col + j * w->row;
            JewelKeep(g_Tilemap.fg, k);
            JewelKeep(g_BgLayers[0].layout, k);
        }
    }
}
