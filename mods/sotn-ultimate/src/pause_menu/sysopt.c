// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn port mod: the pause menu System screen's "Extra settings" row
// (Alucard games). X opens a popup to its right, in the retail Sound box's
// window (MENU_DG_CFG_SOUND, resized while it is ours), with the Player
// Select's four Alucard options (Boss Richter, Boss Maria, Balance, Dub),
// Rumble (when the resident module reads the pad: MOD_RES_HAS_PAD) and the
// Ultimate balance's Minimap: Up / Down pick one, Left / Right (or
// X) change it (the flags byte, game_mod.h MOD_STATUS_FLAGS, and the
// Ultimate options, MOD_ULT_FLAGS), Triangle / Circle close it. A boss
// option is greyed and locked while that boss is alive. With the Ultimate
// balance a second row follows, Minimap: its own popup (On / Off, Position,
// Border colours; game_mod.h MOD_ULT_MAP_*), in the same window. While the
// box is up (opening, open, closing) it owns the pad: the System list sees
// no input.
//
// DRA has no room for this: it follows Alucard's sprites in BIN/ARC_F2.BIN
// (retail ARC_F.BIN + this code at file offset 0x31BF0 = MOD_SYSOPT_ADDR
// 0x8016DBF0; a new file at the disc's end, loaded by src/dra/cd.c
// g_LbaBinAlucard in Alucard games only, up to the familiar overlay at
// 0x80170000). Built against the built DRA's addresses by
// mods/sotn-ultimate/tools/build_sysopt.sh (at most 0x34000 - 0x31BF0 = 9232
// bytes).
//
// DRA calls in through three stubs in its data (src/config_us.h), which
// check MOD_SYSOPT_MAGIC first: in Richter / Maria games their player file
// sits here instead, and the stubs call the retail functions:
//   ModSysOptBox   for MenuSystemDraw's cursor box (func_800F5E68),
//   ModSysOptInput for MENU_STEP_SYSTEM's MenuHandleCursorInput,
//   ModSysOptSound for MenuDraw's MenuSoundConfigDraw (the popup's window).
// The row's info bar text is this code's header (menu.c D_800A2D48[7]).
#include <game.h>
#include <sfx.h>
#include <lba.h>
#include <disk.h>

#ifndef OFF_BIN_ALK_PSP
#define OFF_BIN_ALK_PSP 0 // (the first compile, as in src/dra/cd.c)
#endif
#ifndef OFF_BIN_JP_SD
#define OFF_BIN_JP_SD 0
#endif

// DRA (src/dra/dra.h, menu.h, menu.c, cd.c)
typedef struct {
    s32 loc;
    s32 cb;
    s32 size;
    u8 vabId;
    u8 unkD;
    u8 nextCdFileType;
    u8 unkF;
} CdFile;
typedef struct {
    s16 cursorX;
    s16 cursorY;
    u16 cursorW;
    u16 cursorH;
    s32 otIdx;
} MenuContextInit;
#define MENU_DG_SETTINGS 7
#define MENU_DG_CFG_SOUND 11
#define MENU_STEP_SYSTEM 0x101
#define MOD_STEP_BOX 0x10F // (no MenuHandle case: menu.h ends at 0x107)
extern MenuContext g_Menus[];
extern MenuContextInit g_MenuInit[];
extern CdFile g_LbaSdAlkVh;
extern CdFile g_LbaSdAlkVb;
extern s32 D_8013784C; // menu.c: 1 = grey text
extern s32 D_801375C8; // 5087C.c: the familiar's song (func_800F2860)
void func_800F5E68(MenuContext* ctx, s32 cursorIdx, s32 x, s32 y, s32 w, s32 h,
                   s32 yGap, s32 bColorMode);
void MenuDrawStr(const char* str, s32 x, s32 y, MenuContext* ctx);
void MenuHandleCursorInput(s32* nav, u8 nOptions, u32 type);
void MenuSoundConfigDraw(MenuContext* ctx);
void SsUtAllKeyOff(short mode); // (main SDK)

void ModSysOptBox(MenuContext* ctx, s32 cursorIdx, s32 x, s32 y, s32 w, s32 h,
                  s32 yGap, s32 bColorMode);
void ModSysOptInput(s32* nav, u8 nOptions, u32 type);
void ModSysOptSound(MenuContext* ctx);

