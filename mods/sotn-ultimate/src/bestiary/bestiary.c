// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate: the pause menu Bestiary's screen. A port of Gerardo
// (aquagon)'s Bestiary (his fork's src/menu/bestiary.c): the Librarian's
// monster list as a pause menu screen, in the Saturn's order, with each
// defeated enemy's page (stats, elements, drops, the Librarian's picture
// and description). His screen, kept as he wrote it, apart from where it
// lives (see bestiary.h): read from the disc each time the Bestiary opens
// into the demo-key and save buffers (MOD_BEST_ADDR, idle while the pause
// menu is open), drawn in the Sound box's window, for every character.
// Built by mods/sotn-ultimate/tools/build_bestiary.sh against DRA's
// symbols, linked there, no .bss. The row, its input and the state kept
// between visits are the resident's (src/bestiary/bestiary_row.c).
#include <game.h>
#include <sfx.h>
#include <lba.h>
#include <disk.h>
#include "bestiary.h"

// DRA (as sysopt.c declares them: src/dra/menu.c)
extern MenuContext g_Menus[];
extern s32 D_8013784C; // 1 = grey text
void MenuDrawStr(const char* str, s32 x, s32 y, MenuContext* ctx);

void ModBestScreen(MenuContext* ctx, ModBestShared* sh);
// the header the resident reads (first in .text, at MOD_BEST_ADDR)
__asm__(".text\n"
        ".word " MOD_BEST_MAGIC_STR "\n"
        ".word ModBestScreen\n");

// the state the resident keeps (the window's owner, the list's cursor and top
// row between visits, the page)
static ModBestShared* g_BestSh = (void*)1;
#define g_BestOwn (g_BestSh->own)
#define g_BestPage (g_BestSh->page)
#define g_BestCur (g_BestSh->cur)
#define g_BestTop (g_BestSh->top)
#define MOD_LIB_NO_DESC // (read from LIB.BIN on the disc, below)
#include "../enemies/e_shop_mod_bestiary.h"

void func_800F8754(MenuContext* ctx, s32 x, s32 y);
void MenuFamiliarsDraw(MenuContext* ctx);
u16* func_80106A28(u32 arg0, u16 kind); // (a glyph: BestTextW)
void MenuDrawInt(s32 number, s32 x, s32 y, MenuContext* ctx);
void MenuDrawRect(MenuContext* ctx, s32 posX, s32 posY, s32 width, s32 height,
                  s32 r, s32 g, s32 b);
extern MenuNavigation g_MenuNavigation;
void MenuDrawImg(MenuContext* ctx, s32 x, s32 y, s32 w, u32 h, s32 u, s32 v,
                 s32 clut, s32 tpage, bool disableTexShade, s32 c);
void func_800F99B8(const char* str, u32 y, bool arg2);
extern u8* D_8013794C;
extern u8 D_801EC000[];
extern void (*g_CdCallbacks[])(void);
extern s32 g_Cd[]; // CdThing (src/dra/dra.h): [4] D_80137F70, [5] F74,
                   // [6] F78, [11] overlayBlockCount, [12] its last size
// LIB.BIN's description tables: their addresses in stlib.elf, -D'd by
// build_sysopt.sh (the RT two 0 when the build has no RT text):
// BEST_LIB_DESC D_us_80180FB4 (retail bits), BEST_LIB_DESC_S g_ModLibDesc
// (Saturn bits, the skull), BEST_LIB_DESC_P g_ModLibDescPsp (Maria with the
// PSP / JP dubs: the string), BEST_LIB_RT g_ModLibRtDesc, BEST_LIB_RT_S
// g_ModLibRtDescSat
#define BEST_X0 28 // the list's two columns
#define BEST_DX 172
#define BEST_Y0 60 // its first row
#define BEST_DY 12
#define BEST_ROWS 12 // rows shown
#define BEST_CELLS MOD_LIB_NUM_ENEMIES
#define BEST_LINES ((BEST_CELLS + 1) / 2)

