// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate: the pause menu Exit row's question ("Are you sure?" /
// Yes / No), its drawing and its buttons. Included by the menu code files
// that are in RAM while the question can be up (2026-12-13: out of
// the resident, room for the JP-dub banners): Alucard's sysopt.c (with his
// player file, the whole game) and Richter's / the Marias' charmenu.c (read
// as their menu opens). The resident (exit.c) opens the question and calls
// these through the file's header (MOD_SYSOPT_EXIT / ModCharMenuBlob); the
// state lives in the resident (ModExitAsk).
#include <sfx.h>
#define EXIT_ASK_BOX 11      // (src/dra/dra.h MENU_DG_CFG_SOUND: the Sound box)
#define EXIT_ASK_OPENED 0x10 // (src/dra/menu.h MENU_STEP_OPENED)
#define EXIT_ASK_CONFIRM PAD_CROSS
#define EXIT_ASK_BACK (PAD_TRIANGLE | PAD_CIRCLE) // (menu.c PAD_MENU_BACK)

void MenuDrawRect(MenuContext* ctx, s32 posX, s32 posY, s32 width, s32 height,
                  s32 r, s32 g, s32 b);
void MenuDrawStr(const char* str, s32 x, s32 y, MenuContext* ctx);
void PlaySfx(s16 sfxId);
extern MenuContext g_Menus[];

void ModExitAskDraw(void* p, ModExitAsk* s);
u32 ModExitAskPad(u32 v, u32 tap, u32 now, ModExitAsk* s);

static const char g_ExitAsk1[] = _S("Are you sure?");
static const char g_ExitAsk2[] = _S("All unsaved progress");
static const char g_ExitAsk3[] = _S("will be lost.");
static const char g_ExitYes[] = _S("Yes");
static const char g_ExitNo[] = _S("No");

// the Sound box's window while the question is up
void ModExitAskDraw(void* p, ModExitAsk* s) {
    MenuContext* ctx = p;
    s32 x = ctx->cursorX;
    s32 y = ctx->cursorY;
    s32 r;

    if (g_Timer & 0x20) { // (the main box's cursor, func_800F6568)
        r = 0x40 + (g_Timer & 0x1F);
    } else {
        r = 0x5F - (g_Timer & 0x1F);
    }
    MenuDrawRect(ctx, x + (s->cur ? 100 : 36), y + 44, 40, 12, r, 0, 0);
    MenuDrawStr(g_ExitAsk1, x + 8, y + 6, ctx);
    MenuDrawStr(g_ExitAsk2, x + 8, y + 18, ctx);
    MenuDrawStr(g_ExitAsk3, x + 8, y + 30, ctx);
    MenuDrawStr(g_ExitYes, x + 44, y + 46, ctx);
    MenuDrawStr(g_ExitNo, x + 112, y + 46, ctx);
}

// its buttons (the menu gets none): v as ModPadRead returns it, tap the
// newly pressed, now the held (controller 1)
u32 ModExitAskPad(u32 v, u32 tap, u32 now, ModExitAsk* s) {
    if (tap & (PAD_LEFT | PAD_RIGHT | PAD_UP | PAD_DOWN)) {
        s->cur ^= 1;
        PlaySfx(SFX_UI_MOVE);
    } else if ((tap & EXIT_ASK_CONFIRM) && !s->cur) {
        s->state = 2; // (next frame: the reset)
        PlaySfx(SFX_UI_CONFIRM);
    } else if (tap & (EXIT_ASK_CONFIRM | EXIT_ASK_BACK | PAD_START)) {
        s->state = 0;
        s->hold = now & (EXIT_ASK_CONFIRM | EXIT_ASK_BACK | PAD_START);
        g_Menus[EXIT_ASK_BOX].unk1C = 1; // (MenuHide: it shuts)
        g_Menus[EXIT_ASK_BOX].unk1D = 0;
        g_MenuStep = EXIT_ASK_OPENED;
        PlaySfx(SFX_UI_ERROR);
    }
    return v & 0xFFFF0000;
}