// the header the stubs read (first in .text, at MOD_SYSOPT_ADDR): the
// magic, the three entries, then the info bar text (MOD_SYSOPT_BAR_TEXT;
// the info bar reads an ASCII comma as a Shift-JIS lead byte: the
// full-width comma 81 43 instead)
__asm__(".text\n"
        ".word " MOD_SYSOPT_MAGIC_STR "\n"
        ".word ModSysOptBox\n"
        ".word ModSysOptInput\n"
        ".word ModSysOptSound\n"
        ".asciz \"Game balance and boss versions\"\n"
        // (room for the longest of SysOptBarText's four, the Minimap's 38
        // bytes and its 0: this one's 31 and 9 more)
        ".space 9\n"
        ".align 2\n"
        // MOD_SYSOPT_EXIT: the Exit row's question (exit_ask.h)
        ".word ModExitAskDraw\n"
        ".word ModExitAskPad\n");

// (after the header: it must stay first in the file)
#include "exit_ask.h" // (the Exit row's question)

#define ROW 6             // the row, after the retail six (16 px apart: y 0x90)
#define VOI_ROW (ROW + 1) // Voices (Dub, Missing lines, Subtitles)
#define MAP_ROW (ROW + 2) // the Minimap's, with the Ultimate balance
#define MUS_ROW (ROW + 3) // the Music's, with the Ultimate balance
// (the list starts at MOD_SYS_Y, a row above retail's 0x30: DRA's
// MenuSystemDraw draws the retail six there)
// the ones shown, and the popup's row r's option (SysRows, below: as
// functions, the checks inline at every use ran the file out of room)
static s32 PopRows(void);
#define MAP_ROWS 5 // the Minimap popup's
#define MUS_ROWS 2 // the Music popup's
// the popup's window, either popup (the Sound box's is 172, 112, 57, 32;
// the info bar starts at 193)
#define POP_X 156
#define POP_W 200 // (room for "Bot. right" after the labels)
// (the rows: the resident's table, src/pause_menu/options.c; PT-BR's
// Language row after the Extra settings ones)
#if defined(MOD_PTBR)
#define LANG MOD_RES->optRows(0)
#define POP_ROWS_OF(kind) (MOD_RES->optRows(kind) + !(kind))
#else
#define POP_ROWS_OF(kind) MOD_RES->optRows(kind)
#endif
#define POP_ROWS PopRows()
#define KIND_ROWS (g_PopKind == 2 ? MUS_ROWS : MAP_ROWS)
#define POP_H (POP_ROWS * 16)
#define POP_Y (188 - POP_H) // (both end at 188)
#define VALUE_DX 112

#if defined(MOD_PTBR)
#include "mod_ptbr_sysopt.h"
#define SYSOPT_NAME()                                                          \
    (MOD_PTBR_TEXT_PT() ? g_ModPtbrSysOptName : _S("Extra settings"))
#else
#define SYSOPT_NAME() _S("Extra settings")
#endif
// which popup is up: 0 Extra settings, OPT_VOICES, 1 Minimap, 2 Music
static s32 g_PopKind = 0;
// the kind each of our rows opens
static const s16 g_RowKind[] = {0, OPT_VOICES, 1, 2};

// the Minimap and Music rows are on the System screen with Alucard's
// Ultimate balance
#define MAP_ROW_SHOWN() (!MOD_PS1_BALANCE() && (MOD_ULT_FLAGS & MOD_ULT_ON))

static s32 PopRows(void) { return POP_ROWS_OF(g_PopKind); }

// the info bar's text for our rows: written over the header's (menu.c's
// D_800A2D48[7] and [8] both point at it), as the cursor moves (full-width
// comma 81 43 and slash 81 5E: the info bar reads ASCII ones as Shift-JIS)
static const char g_SysOptBar[4][40] = {
    "Game balance and boss versions", "Dub\201\103 missing lines and subtitles",
    "Minimap on\201\136off\201\103 position and border",
    "Reverse castle and save room music"};
void func_800F99B8(const char* str, u32 y, bool arg2); // the bar's text
void func_800F9808(u32 y);                             // its clear
// the bar while the Extra settings box is up: the Screen row's hint
// (resident optScreen) or the box's own text, rendered only on a change
// (-1: rendered by the System list)
static s32 g_SysOptHint = -1;
static void SysOptHint(void) {
    s32 on = !g_PopKind && MOD_RES->optScreen;

    if (on != g_SysOptHint) {
        g_SysOptHint = on;
        func_800F9808(2);
        func_800F99B8(on ? MOD_SCREEN_HINT : g_SysOptBar[0], 2, false);
    }
}
static void SysOptBarText(s32 i) {
    char* d = (char*)MOD_SYSOPT_BAR_TEXT;
    const char* s = g_SysOptBar[i];

    while ((*d++ = *s++)) {
    }
}