static const char g_BestNone[] = _S("--------------");
static const char g_BestNo[] = _S("No.");
static const char* const g_BestLbl[] = {
    _S("LV"),         _S("HP"),      _S("Exp"),      _S("Drop Items"),
    _S("Strong VS."), _S("Immune"),  _S("Weak VS."), _S("Absorb"),
    _S("None"),       _S("????????")};
static const char g_BestEl[] = _S("HOLDRKFIRTHUICEH2OSTNPSNCURCUTHIT");
// their element bits (1 << n): HOLY DARK FIRE THUNDER ICE WATER STONE
// POISON CURSE CUT HIT
static const u8 g_BestElBit[] = {12, 11, 15, 14, 13, 10, 9, 7, 8, 6, 5};
// 1 from the Bestiary's opening to the next Familiars screen: the shared
// window is the Bestiary's while it closes (Triangle, or Start: the exit
// steps still draw it), so the Familiars screen is not drawn in it
static s32 g_BestLd = 0;      // its loading step (BestLoad)
static s32 g_BestIdle = 0;    // frames the list's cursor has rested
static s32 g_BestPicFor = -1; // the cell whose picture is in VRAM
static s32 g_BestPicLd = -1;  // the cell whose picture is being read
// a Bestiary read running (the resident holds Start back meanwhile)
#define BEST_BUSY (g_ModDub.bestBusy)
static s32 BestPicStart(s32 e);
// the description read (the end of g_Pix[2]: the picture fills 0x5800
// bytes from g_Pix[0], the two text lines are drawn from g_Pix[0])
#define g_BestDesc (g_Pix[2] + 0x1800)
#define BEST_DESC_LEN 128
#define BEST_PIC_REST 12 // frames on a cell before its picture is read
#define BEST_PIC_X 0x180
#define BEST_PIC_Y 0x80
// the page turn, as the Librarian's page (src/st/lib/e_shop.c
// func_us_801B8234 steps 2, 5 and 8: 16 frames on a quarter sine): the
// window's content narrows to its centre, the next page's description and
// picture are read while it is closed, then it widens again
#define BEST_TURN 16
static s32 g_BestTurn = 0;   // 1..BEST_TURN closing, more: closed,
                             // -BEST_TURN..-1 opening, 0 still
static s32 g_BestShowPg = 0; // what the window shows: 0 the list, 1 a page
static s32 g_BestShow = 0;   // (the page's cell)
static const u8 g_BestSin[BEST_TURN + 1] = {
    0, 13, 25, 37, 49, 60, 71, 81, 91, 99, 106, 113, 118, 122, 126, 127, 128};
static void BestTurnTo(s32 page) {
    g_BestPage = page;
    if (page) {
        g_BestLd = 1;
    }
    g_BestTurn = 1;
}
// the list's cursor and first row shown (loaded with the file)

// cell e: 0 blank, 1 not defeated yet, 2 defeated
static s32 BestSeen(s32 e) {
    s32 bit = g_ModLibBit[e];

    if (g_ModLibEnemy[bit] == 0xFFFF) {
        return 0;
    }
    if (bit == 0) { // the Prologue's Dracula: shown from the start (the
        return 2;   // retail sets its bit when the Librarian's list opens;
    } // Gerardo, 2026-12-04)
    // Richter (bit 139) and Maria (152): no fight for Richter / the Marias,
    // so shown from the start in their games
    if ((bit == 139 || bit == 152) && g_PlayableCharacter != PLAYER_ALUCARD) {
        return 2;
    }
    return (g_CastleFlags[(bit >> 3) + ENEMY_LIST_190] >> (bit & 7) & 1) + 1;
}

