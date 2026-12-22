// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate resident module (resident.c): the pause menu's "Exit" row,
// last in the main box for every character (Alucard's six rows, Richter's /
// the Marias' three: game_mod.h MOD_MAIN_ROWS). Confirm asks first, in a
// box of its own (the Sound box's window, MENU_DG_CFG_SOUND, unused while
// the main box is open; the PSP's main menu asks the same way,
// MENU_PSP_EXTRA_1). Yes goes back to the title screen by the game's own
// soft reset (Start + Select held: src/dra/42398.c), the same frame.
//
// DRA only calls in here: the main box's rows (ModMainDraw, in place of
// its own call) and the Sound box's contents (ModExitSound, in place of
// ModSysOptSound). The question's input runs in ModPadRead (pad.c, every
// frame before DRA sees the pad): while it is open the menu is parked in a
// step DRA has no case for (MOD_EXIT_STEP) and gets no buttons.
//
// The Bestiary row (Ultimate, every character: a port of Gerardo
// (aquagon)'s Bestiary, src/bestiary/bestiary.h) is here too, just above
// Exit: Confirm reads its screen's file from ARC_F2.BIN into the demo-key
// buffer (the staff roll's load borrowing, src/credits/credits.c) and
// parks the menu in MOD_STEP_BEST; the Sound box's window, full screen,
// draws the screen (ModExitSound), which handles its own buttons.
#include <game.h>
#include <sfx.h>
#include "../../../../src/dra/dra.h"  // MENU_DG_*
#include "../../../../src/dra/menu.h" // MENU_STEP_*
#include "../bestiary/bestiary.h"
#include <disk.h>
#include <lba.h>
#include "../../include/mod_credits.h" // (the Bestiary's file follows)

// DRA (src/dra/menu.c, 42398.c)
extern MenuContext g_Menus[];
extern MenuContextInit g_MenuInit[];
extern s32 g_softResetTimer;
void MenuDrawStr(const char* str, s32 x, s32 y, MenuContext* ctx);
void MenuDrawRect(MenuContext* ctx, s32 posX, s32 posY, s32 width, s32 height,
                  s32 r, s32 g, s32 b);
void func_800F8754(MenuContext* ctx, s32 x, s32 y); // Alucard's rows
void ModSysOptSound(MenuContext* ctx); // src/config_us.h (Sound box / popup)
void PlaySfx(s16 sfxId);

#define MOD_EXIT_STEP 0x80 // (the PSP's own question step: no PS1 case)
#define EXIT_BOX MENU_DG_CFG_SOUND
#define EXIT_X 104
#define EXIT_Y 108
#define EXIT_W 176
#define EXIT_H 64
#define EXIT_OT 0x50 // above the main box (0x40)
#define EXIT_CONFIRM PAD_CROSS
#define EXIT_BACK (PAD_TRIANGLE | PAD_CIRCLE) // (menu.c PAD_MENU_BACK)

static const char g_ExitRow[] = _S("Exit");
// (the question's text, drawing and buttons: exit_ask.h, in the menu code
// files, 2026-12-13)

// (all .data: the module is loaded as is)
// the question: 0 closed / 1 asking / 2 the reset, the cursor (No first,
// as the PSP), and the buttons that shut it, kept from the menu until let
// go (DRA reads a still-held button as newly pressed the frame after we hid
// it: Maria's menu took that Cross on the Exit row as its System row,
// 2026-12-06)
static ModExitAsk g_ExitAsk = {0, 1, 0};
static u8 g_ExitBox = 0;   // the Sound box's window is ours (until shut)
static u16 g_ExitPrev = 0; // the buttons last frame (ours)
static u32 g_ExitFrame = 0xFFFFFFFF;

// the Bestiary: what its screen keeps between visits, and our CD reads
// (1 its file, 2 Richter's / the Marias' menu code again: the screen's
// picture reads go over it in g_Pix)
static ModBestShared g_BestSh = {0, 0, 0, 0, 0, 0};
static u8 g_BestCd = 0;
static u8 g_RowsPrev = 0;
static s32 g_BestLoc = 0;      // the demo-key file's sector, while we read
extern CdFile g_LbaBinDemokey; // src/dra/cd.c (the load borrowed)
// (Ultimate, every character: ModExitPad sets it each frame)
#define BEST_ON() (g_ModDub.bestPad[0])
#define BEST_BOX() (g_ExitBox == 2)

