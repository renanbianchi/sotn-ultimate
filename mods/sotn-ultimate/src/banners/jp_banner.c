// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate: the Japanese dub's area name banner (include/mod/
// jp_banner.h): the popup's code and the area's picture, one file per area
// in BIN/ARC_F2.BIN, read into the demo-key buffer (MOD_JPB_ADDR) by the
// resident (src/banners/jp_banner_load.c), which hands it the area's own
// popup entity. Built by mods/sotn-ultimate/tools/build_jp_banners.sh
// against DRA's symbols; tools/jp_banners.py writes each area's header
// fields and picture into a copy.
//
// The popup is the Japanese version's (src/st/e_stage_name_jp.h, the
// retail path: the box shutters open, the text wipes in from the right
// behind a star, opens up and down from its middle rows, holds, then wipes
// away to the left), on both 128-px halves of the picture side by side as
// the PSP draws them (retail Japanese PS1 draws the first half only: CHI's
// two-half banner showed cut). The picture: 128x128 4bpp at VRAM 64, 256
// (tpage 17, the stage name's page; the Necromancy Laboratory's at 384, 256,
// tpage 0x16: include/mod/banner_page.h): the left half rows 0-39, the
// right half rows 64-103.
#include <game.h>
#include "../../include/mod/jp_banner.h"

void JpbEntity(Entity* self);

// the header (first in the file, MOD_JPB_HEAD): margin, stage and flag are
// written per area by jp_banners.py
__asm__(".text\n"
        ".word " MOD_JPB_MAGIC_STR "\n"
        ".byte 0xFF, 0xFF\n"
        ".half 0\n"
        ".word JpbEntity\n");

// (after the header: it must stay first in the file)
#include "../../../../src/destroy_entity.h"
#include "../../../../src/st/prim_helpers.h"

// the area's picture (compressed: jp_banners.py writes it here; its size
// at most JPB_PIC_MAX)
#define JPB_PIC_MAX 0x0C00
u8 g_JpbPic[JPB_PIC_MAX] = {1};
static u_long* g_JpbBank[] = {
    (u_long*)GFX_BANK_COMPRESSED,
    GFX_ENTRY(0x100, MOD_BANNER_X, 128, 128, g_JpbPic),
    GFX_TERMINATE(),
};

#define NPRIMS 8   // 4 text (2 halves x text + shadow), the star (2), the box
#define TEXT_Y 177 // the text's middle row (the box: 155-198)
#define TEXT_V 20  // a half's middle row in the picture
#define HALF_V 64  // the right half's first row
#define TOP_Y 157
#define BOTTOM_Y 196
#define BOTTOM_V 39
#define BOX_INITIAL_Y 176
#define BOX_BOTTOM_Y 198
#define BOX_LEFT_X 8
#define BOX_RIGHT_X 248

enum { JPB_INIT, JPB_RENDER, JPB_SET_FLAG = 32, JPB_WIPE_AWAY = 18 };
enum { JPB_R_INIT, JPB_R_BOX, JPB_R_TEXT, JPB_R_OPEN, JPB_R_HOLD };

static void JpbLoadPicture(void) {
    GfxBank** banks = g_api.o.gfxBanks;
    GfxBank* keep = banks[0];

    // (the Necromancy Laboratory's page is moved off its Fire Demon's:
    // include/mod/banner_page.h)
    if (MOD_JPB_HEAD->stage == STAGE_RNZ0) {
        g_JpbBank[1] = (u_long*)(0x100 | (MOD_BANNER_RNZ0_X << 16));
    }
    banks[0] = (GfxBank*)g_JpbBank;
    g_api.LoadGfxAsync(ANIMSET_OVL(0));
    banks[0] = keep;
}