static void BestInput(void) {
    s32 cur = g_BestCur;
    u16 rep = g_pads[0].repeat;

    // (Circle too, as the pause menu's back: 2026-12-13)
    if (g_pads[0].tapped & (PAD_TRIANGLE | PAD_CIRCLE) && !BEST_BUSY) {
        // (the resident shuts the window and shows the main box once
        // Richter's / the Marias' menu code is read again: the list stays
        // up meanwhile, 2026-12-11)
        g_BestPage = 0;
        g_BestSh->left = 1;
        return;
    }
    if (g_pads[0].tapped & PAD_CROSS) {
        if (BestSeen(cur) == 2) {
            g_api.PlaySfx(SFX_UI_CONFIRM);
            BestTurnTo(1);
        } else {
            g_api.PlaySfx(SFX_UI_ERROR);
        }
        return;
    }
    if (rep & PAD_UP) {
        cur -= 2;
    } else if (rep & PAD_DOWN) {
        cur += 2;
    } else if (rep & (PAD_LEFT | PAD_RIGHT)) {
        cur ^= 1;
    } else if (rep & PAD_L1) {
        cur -= BEST_ROWS * 2;
    } else if (rep & PAD_R1) {
        cur += BEST_ROWS * 2;
    }
    if (cur < 0) {
        cur = g_BestCur & 1;
    }
    if (cur >= BEST_CELLS) {
        if (rep & (PAD_DOWN | PAD_R1)) {
            // the last row, same column (or the cell left of a blank one)
            cur = (BEST_LINES - 1) * 2 + (g_BestCur & 1);
            if (cur >= BEST_CELLS) {
                cur = BEST_CELLS - 1;
            }
        } else {
            cur = g_BestCur;
        }
    }
    if (cur != g_BestCur) {
        g_api.PlaySfx(SFX_UI_MOVE);
        g_BestCur = cur;
        g_BestIdle = 0;
    } else if (++g_BestIdle >= BEST_PIC_REST && g_BestPicFor != cur &&
               BestSeen(cur) == 2) {
        BestPicStart(cur); // (the page then shows it at once)
    }
}

#define BestLabel(n) (g_BestLbl[n])

// the descriptions: in this file (build_bestiary.sh makes best_desc.h from
// the built LIB.BIN: the Librarian's tables, and the retranslation's when
// the build has it), so a page shows its text at once, as the Librarian's
#include "best_desc.h"
static const u8* BestDescStr(s32 e) {
    s32 bit = LIB_BIT(e);
    s32 rt = BEST_RT() && BEST_HAVE_RT;

    if (!BEST_RT() && bit == MOD_LIB_DESC_PSP_BIT && MOD_PSP_DUB_ON()) {
        return g_BestTxt + BEST_DESC_PSP;
    }
    if (bit < MOD_LIB_RETAIL_ENEMIES) {
        return g_BestTxt + (rt ? g_BestRtRet[bit] : g_BestUsRet[bit]);
    }
    bit -= MOD_LIB_RETAIL_ENEMIES;
    return g_BestTxt +
           (rt && bit < BEST_N_RT_SAT ? g_BestRtSat[bit] : g_BestUsSat[bit]);
}

#define BestCdBusy() (g_CdStep != CdStep_None || g_IsUsingCd)

// DRA's CopyMonsterPreviewCallback (src/dra/cd.c), sending the picture to
// the menu's text page instead; puts DRA's back when done
static void (*g_BestPicOld)(void) = (void*)1;
static void BestPicCb(void) {
    s32* cd = g_Cd;
    s32 len = cd[11] ? 0x800 : cd[12];
    u8* d = g_Pix[0] + cd[5] * 0x800;
    u8* s = D_801EC000 + cd[4] * 0x800;

    while (len--) {
        *d++ = *s++;
    }
    cd[4] = (cd[4] + 1) & 7;
    cd[5]++;
    if (--cd[11] < 0 || (cd[11] == 0 && cd[12] == 0)) {
        LoadTPage((u_long*)g_Pix[0], 2, 0, BEST_PIC_X, BEST_PIC_Y, 0x60, 0x70);
        cd[6] = 1;
        g_CdCallbacks[CdCallback_Monster] = g_BestPicOld;
        CdDataCallback(NULL);
        g_BestPicFor = g_BestPicLd;
        BEST_BUSY = 0;
    }
}
// starts cell e's picture read (when the CD is free): 1 if it started
static s32 BestPicStart(s32 e) {
    if (BEST_BUSY || BestCdBusy()) {
        return 0;
    }
    g_BestPicOld = g_CdCallbacks[CdCallback_Monster];
    g_CdCallbacks[CdCallback_Monster] = BestPicCb;
    if (!g_api.LoadMonsterLibrarianPreview(LIB_PIC(e))) {
        g_CdCallbacks[CdCallback_Monster] = g_BestPicOld;
        return 0;
    }
    g_BestPicLd = e;
    g_BestPicFor = -1; // (the VRAM is being written)
    BEST_BUSY = 1;
    return 1;
}