// the main box's rows: the character's, then Exit last
void ModMainDraw(MenuContext* ctx, s32 x, s32 y) {
    if (MOD_IN_CHAR_MENU()) {
        if (!MOD_CHARMENU_OK()) {
            return;
        }
        MOD_CHARMENU_BLOB->main(ctx, x, y);
    } else {
        func_800F8754(ctx, x, y);
    }
    if (BEST_ON()) {
        MenuDrawStr(g_BestName, x + 6, y + (MOD_MAIN_ROWS() - 2) * 16 + 4, ctx);
    }
    MenuDrawStr(g_ExitRow, x + 22, y + (MOD_MAIN_ROWS() - 1) * 16 + 4, ctx);
}

// the question's code in the menu file in RAM (Alucard's sysopt, with his
// player file; Richter's / the Marias' charmenu, read as their menu opens):
// 0 its drawing, 1 its buttons; NULL when it is not there
static void* ExitEntry(s32 k) {
    if (MOD_IN_CHAR_MENU()) {
        if (!MOD_CHARMENU_OK()) {
            return NULL;
        }
        return k ? (void*)MOD_CHARMENU_BLOB->exitPad
                 : (void*)MOD_CHARMENU_BLOB->exitDraw;
    }
    if (*(u32*)MOD_SYSOPT_ADDR != MOD_SYSOPT_MAGIC) {
        return NULL;
    }
    return MOD_SYSOPT_EXIT[k];
}

// the Sound box's contents: the question while the window is ours
void ModExitSound(MenuContext* ctx) {
    void (*draw)(void*, ModExitAsk*);

    if (!g_ExitBox) {
        ModSysOptSound(ctx);
        return;
    }
    if (BEST_BOX()) {
        if (g_BestCd != 1 && MOD_BEST_BLOB->magic == MOD_BEST_MAGIC) {
            MOD_BEST_BLOB->screen(ctx, &g_BestSh);
        }
        return;
    }
    draw = ExitEntry(0);
    if (draw) {
        draw(ctx, &g_ExitAsk);
    }
}

static void ExitBoxSet(s32 x, s32 y, s32 w, s32 h, s32 ot) {
    MenuContext* m = &g_Menus[EXIT_BOX];

    m->cursorX = m->unk1.x = x;
    m->cursorY = m->unk1.y = y;
    m->cursorW = m->unk1.w = w;
    m->cursorH = m->unk1.h = h;
    m->otIdx = ot;
}

// ModPadRead's value (controller 1 in the low half), as DRA will see it
// a menu box shown (3) / hidden (1), as MenuShow / MenuHide
static void BestBox(s32 i, s32 v) {
    g_Menus[i].unk1C = v;
    g_Menus[i].unk1D = 0;
}

// a CD read of ours ended: the demo-key file's own place and size back
static void BestCdDone(void) {
    if (g_BestCd && g_CdStep == CdStep_None && !g_IsUsingCd) {
        g_BestCd = 0;
        g_LbaBinDemokey.loc = g_BestLoc;
        g_LbaBinDemokey.size = 0x2000;
    }
}

// starts a read into the demo-key buffer (or g_Pix[1]: the menu's code)
static void BestCd(s32 what, s32 ovl, u32 loc, u32 size) {
    g_BestLoc = g_LbaBinDemokey.loc;
    g_LbaBinDemokey.loc = loc;
    g_LbaBinDemokey.size = size;
    g_LoadOvlIdx = ovl;
    g_LoadFile = CdFile_DemoKey;
    g_CdStep = CdStep_LoadInit;
    g_BestCd = what;
}

