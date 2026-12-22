// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate resident module: Richter's and the PSP Maria's hearts
// counter (DRA's DrawRichterHudSubweapon, src/dra/5F60C.c, calls it every
// frame with the counter's first digit and the holder). Ultimate lets their
// heart limit go to 999 (vessel.c), so there the box is 8 px wider and shows
// three digits, zeros in front as retail's two ("099", "005"); the REST
// panel moves 8 px right (user's design, 2026-12-01). Classic keeps
// retail's two. The wide art is F_GAME2's (tools/gen_mar_hud.py): Richter's
// box end (tpage 0x1B u0-15 v104-117, over his holder) and the PSP Maria's
// whole holder top, box and rings (tpage 0x1F u192-231 v192-223: her
// holder then starts at its row 32). The piece and the third digit are the two
// prims DrawRichterHud adds at its chain's end.
#include <game.h>

static void HudDigit(Primitive* p, s32 x, s32 d) {
    SetTexturedPrimRect(p, x, 27, 8, 8, d * 8, 96);
}

Primitive* ModResHudHearts(Primitive* prim, Primitive* holder) {
    Primitive* ones = prim->next;
    Primitive* p;
    Primitive* box;
    Primitive* third;
    s32 h = g_Status.hearts;
    s32 x;

    // the chain's end: ..., the panel, the box piece, the third digit
    for (p = ones; p->next->next->next; p = p->next) {
    }
    box = p->next;
    third = box->next;
    // (retail: flashes with enough hearts for an item crash)
    prim->clut = 0x103;
    if ((g_Player.status & PLAYER_STATUS_UNK200000) && !(g_Timer & 2)) {
        prim->clut = 0x100;
    }
    ones->clut = third->clut = prim->clut;
    ones->drawMode = prim->drawMode;
    SetTexturedPrimRect(holder, 2, 22, 32, 96, 0, 0);
    // (never in the prologue, Richter's there at Alucard's balance: the
    // CRZ one runs as ST0 too; tester report 2026-12-18)
    if (g_StageId != STAGE_ST0 &&
        (!MOD_PS1_BALANCE() || g_Status.heartsMax > 99)) {
        HudDigit(prim, 14, h / 100);
        HudDigit(ones, 22, h / 10 % 10);
        HudDigit(third, 30, h % 10);
        if (g_PlayableCharacter == PLAYER_MARIA) {
            SetTexturedPrimRect(holder, 2, 22 + 32, 32, 64, 0, 32);
            SetTexturedPrimRect(box, 2, 22, 40, 32, 192, 192);
            box->tpage = 0x1F;
        } else {
            SetTexturedPrimRect(box, 25, 23, 16, 14, 0, 104);
            box->tpage = 0x1B;
        }
        box->clut = holder->clut;
        box->priority = 0x1EF;
        third->priority = 0x1F0;
        third->tpage = 0x1B;
        box->drawMode = third->drawMode = prim->drawMode;
        x = 41;
    } else {
        HudDigit(prim, 14, h / 10);
        HudDigit(ones, 22, h % 10);
        box->drawMode = third->drawMode = DRAW_HIDE;
        x = 33;
    }
    // the panel (also the Classic PAUSE banner, which DRA places at 33)
    p->x0 = p->x2 = x;
    p->x1 = p->x3 = x + 64;
    return ones->next;
}