// a line's width as func_800F99B8 draws it (bytes, 2 px each; up to end,
// or its 0), to wrap a line its 0x90 bytes would cut (2026-12-14:
// Dracula's one-line description)
#define BEST_LINE_W (0x90 - 6) // (the last glyph is drawn 6 bytes wide)
static s32 BestTextW(const u8* s, const u8* end) {
    s32 w = 0, i, j, cw, ch;
    u8* g;

    while (*s && s != end) {
        ch = *s++;
        if (ch >= 'a' && ch <= 'z') {
            ch += 0x8220;
        } else if (ch >= 'A' && ch <= 'Z') {
            ch += 0x821F;
        } else if (ch == ' ') {
            w += 3;
            continue;
        } else {
            ch = ch << 8 | *s++;
            if (ch == 0x8168) {
                s += 2;
            }
            if (ch == 0x8140) {
                w += 3;
                continue;
            }
        }
        g = (u8*)func_80106A28(ch, 0);
        for (j = 0; j < 6; j++) { // (its blank left columns are skipped)
            for (i = 0; i < 16 && !g[i * 6]; i++) {
            }
            if (i != 16) {
                break;
            }
            for (i = 0; i < 16; i++) {
                for (cw = 0; cw < 5; cw++) {
                    g[i * 6 + cw] = g[i * 6 + cw + 1];
                }
                g[i * 6 + 5] = 0;
            }
        }
        for (i = 0, cw = 0; i < 16 * 6; i++) {
            if (g[i] && cw < i % 6) {
                cw = i % 6;
            }
        }
        for (i = 0; i < 16 && !(g[i * 6 + cw] & 0xF0); i++) {
        }
        if (i != 16) {
            cw++;
        }
        if (cw < 6) {
            cw++;
        }
        w += cw;
    }
    return w;
}

static void BestLoad(s32 e) {
    const u8* t;
    u8* s;
    u8* p;
    u8* cut;
    s32 n, w, best, sc;

    switch (g_BestLd) {
    case 1:
        t = BestDescStr(e);
        for (n = 0; n < BEST_DESC_LEN - 1 && t[n]; n++) {
            g_BestDesc[n] = t[n];
        }
        g_BestDesc[n] = 0;
        g_BestLd = 5;
        // fall through
    case 5:
        if (BEST_BUSY) {
            break; // (a picture read is using g_Pix[0])
        }
        // the two lines: "@" ends the first
        for (s = g_BestDesc; *s && *s != '@'; s++) {
            if (*s >= 0x80) {
                s++; // (a Shift-JIS pair: its second byte may be 0x40)
            }
        }
        if (*s) {
            *s++ = 0;
        }
        // a first line too long: cut at a space (the one nearest its
        // middle with no second line, else the last that fits), the rest
        // starting the second line (built after the description)
        w = BestTextW(g_BestDesc, 0);
        if (w > BEST_LINE_W) {
            cut = 0;
            best = 0x7FFF;
            for (p = g_BestDesc; *p; p++) {
                if (*p >= 0x80) {
                    p++;
                } else if (*p == ' ' &&
                           (n = BestTextW(g_BestDesc, p)) <= BEST_LINE_W) {
                    sc = *s ? -n : 2 * n - w < 0 ? w - 2 * n : 2 * n - w;
                    if (sc <= best) {
                        best = sc;
                        cut = p;
                    }
                }
            }
            if (cut) {
                *cut++ = 0;
                p = g_BestDesc + BEST_DESC_LEN;
                while (*cut) {
                    *p++ = *cut++;
                }
                if (*s) {
                    *p++ = ' ';
                    while (*s) {
                        *p++ = *s++;
                    }
                }
                *p = 0;
                s = g_BestDesc + BEST_DESC_LEN;
            }
        }
        D_8013794C = g_Pix[0];
        func_800F99B8((const char*)g_BestDesc, 0x80, false);
        func_800F99B8((const char*)s, 0x81, false);
        g_BestLd = 6;
        break;
    case 6:
        if (g_BestPicFor == e) {
            g_BestLd = 8; // (read while the list's cursor rested on it)
        } else if (BestPicStart(e)) {
            g_BestLd = 7;
        }
        break;
    case 7:
        if (!BEST_BUSY) {
            g_BestLd = g_BestPicFor == e ? 8 : 6;
        }
        break;
    }
}