// (tightened 2026-12-20 for resident space: the state through registers,
// the confirm test once, the shared exits; the same behaviour)
u32 ModExitPad(u32 v) {
    ModExitAsk* ask = &g_ExitAsk;
    ModBestShared* sh = &g_BestSh;
    u16 now, tap;
    s32 first, rows, ok;

    // the main box's rows (DRA: MOD_MAIN_ROWS), its height and place
    // (centred as Alucard's six, y 92 / 96 high; Alucard's 8 px lower, so
    // seven rows start under the Heart row at y 80-88: y 92-204,
    // 2026-12-14; the Time line moved right out of its way, src/dra/menu.c)
    g_ModDub.bestPad[0] = MOD_MINIMAP_GAME(); // (0 or 1)
    rows = (MOD_IN_CHAR_MENU() ? 3 : 6) + BEST_ON();
    g_ModDub.mainRows = rows;
    if (rows != g_RowsPrev || g_MenuStep == MENU_STEP_OPENING) {
        g_RowsPrev = rows;
        g_Menus[0].cursorY = g_Menus[0].unk1.y =
            (MOD_IN_CHAR_MENU() ? 140 : 148) - rows * 8;
        g_Menus[0].cursorH = g_Menus[0].unk1.h = rows * 16;
        if (g_MenuNavigation.cursorMain >= rows) {
            g_MenuNavigation.cursorMain = rows - 1;
        }
    }
    if (g_BestCd) {
        BestCdDone();
    }
    if (g_GameState != Game_Play) {
        goto off;
    }
    // the window back to the Sound box's once it has shut
    if (g_ExitBox && ask->state != 1 && g_Menus[EXIT_BOX].unk1C == 2) {
        g_ExitBox = 0;
        ExitBoxSet(g_MenuInit[EXIT_BOX].cursorX, g_MenuInit[EXIT_BOX].cursorY,
                   g_MenuInit[EXIT_BOX].cursorW, g_MenuInit[EXIT_BOX].cursorH,
                   g_MenuInit[EXIT_BOX].otIdx);
    }
    if (g_GameEngineStep != Engine_Menu) {
        goto off;
    }
    first = g_ExitFrame != g_Timer; // (ReadPads asks twice a frame)
    g_ExitFrame = g_Timer;
    now = v & 0xFFFF;
    tap = first ? (now & ~g_ExitPrev) : 0;
    if (first) {
        g_ExitPrev = now;
    }

    if (ask->state == 2) {
        // Start + Select held long enough, this frame (src/dra/42398.c:
        // not newly pressed, or its count starts over)
        g_softResetTimer = 0x7F;
        g_pads[0].previous |= PAD_START | PAD_SELECT;
        return (v & 0xFFFF0000) | PAD_START | PAD_SELECT;
    }
    if (g_MenuStep == MOD_STEP_BEST) {
        if (sh->own == 1) {
            // its file being read, the menu still up (no blank window while
            // it loads, 2026-12-11): then the window opens on it
            if (!g_BestCd) {
                sh->own = 2;
                if (MOD_BEST_BLOB->magic != MOD_BEST_MAGIC) { // (not read)
                    sh->own = 0;
                    g_MenuStep = MENU_STEP_OPENED;
                    PlaySfx(SFX_UI_ERROR);
                } else {
                    g_ExitBox = 2;
                    ExitBoxSet(0, 24, 360, 200, EXIT_OT);
                    BestBox(EXIT_BOX, 3); // (MenuShow: it opens)
                    BestBox(0, 1); // (MenuHide: the main box, the status)
                    BestBox(1, 1);
                }
            }
            goto none;
        }
        if (sh->left) {
            // Triangle: Richter's / the Marias' menu code read again first
            // (the pictures went over it in g_Pix), the list still up; then
            // the window shuts on the menu (it showed empty for half a
            // second, 2026-12-11)
            if (sh->left == 1 && MOD_IN_CHAR_MENU()) {
                MOD_CHARMENU_BLOB->magic = 0;
                BestCd(2, MOD_CHARMENU_OVL, g_LbaBinDemokey.loc,
                       MOD_CHARMENU_SIZE);
            }
            sh->left = 2;
            if (!g_BestCd) {
                sh->left = 0;
                sh->own = 0;
                BestBox(EXIT_BOX, 1);
                BestBox(0, 3);
                BestBox(1, 3);
                g_MenuStep = MENU_STEP_OPENED;
            }
            goto none;
        }
        // Start waits for a picture's read
        if (g_ModDub.bestBusy) {
            v &= ~(u32)PAD_START;
        }
        return v;
    }
    if (ask->state == 0) {
        ask->hold &= now;
        v &= ~(u32)ask->hold;
        // Cross on the open menu (not with Start or a back button)
        ok = g_MenuStep == MENU_STEP_OPENED && (tap & EXIT_CONFIRM) &&
             !(now & (PAD_START | EXIT_BACK));
        if (ok && BEST_ON() && !g_BestCd && g_CdStep == CdStep_None &&
            !g_IsUsingCd && g_MenuNavigation.cursorMain == rows - 2) {
            g_MenuStep = MOD_STEP_BEST;
            sh->own = 1; // (its file first: ModExitPad above)
            sh->page = 0;
            sh->fresh = 1;
            sh->left = 0;
            g_ModDub.bestBusy = 0;
            MOD_BEST_BLOB->magic = 0; // (read each time: the buffer is shared)
            BestCd(
                1, 0,
                OFF_BIN_ARC_F2 + MOD_CREDITS_SECTOR + MOD_CREDITS_SIZE / 0x800,
                MOD_BEST_SIZE);
            PlaySfx(SFX_UI_CONFIRM);
            goto none;
        }
        if (ok && g_MenuNavigation.cursorMain == MOD_MAIN_ROWS() - 1) {
            ask->state = 1;
            g_ExitBox = 1;
            ask->cur = 1;
            ExitBoxSet(EXIT_X, EXIT_Y, EXIT_W, EXIT_H, EXIT_OT);
            BestBox(EXIT_BOX, 3); // (MenuShow: it opens)
            g_MenuStep = MOD_EXIT_STEP;
            PlaySfx(SFX_UI_CONFIRM);
            goto none;
        }
        return v;
    }
    // asking: the menu gets no buttons
    if (g_MenuStep != MOD_EXIT_STEP) { // (should not happen: let it go)
        ask->state = 0;
        return v;
    }
    {
        u32 (*pad)(u32, u32, u32, ModExitAsk*) = ExitEntry(1);

        if (pad) {
            return pad(v, tap, now, ask);
        }
    }
    // (its code not in RAM: should not happen; the question shuts)
    ask->state = 0;
    BestBox(EXIT_BOX, 1); // (MenuHide: it shuts)
    g_MenuStep = MENU_STEP_OPENED;
none:
    return v & 0xFFFF0000;
off:
    ask->state = 0;
    g_ExitBox = 0;
    return v;
}