// the popup's cursor (loaded with the file: 0 after each game load)
static s32 g_PopRow = 0;
// the System list's row: the menu's cursorSettings stops at the Voices
// row, because MENU_STEP_SYSTEM shows the info bar's text from
// D_800A2D48[cursorSettings + 1] (src/dra/menu.c), whose last entry is the
// Voices row's (both of our entries point at the text SysOptBarText
// writes); on the Minimap and Music rows it is kept here
static s32 g_SysRow = 0;
#define SYS_ROW(cur) ((cur) == VOI_ROW && g_SysRow > VOI_ROW ? g_SysRow : (cur))
// a Dub change made since the current stage's bank was loaded: 1 + the dub
// bits it was loaded with (0: none). Kept until the bank is reloaded
static s32 g_StageDubOld = 0;
#define DUB_BITS (MOD_FLAG_PS1_DUB | MOD_FLAG_JP_DUB)

// The popup is the Sound box's window with our size (MenuContext.unk1C:
// 2 hidden, 3 opening, 0 open, 1 closing) while the menu is in
// MOD_STEP_BOX (from X on the row until the closing animation's end)
//
// closed at once, the Sound box's own window again (also when the System
// screen is left with the box still up: Start, or any other way)
static void PopReset(MenuContext* pop) {
    MenuContextInit* init = &g_MenuInit[MENU_DG_CFG_SOUND];

    pop->unk1C = 2;
    pop->cursorX = init->cursorX;
    pop->cursorY = init->cursorY;
    pop->cursorW = init->cursorW;
    pop->cursorH = init->cursorH;
}

// Alucard's grunt bank (vab 1: VAB/SD_ALK, BIN/ALK_PSP.BIN or the JP dub's
// copy in BIN/JP_SD.BIN, all laid out alike) is loaded with his player file
// only (src/dra/cd.c's CdFile_AlucardPrg branch, which sets
// g_LbaSdAlkVh/Vb.loc: so .loc is the bank loaded). After a Dub change, load
// the new one as that chain does (CdFile_4: the VH, then the VB), once the CD
// is idle. The current stage's bank (vab 3: boss / enemy voices) follows
// right after in the same CD chain (g_LbaSdAlkVh.nextCdFileType =
// CdFile_StageSfx, g_LoadOvlIdx = g_StageId: UpdateCd's pre-hook picks the
// PSP / JP / retail bank as on a stage load), all voices keyed off first
// (the pause already keyed off and saved the held 20-23 pairs and the
// scripts; they key on again through the new VAB header on unpause). The
// link is cleared below once the chain moved on, and by cd.c's
// CdFile_AlucardPrg branch at every game load. The menu has stopped the
// music; its exit waits for the whole chain (g_IsUsingCd); nothing plays
// from vab 1 / 3 while it is open. Castle Center keeps its bank until the
// next area load (its bank goes with the CEN / CENP overlay loaded, which
// Boss Maria may have changed since)
static void SysOptBanks(void) {
    s32 off = MOD_JP_DUB_ON() && OFF_BIN_JP_SD ? OFF_BIN_JP_SD - 0x610D
              : MOD_PSP_DUB_ON()               ? OFF_BIN_ALK_PSP - 0x610D
                                               : 0;
    s32 stage =
        g_StageDubOld && (g_StageDubOld - 1) != (MOD_STATUS_FLAGS & DUB_BITS) &&
        g_StageId != STAGE_CEN;

    if (g_LbaSdAlkVh.nextCdFileType != CdFile_NoNext &&
        g_LoadFile != CdFile_4) {
        g_LbaSdAlkVh.nextCdFileType = CdFile_NoNext; // (the chain moved on)
    }
    if (!OFF_BIN_ALK_PSP || g_CdStep != CdStep_None || g_IsUsingCd) {
        return;
    }
    if (g_LbaSdAlkVh.loc != 0x610D + off) {
        g_LbaSdAlkVh.loc = 0x610D + off;
        g_LbaSdAlkVb.loc = 0x6110 + off;
        g_LoadFile = CdFile_4;
        if (stage) {
            g_LbaSdAlkVh.nextCdFileType = CdFile_StageSfx;
        }
    } else if (stage) {
        g_LoadFile = CdFile_StageSfx;
    } else {
        g_StageDubOld = 0; // (changed back)
        return;
    }
    if (stage) {
        SsUtAllKeyOff(0);
        g_LoadOvlIdx = g_StageId;
    }
    g_StageDubOld = 0;
    g_CdStep = CdStep_LoadInit;
}