// a row of element names (Retrans: the patch's symbols, tiles
// MOD_RT_ICON_TILE0..), or "None"
// (our layout, 2026-12-11: two columns, x0 each; two names a row,
// 2026-12-14: four in a column ran into the next; four at most, Specter's)
static void BestElems(u16 m, s32 x0, s32 y, MenuContext* ctx) {
    char s[5];
    s32 i, k = 0, x = x0, rt = BEST_RT();
    const char* n = g_BestEl;

    if (!(m & ELEMENT_ALL)) {
        MenuDrawStr(BestLabel(8), x, y, ctx);
        return;
    }
    s[3] = 0xFF;
    s[4] = 0;
    for (i = 0; i < LEN(g_BestElBit); i++, n += 3) {
        if (m & (1 << g_BestElBit[i])) {
            s[0] = n[0];
            s[1] = n[1];
            s[2] = n[2];
            MenuDrawStr(s, x, y, ctx);
            x += rt ? 12 : 32;
            if (++k == 2) { // (a second row: two names a row, 2026-12-14)
                k = 0;
                x = x0;
                y += 12;
            }
        }
    }
}

// the prizes a drop can be (ids below 0x80): the Librarian's names
// (src/st/lib/e_shop.c D_us_8018181C) for the ones the enemies drop
// (money bags 2-11; 15, the Axe, dropped by the Axe Armors); others "None"
static const char* const g_BestPrize[] = {
    _S("$1"),   _S("$25"),  _S("$50"),   _S("$100"),  _S("$250"),
    _S("$400"), _S("$700"), _S("$1000"), _S("$2000"), _S("$5000")};

// a drop's name (src/st/lib/e_shop.c func_us_801B7C94)
static const char* BestItem(u16 id) {
    if (id < 0x80) {
        if (id >= 2 && id < 2 + LEN(g_BestPrize)) {
            return g_BestPrize[id - 2];
        }
        return id == 15 ? _S("Axe") : BestLabel(8); // None
    }
    id -= 0x80;
    if (id >= MOD_DROP_HAND_BASE) {
        return g_api.equipDefs[id - (MOD_DROP_HAND_BASE - NUM_HAND_ITEMS)].name;
    }
    if (id < NUM_HAND_ITEMS) {
        return g_api.equipDefs[id].name;
    }
    return g_api.accessoryDefs[id - NUM_HAND_ITEMS].name;
}

// the page's right half (x 128 to 352): its two columns, and a string
// centred in it (the menu font: 8 px a character)
#define BEST_COL(c) (140 + (c) * 112)
#define BEST_MID 240
static void BestCentre(const char* str, s32 y, MenuContext* ctx) {
    s32 n = 0;

    while ((u8)str[n] != 0xFF) { // (the menu font's end: its space is 0)
        n++;
    }
    MenuDrawStr(str, BEST_MID - n * 4, y, ctx);
}