// Richter's / the Marias' pause menu puts their portrait (80x88 8bpp, src/menu
// charmenu.c PorUpload) at VRAM (0,256), its CLUT row (128 wide) under it at
// y 344: free while the menu is up, but in play that is stage texture area
// (the play screens are at (0,0) and (256,0)), and retail's exit reloads only
// the room's object graphics: the Outer Wall elevator's cords (x 0-3 there)
// drew the portrait after the menu (2026-12-06, VRAM dumps). As their
// menu opens those VRAM rows are copied to the play screen's right half
// (x 384-511, y 0-239: no screen while the menu's are at (0,0) / (128,256)),
// and copied back once its fade to black has ended (MENU_STEP_EXIT_4's
// func_801025F4), before the play screens return: copied back as the fade
// began, the fading menu drew the stage's graphics as the portrait
// (2026-12-09)
int MoveImage(RECT* rect, int x, int y);
int DrawSync(int mode);
s32 func_801025F4(void); // (the fade's level: non-zero once it is black)
static u8 g_PorSaved __attribute__((section(".data"))) = 0;

void ModPortraitVram(void) {
    RECT r;

    if (g_GameState != Game_Play || g_GameEngineStep != Engine_Menu) {
        g_PorSaved = 0;
        return;
    }
    if (!g_PorSaved && MOD_IN_CHAR_MENU() && g_MenuStep == MENU_STEP_OPENING) {
        r.x = 0;
        r.y = 256;
        r.w = 40;
        r.h = 88;
        MoveImage(&r, 384, 0);
        r.y = 344;
        r.w = 128;
        r.h = 1;
        MoveImage(&r, 384, 100);
        DrawSync(0);
        g_PorSaved = 1;
    } else if (g_PorSaved == 1 && g_MenuStep >= MENU_STEP_EXIT_4 &&
               g_MenuStep <= MENU_STEP_RETURN_TO_GAMEPLAY && func_801025F4()) {
        r.x = 384;
        r.y = 0;
        r.w = 40;
        r.h = 88;
        MoveImage(&r, 0, 256);
        r.y = 100;
        r.w = 128;
        r.h = 1;
        MoveImage(&r, 0, 344);
        DrawSync(0);
        g_PorSaved = 2; // (done for this menu)
    }
}