void JpbEntity(Entity* self) {
    Primitive* prim;
    s32 i, h, primIndex;
    u8 set;
    s16 starX, starY, boxRight;

    switch (self->step) {
    case JPB_INIT:
        if (g_CastleFlags[MOD_JPB_HEAD->flag]) {
            DestroyEntity(self);
            return;
        }
        JpbLoadPicture();
        self->animSet = ANIMSET_DRA(0);
        self->ext.stpopupj.unk8C = 0;
        primIndex = g_api.AllocPrimitives(PRIM_GT4, NPRIMS);
        if (primIndex == -1) {
            DestroyEntity(self);
            return;
        }
        self->primIndex = primIndex;
        self->flags |= FLAG_HAS_PRIMS;
        prim = &g_PrimBuf[primIndex];
        self->ext.stpopupj.firstTextPrim = prim;
        // the text: each half's text (i 0) and its shadow (i 1, 3 px right
        // and 2 px down, drawn under it)
        for (h = 0; h < 2; h++) {
            for (i = 0; i < 2; i++) {
                prim->tpage = MOD_JPB_HEAD->stage == STAGE_RNZ0
                                  ? MOD_BANNER_RNZ0_TPAGE
                                  : MOD_BANNER_TPAGE;
                prim->clut = i ? PAL_UNK_19D : PAL_UNK_19F;
                prim->x2 = prim->x0 = h * 128;
                prim->x3 = prim->x1 = h * 128 + 128;
                prim->y1 = prim->y0 = TOP_Y;
                prim->y3 = prim->y2 = BOTTOM_Y;
                prim->u2 = prim->u0 = 0;
                prim->u1 = prim->u3 = 128;
                prim->v0 = prim->v1 = h * HALF_V;
                prim->v2 = prim->v3 = h * HALF_V + BOTTOM_V;
                prim->r0 = i ? 0 : 120;
                prim->g0 = i ? 0 : 120;
                prim->b0 = i ? 0 : 168;
                LOW(prim->r1) = LOW(prim->r0);
                LOW(prim->r2) = LOW(prim->r0);
                LOW(prim->r3) = LOW(prim->r0);
                prim->priority = 192 - i;
                prim->drawMode =
                    i ? DRAW_TRANSP | DRAW_TPAGE | DRAW_COLORS | DRAW_HIDE
                      : DRAW_COLORS;
                prim = prim->next;
            }
        }
        // the star that leads the wipe in (DRA's sparkle, tpage 26)
        self->ext.stpopupj.firstStarPrim = prim;
        UnkPolyFunc2(prim);
        prim->tpage = 26;
        prim->clut = PAL_UNK_19E;
        prim->u0 = 0;
        prim->u1 = 16;
        prim->u2 = prim->u0;
        prim->u3 = prim->u1;
        prim->v0 = 64;
        prim->v1 = prim->v0;
        prim->v2 = 80;
        prim->v3 = prim->v2;
        LOH(prim->next->r2) = 14;
        LOH(prim->next->b2) = 14;
        prim->next->b3 = 128;
        prim->priority = 192;
        prim->drawMode = DRAW_HIDE;
        prim = prim->next;
        prim = prim->next;
        // the box (a gradient, #102800 to #080038, translucent)
        self->ext.stpopupj.boxPrim = prim;
        prim->type = PRIM_G4;
        prim->tpage = 26;
        prim->clut = PAL_FILL_WHITE;
        prim->x2 = prim->x0 = BOX_LEFT_X;
        prim->x3 = prim->x1 = BOX_RIGHT_X;
        prim->y1 = prim->y0 = 155;
        prim->y3 = prim->y2 = BOX_BOTTOM_Y;
        prim->r0 = 16;
        prim->g0 = 40;
        prim->b0 = 0;
        LOW(prim->r1) = LOW(prim->r0);
        prim->r2 = 8;
        prim->g2 = 0;
        prim->b2 = 56;
        LOW(prim->r3) = LOW(prim->r2);
        prim->priority = 176;
        prim->drawMode = DRAW_TRANSP | DRAW_TPAGE | DRAW_COLORS;
        self->step++;
        self->step_s = 0;
        // fallthrough: shut to its first frame now (a break drew the whole
        // banner for a frame first: 2026-12-13)

    case JPB_RENDER:
        switch (self->step_s) {
        case JPB_R_INIT:
            // the text shut to a 2-row line at its right edge, each half's
            prim = self->ext.stpopupj.firstTextPrim;
            for (h = 0; h < 2; h++) {
                for (i = 0; i < 2; i++) {
                    prim->u0 = prim->u2 = 128;
                    prim->v0 = prim->v1 = h * HALF_V + TEXT_V;
                    prim->v2 = prim->v3 = prim->v0 + 2;
                    prim->x3 = prim->x1 = i * 3 + h * 128 + 128;
                    prim->x0 = prim->x2 = prim->x1;
                    prim->y1 = prim->y0 = i * 2 + TEXT_Y;
                    prim->y3 = prim->y2 = prim->y0 + 2;
                    prim = prim->next;
                }
            }
            prim = self->ext.stpopupj.boxPrim;
            prim->x0 = prim->x2 = 128;
            prim->x1 = prim->x3 = 128;
            prim->y0 = prim->y1 = BOX_INITIAL_Y;
            prim->y2 = prim->y3 = BOX_INITIAL_Y;
            self->ext.stpopupj.timer = 0;
            self->step_s++;
            // fallthrough
        case JPB_R_BOX:
            set = 0;
            prim = self->ext.stpopupj.boxPrim;
            if (prim->y0 > 155) {
                prim->y0 -= 4;
                prim->y1 = prim->y0;
                prim->y2 += 4;
                prim->y3 = prim->y2;
                set |= 1;
            }
            if (prim->x0 > BOX_LEFT_X * 2) {
                prim->x0 -= 8;
                prim->x2 = prim->x0;
                prim->x1 += 8;
                prim->x3 = prim->x1;
                set |= 1;
            }
            if (!set) {
                self->step_s++;
                prim = self->ext.stpopupj.firstTextPrim;
                for (i = 0; i < 4; i++, prim = prim->next) {
                    if (i & 1) {
                        prim->drawMode = DRAW_TRANSP | DRAW_TPAGE | DRAW_COLORS;
                    }
                }
                prim = self->ext.stpopupj.firstStarPrim;
                prim->drawMode =
                    DRAW_TRANSP | DRAW_TPAGE | DRAW_TPAGE2 | DRAW_COLORS;
            }
            break;
        case JPB_R_TEXT:
            // the right half wipes in first (x 256 to 128), then the left
            // (128 to 0), 8 px a frame, the star at the moving edge
            self->ext.stpopupj.timer += 8;
            prim = self->ext.stpopupj.firstTextPrim;
            h = self->ext.stpopupj.timer > 128 ? 0 : 1;
            if (h) {
                prim = prim->next->next;
            }
            for (i = 0; i < 2; i++) {
                prim->u0 -= 8;
                prim->u2 = prim->u0;
                prim->x0 -= 8;
                prim->x2 = prim->x0;
                starX = prim->x0;
                starY = prim->y0;
                prim = prim->next;
            }
            // the star only over the text: hidden until the wipe reaches
            // it, then it stops at its left end and fades there (retail's
            // one half spans the text alone; both halves drawn, it ran to
            // the screen's edge: 2026-12-13)
            prim = self->ext.stpopupj.firstStarPrim;
            prim->drawMode =
                starX > 256 - MOD_JPB_HEAD->margin
                    ? DRAW_HIDE
                    : DRAW_TRANSP | DRAW_TPAGE | DRAW_TPAGE2 | DRAW_COLORS;
            if (starX < MOD_JPB_HEAD->margin) {
                starX = MOD_JPB_HEAD->margin;
            }
            prim->next->x1 = starX;
            prim->next->y0 = starY;
            LOH(prim->next->tpage) -= 128;
            UnkPrimHelper(prim);
            if (!self->ext.stpopupj.firstTextPrim->u0) {
                self->step_s = JPB_R_OPEN;
            }
            break;
        case JPB_R_OPEN:
            // the line opens up and down to the whole 40 rows, a row every
            // other frame; the star fades
            prim = self->ext.stpopupj.firstStarPrim;
            PrimDecreaseBrightness(prim, 4);
            if (!(g_Timer % 2)) {
                prim = self->ext.stpopupj.firstTextPrim;
                for (h = 0; h < 4; h++, prim = prim->next) {
                    i = h & 1;
                    if (prim->y0 > i * 2 + TOP_Y) {
                        prim->v0--;
                        prim->v1 = prim->v0;
                        prim->y0--;
                        prim->y1 = prim->y0;
                    } else {
                        self->step_s = JPB_R_HOLD;
                    }
                    if (prim->y2 < i * 2 + BOTTOM_Y) {
                        prim->v2++;
                        prim->v3 = prim->v2;
                        prim->y2++;
                        prim->y3 = prim->y2;
                    }
                }
            }
            break;
        case JPB_R_HOLD:
            // held 196 frames (retail Japanese: 32), so the whole popup
            // lasts as long as the US one (~5.7 s: its 32-frame wait, fades,
            // 64-frame hold and 112-frame dissolve; 2026-12-14)
            self->step = JPB_SET_FLAG;
            self->ext.stpopupj.timer = 196;
            break;
        }
        break;

    case JPB_SET_FLAG:
        if (!--self->ext.stpopupj.timer) {
            g_CastleFlags[MOD_JPB_HEAD->flag] = 1;
            self->step_s = 0;
            self->step = JPB_WIPE_AWAY;
        }
        break;

    case JPB_WIPE_AWAY:
        // the box's right side moves left 4 px a frame, the text after it
        prim = self->ext.stpopupj.boxPrim;
        prim->x1 -= 4;
        boxRight = prim->x3 = prim->x1;
        prim = self->ext.stpopupj.firstTextPrim;
        // (cut at the box's edge: the right half reaches past it, retail's
        // one half stayed inside)
        for (i = 0; i < 4; i++, prim = prim->next) {
            if (prim->x1 > boxRight) {
                if (boxRight <= prim->x0) {
                    prim->drawMode = DRAW_HIDE;
                    continue;
                }
                prim->u1 -= prim->x1 - boxRight;
                prim->u3 = prim->u1;
                prim->x1 = boxRight;
                prim->x3 = prim->x1;
            }
        }
        prim = self->ext.stpopupj.boxPrim;
        if (prim->x0 > prim->x1) {
            DestroyEntity(self);
            return;
        }
        break;
    }
}