static void BestPage(MenuContext* ctx) {
    s32 e = g_BestShow;
    s32 bit = LIB_BIT(e);
    EnemyDef* def = &g_api.enemyDefs[g_ModLibEnemy[bit]];
    s32 i;

    if (ctx->unk1C == 0 && !g_BestTurn) {
        // once the loads are done (they use DRA's state): back to the list,
        // or the previous / next defeated enemy (Left / Right, as the
        // Librarian's page), each with the page turn
        if (g_BestLd == 8) {
            if (g_pads[0].tapped & (PAD_TRIANGLE | PAD_CIRCLE)) {
                BestTurnTo(0);
                return;
            }
            i = g_pads[0].repeat & PAD_RIGHT  ? 1
                : g_pads[0].repeat & PAD_LEFT ? -1
                                              : 0;
            for (e += i; i && e >= 0 && e < BEST_CELLS; e += i) {
                if (BestSeen(e) == 2) {
                    g_api.PlaySfx(SFX_UI_MOVE);
                    g_BestCur = e;
                    BestTurnTo(1);
                    break;
                }
            }
            e = g_BestShow; // (this frame still draws the shown one)
        }
    }
    MenuDrawStr(def->name, 24, 36, ctx);
    MenuDrawStr(BestLabel(0), 28, 48, ctx); // LV
    if (e) {
        MenuDrawInt(def->level, 60, 48, ctx);
    } else {
        MenuDrawStr(BestLabel(9) + 6, 52, 48, ctx); // "??"
    }
    MenuDrawStr(BestLabel(1), 76, 48, ctx); // HP
    if (def->hitPoints > 9999) {
        MenuDrawStr(BestLabel(9) + 4, 100, 48, ctx); // "????"
    } else {
        MenuDrawInt(def->hitPoints, 124, 48, ctx);
    }
    MenuDrawStr(BestLabel(2), 148, 48, ctx); // Exp
    MenuDrawInt(def->exp, 204, 48, ctx);
    // (our layout, 2026-12-11) Strong VS. | Immune, Weak VS. |
    // Absorb in two columns, two rows of names under each; Drop Items and
    // the two drops centred under them
    for (i = 0; i < 4; i++) {
        MenuDrawStr(BestLabel(4 + i), BEST_COL(i & 1), 60 + (i >> 1) * 40, ctx);
    }
    BestElems(def->strengths, BEST_COL(0) + 8, 72, ctx);
    BestElems(def->immunes, BEST_COL(1) + 8, 72, ctx);
    BestElems(def->weaknesses, BEST_COL(0) + 8, 112, ctx);
    BestElems(def->absorbs, BEST_COL(1) + 8, 112, ctx);
    // the drops: Alucard's only (Richter / the Marias collect hearts and
    // money, nothing else; 2026-12-14)
    if (g_PlayableCharacter == PLAYER_ALUCARD) {
        BestCentre(BestLabel(3), 144, ctx); // Drop Items
        BestCentre(BestItem(def->uncommonItemId), 156, ctx);
        if ((g_CastleFlags[(bit >> 3) + ENEMY_LIST_RAREDROP_1B0] &
             (1 << (bit & 7))) ||
            !def->rareItemId) {
            BestCentre(BestItem(def->rareItemId), 168, ctx);
        } else {
            BestCentre(BestLabel(9), 168, ctx);
        }
    }
    if (g_BestTurn <= 0 && g_BestLd >= 6) {
        // the description (as the info bar: 3 sprites of the 296 px lines)
        for (i = 0; i < 6; i++) {
            MenuDrawImg(ctx, 24 + (i % 3) * 128, 188 + (i / 3) * 16,
                        i % 3 == 2 ? 40 : 128, 16, (i % 3 & 1) << 7,
                        48 + (i / 3) * 16, 0x1A1, (i % 3) / 2 + 6, 1, 0);
        }
    }
    if (g_BestTurn <= 0 && g_BestLd == 8) {
        MenuDrawImg(ctx, 24, 60, 96, 112, 0, BEST_PIC_Y, 0, 0x100 | 6, 1, 0);
    }
}