#if defined(MOD_PTBR)
static void SysOptLang(void) {
    if (MOD_PTBR_BLOB[1] != MOD_PTBR_MAGIC) {
        g_api.PlaySfx(SFX_UI_ERROR);
        return;
    }
    MOD_PTBR_BLOB[2] ^= 1;
    g_api.PlaySfx(SFX_UI_MOVE);
    (*(void (**)(s32))MOD_PTBR_CODE)(1);
}
#endif

// The box's input, while g_MenuStep is MOD_STEP_BOX: only when it is fully
// open (Up / Down pick, Left / Right / X change, Triangle / Circle close)
static void PopInput(MenuContext* pop) {
    s32 i;
    s32 old = MOD_STATUS_FLAGS & DUB_BITS;

    // (the rows shown follow the Balance: Item pause with Ultimate only)
    if (g_PopRow >= POP_ROWS) {
        g_PopRow = POP_ROWS - 1;
    }
    pop->cursorY = POP_Y;
    pop->cursorH = POP_H;
    MenuHandleCursorInput(&g_PopRow, POP_ROWS, 0); // Up / Down, wraps
    // X steps on as Right does
    if (g_pads[0].tapped & PAD_CROSS) {
        g_pads[0].repeat |= PAD_RIGHT;
    }
#if defined(MOD_PTBR)
    if (!g_PopKind && g_PopRow == LANG) {
        if (g_pads[0].repeat & (PAD_LEFT | PAD_RIGHT)) {
            SysOptLang();
        }
    } else
#endif
    {
        // the rows: the resident's table, shared with Richter's / the
        // Marias' menu (src/pause_menu/options.c); its locks (the bosses,
        // Castle Center) are its own
        i = MOD_RES->optInput(g_PopKind, g_PopRow, 0);
        if (i == OPT_X_DUB && !g_StageDubOld) {
            // the stage's bank was loaded with these
            g_StageDubOld = 1 + old;
        }
        if (i == OPT_X_DUB || i == OPT_X_FILL) {
            // the familiar's bank has the dub's voices too (Missing
            // lines: the Pixie's and the Nose Demon's): the menu's
            // exit reloads it as when another one is chosen
            // (CdFile_ServantChr; it is summoned again)
            g_ServantLoaded = 0;
            // ...and if she is singing, her song is cut: left running,
            // its end restarts the stage music while the new summon's
            // greeting waits for silence with the pause off (forever),
            // and the menu's exit would resume the song (the XA it
            // saved). Instead the exit resumes nothing (stopMusicFlag)
            // and the engine's first frame starts the stage music
            // (5087C.c: D_8006BB00 back to 0 with stopMusicFlag set),
            // before the greeting saves it and plays
            if (D_801375C8) {
                D_801375C8 = 0;
                stopMusicFlag = 1;
                D_8006BB00 = 1;
            }
        }
        // the PS1 balance has no third hand: its item back to the
        // inventory
        if (i >= 0 && MOD_PS1_BALANCE() && MOD_HOLDER_ITEM) {
            g_api.AddToInventory(MOD_HOLDER_ITEM, EQUIP_HAND);
            MOD_HOLDER_ITEM = 0;
        }
    }
    // Triangle / Circle close it as the Sound box closes (MenuHide)
    if (g_pads[0].tapped & (PAD_TRIANGLE | PAD_CIRCLE)) {
        g_api.PlaySfx(SFX_UI_CONFIRM);
        pop->unk1C = 1;
        pop->unk1D = 0;
    }
}