static void BestScreen(MenuContext* ctx) {
    MenuContext t = *ctx;
    s32 i, e, x, y, bit, r, n;

    D_8013784C = 0;
    if (ctx->unk1C == 0 && g_BestPage) {
        BestLoad(g_BestCur); // (also while the page is closed)
    }
    if (g_BestTurn > BEST_TURN) {
        // closed: opens on the next one once it is loaded
        if (!g_BestPage || g_BestLd == 8) {
            g_BestShowPg = g_BestPage;
            g_BestShow = g_BestCur;
            g_BestTurn = -BEST_TURN;
        }
    } else if (g_BestTurn) {
        g_BestTurn++;
    }
    n = g_BestTurn > BEST_TURN ? 0
        : g_BestTurn > 0       ? BEST_TURN - g_BestTurn
        : g_BestTurn < 0       ? BEST_TURN + g_BestTurn
                               : BEST_TURN;
    if (n < BEST_TURN) {
        // the content's width, about the window's centre, and its two edges
        r = ctx->unk1.w * g_BestSin[n] >> 7;
        t.unk1.x += (ctx->unk1.w - r) / 2;
        t.unk1.w = r;
        for (i = 0; i < 2; i++) {
            MenuDrawRect(ctx, t.unk1.x + (i ? r - 1 : 0), ctx->unk1.y + 4, 1,
                         ctx->unk1.h - 8, 0x80, 0x80, 0x80);
        }
    }
    MenuDrawStr(g_BestNo, 284, 36, &t);
    MenuDrawInt((g_BestShowPg ? g_BestShow : g_BestCur) + 1, 332, 36, &t);
    if (g_BestShowPg) {
        BestPage(&t);
        return;
    }
    if (ctx->unk1C == 0 && !g_BestTurn) {
        BestInput(); // (fully open)
    }
    MenuDrawStr(g_BestName, 180 - BEST_NAME_W / 2, 36, &t);
    // the rows shown follow the cursor (moved by the list, or by a page's
    // Left / Right)
    r = g_BestCur / 2;
    if (r < g_BestTop) {
        g_BestTop = r;
    }
    if (r >= g_BestTop + BEST_ROWS) {
        g_BestTop = r - BEST_ROWS + 1;
    }
    for (i = 0; i < BEST_ROWS * 2; i++) {
        e = g_BestTop * 2 + i;
        if (e >= BEST_CELLS) {
            break;
        }
        x = BEST_X0 + (i & 1) * BEST_DX;
        y = BEST_Y0 + (i / 2) * BEST_DY;
        bit = BestSeen(e);
        if (!bit) {
            continue;
        }
        MenuDrawStr(
            bit == 2 ? g_api.enemyDefs[g_ModLibEnemy[g_ModLibBit[e]]].name
                     : g_BestNone,
            x, y, &t);
        if (e == g_BestCur) {
            r = g_Timer & 0x20 ? 0x40 + (g_Timer & 0x1F)
                               : 0x5F - (g_Timer & 0x1F);
            MenuDrawRect(&t, x - 4, y - 2, BEST_DX - 8, BEST_DY, r, 0, 0);
        }
    }
}

void ModBestScreen(MenuContext* ctx, ModBestShared* sh) {
    g_BestSh = sh;
    if (sh->fresh) {
        sh->fresh = 0;
        g_BestPicFor = -1;
        g_BestIdle = 0;
        g_BestTurn = 0;
        g_BestShowPg = g_BestPage;
        g_BestShow = g_BestCur;
        if (g_BestPage) {
            g_BestLd = 1;
        }
    }
    BestScreen(ctx);
}