// MenuSystemDraw's cursor box: runs every frame the System window is drawn
// (the System list, the box, and the menu's closing fade). While the box is
// up the menu is in MOD_STEP_BOX, a step MenuHandle has no case for (as
// MENU_STEP_SYSTEM_SOUND is for the Sound box): the System list takes no
// input, and the info bar is not drawn again every frame (MENU_STEP_SYSTEM
// re-renders it with the BIOS font each frame: with the box's text on top
// that ran past one frame, 30 fps), so the bar keeps its text as during
// Sound. The box's own input is handled here
void ModSysOptBox(MenuContext* ctx, s32 cursorIdx, s32 x, s32 y, s32 w, s32 h,
                  s32 yGap, s32 bColorMode) {
    MenuContext* pop = &g_Menus[MENU_DG_CFG_SOUND];

    if (g_MenuStep == MOD_STEP_BOX) {
        if (pop->cursorW != POP_W || pop->unk1C == 2) {
            PopReset(pop); // closed: back to the System list
            g_MenuStep = MENU_STEP_SYSTEM;
        } else if (pop->unk1C == 0) {
            PopInput(pop);
            SysOptHint();
        }
    } else {
        g_SysOptHint = -1;
        MOD_RES->optScreen = 0; // (as it opens: not the last box's)
        if (pop->cursorW == POP_W) {
            PopReset(pop); // the menu left the box some other way (Start)
        }
        // the choice is final (the box closed, or the System screen or the
        // menu is closing, Start included): the banks follow
        SysOptBanks();
    }
    // (the box 2 px above the first row)
    func_800F5E68(
        ctx, SYS_ROW(cursorIdx), x, MOD_SYS_Y - 2, w, h, yGap, bColorMode);
    y = MOD_SYS_Y + ROW * 0x10;
    MenuDrawStr(SYSOPT_NAME(), 0x20, y, ctx);
    MenuDrawStr(_S("Voices"), 0x20, y + 0x10, ctx);
    if (MAP_ROW_SHOWN()) {
        MenuDrawStr(_S("Minimap"), 0x20, y + 0x20, ctx);
        MenuDrawStr(_S("Music"), 0x20, y + 0x30, ctx);
    }
}

void ModSysOptSound(MenuContext* ctx) {
    s32 x = ctx->cursorX + 4;
    s32 y = ctx->cursorY + 4;

    if (ctx->cursorW != POP_W) {
        MenuSoundConfigDraw(ctx);
        return;
    }
    // only while the box's step is the menu's (else an orphan: reset)
    if (g_MenuStep != MOD_STEP_BOX) {
        PopReset(ctx);
        return;
    }
    // the rows: the resident's table (src/pause_menu/options.c)
    MOD_RES->optDraw(ctx, g_PopKind, g_PopRow, POP_W, 0);
#if defined(MOD_PTBR)
    if (!g_PopKind) {
        y += LANG * 16;
        MenuDrawStr(MOD_PTBR_TEXT_PT() ? g_ModPtbrLangLabel : _S("Language"), x,
                    y, ctx);
        MenuDrawStr(
            g_ModPtbrLangName[MOD_PTBR_BLOB[2] != 0], x + VALUE_DX, y, ctx);
    }
#endif
}

// MENU_STEP_SYSTEM's cursor input: the list's 8 rows (10 with the Minimap
// and Music rows); X on "Extra settings", "Voices", "Minimap" or "Music"
// opens its box
// (as MenuShow does
// for Sound) and enters MOD_STEP_BOX. Its tap is consumed (MENU_STEP_SYSTEM
// would buzz). The info bar text follows our rows (it is shown after this)
void ModSysOptInput(s32* nav, u8 nOptions, u32 type) {
    MenuContext* pop = &g_Menus[MENU_DG_CFG_SOUND];
    s32 last = MAP_ROW_SHOWN() ? MUS_ROW : VOI_ROW;
    s32 row = SYS_ROW(*nav);

    if (row > last) {
        row = last; // (an older save's row, or the Minimap row gone)
    }
    MenuHandleCursorInput(&row, last + 1, type);
    g_SysRow = row;
    *nav = row > VOI_ROW ? VOI_ROW : row;
    SysOptBarText(row >= ROW ? row - ROW : 0);
    if (row >= ROW && (g_pads[0].tapped & PAD_CROSS)) {
        g_PopKind = g_RowKind[row - ROW];
        g_PopRow = 0;
        pop->cursorX = POP_X;
        pop->cursorY = POP_Y;
        pop->cursorW = POP_W;
        pop->cursorH = POP_H;
        pop->unk1C = 3;
        pop->unk1D = 0;
        g_MenuStep = MOD_STEP_BOX;
        g_api.PlaySfx(SFX_UI_CONFIRM);
        g_pads[0].tapped = 0;
        g_pads[0].repeat = 0;
    }
}
