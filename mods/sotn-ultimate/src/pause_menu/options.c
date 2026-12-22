// SPDX-License-Identifier: AGPL-3.0-or-later
// Links into: the resident module (mods/sotn-ultimate/tools/build_resident.sh).
// Called by both pause menus through the module's header (ModResHeader
// optRows / optDraw / optInput): Alucard's System screen
// (src/pause_menu/sysopt.c) and Richter's / the Marias'
// (src/pause_menu/charmenu.c).
//
// SOTN Ultimate: the pause menus' option popups, one table for every
// character (2026-12-07: "one file both pause menus draw from").
//   kind 0, Extra settings: the rows below, each shown to the characters it
//     belongs to (one order for all: Rumble last; the Ultimate-only rows
//     hidden on Classic, every character; 2026-12-07);
//   kind 1, Minimap: On / Off, Position, Frame, Color, Dot;
//   kind 2, Music: Reverse OST, Save music;
//   kind OPT_VOICES (F_VOICE), Voices: the Extra settings table's F_VOICE
//     rows (Dub, Missing lines, Subtitles), which kind 0 leaves out: Extra
//     settings overflowed the panel with 11 rows.
// The menus keep their windows, cursors and their own side effects (the
// banks after a Dub change, Richter's / the Marias' Balance and costume
// swaps, PT-BR's Language row): optInput tells them which row changed.
#include <game.h>

// DRA (src/dra/menu.c)
void MenuDrawStr(const char* str, s32 x, s32 y, MenuContext* ctx);
void MenuHandleCursorInput(s32* nav, u8 nOptions, u32 type);
void func_800F5E68(MenuContext* ctx, s32 cursorIdx, s32 x, s32 y, s32 w, s32 h,
                   s32 yGap, s32 bColorMode);
extern s32 D_8013784C;                       // menu.c: 1 = grey text
const char* ModResFrameName(s32 row, s32 v); // src/minimap/minimap.c
void PlaySfx(s16 sfxId);                     // DRA
void ModResLevels(void);                     // src/progression/vessel.c

#define VALUE_DX 112
#define SFX_UI_MOVE 0x67B
#define SFX_UI_ERROR 0x686

static const char g_NOff[] = _S("Off");
static const char g_NOn[] = _S("On");
static const char g_NPs1[] = _S("PS1");
static const char g_NSaturn[] = _S("Saturn");
static const char g_NPsp[] = _S("PSP");
static const char g_NJp[] = _S("JP");
static const char g_NUltimate[] = _S("Ultimate");
static const char g_NOriginal[] = _S("Original");
static const char g_NClassic[] = _S("Classic");
static const char g_LBalance[] = _S("Balance");
static const char g_LDub[] = _S("Dub");

// ---------------------------------------------------------------------------
// kind 0: Extra settings. A row is a field of the options word
// (MOD_STATUS_FLAGS | MOD_ULT_FLAGS << 8 | MOD_ULT_FLAGS2 << 16 |
// MOD_ULT_FLAGS3 << 24) with its values and names (g_XVal / g_XName from
// first): the choice shown is the one whose value the field holds (else
// the first)
#define ULT(b) ((b) << 8)
#define ULT2(b) ((b) << 16)
#define ULT3(b) ((b) << 24)
#define WHO_A 1 // Alucard
#define WHO_R 2 // Richter
#define WHO_M 4 // the Marias
// flags
#define F_ULT 0x01     // shown with the Ultimate balance only
#define F_PS1DUB 0x02  // shown with the PS1 dub only
#define F_PAD 0x04     // shown when the module reads the pad
#define F_MENU 0x08    // the menu changes it (optInput returns OPT_MENU | id)
#define F_CEN 0x10     // locked in Castle Center (its bank goes with CEN)
#define F_BOSS_R 0x20  // locked while boss Richter is alive / in his room
#define F_BOSS_M 0x40  // locked while boss Maria is alive / in her area
#define F_COSTUME 0x80 // Richter's costume (g_Status.D_80097C40, no flag)
#define F_SCREEN 0x100 // the player chose the Screen (MOD_ULT_SCREEN_SET)
#define F_LEVELS 0x200 // through ModResLevels (it moves the HP)
// in the Voices popup, not Extra settings: that popup's kind is this value
// (resident.h OPT_VOICES)
#define F_VOICE 0x400
typedef struct {
    const char* label;
    u32 mask;
    u16 flags;
    u8 who, n, first;
} ModXRow;

static const u32 g_XVal[] = {
    MOD_FLAG_PS1_BALANCE,
    0,
    ULT(MOD_ULT_ON), // 0 Alucard's Balance
    MOD_FLAG_PS1_BALANCE,
    0, // 3 theirs: Classic, Ultimate
    0,
    MOD_FLAG_BOSS_RIC_SATURN, // 5 Boss Richter
    0,
    MOD_FLAG_MARIA_BOSS_PSP, // 7 Boss Maria
    0,
    1, // 9 Richter's costume
    0,
    MOD_FLAG_MARIA_PSP, // 11 the Maria version
    0,
    MOD_FLAG_PS1_DUB,
    MOD_FLAG_JP_DUB, // 13 Dub
    0,
    MOD_FLAG_JP_DUB, // 16 a Maria's Dub
    0,
    ULT2(MOD_ULT_FILL_JP), // 18 Missing lines
    0,
    ULT2(MOD_ULT_LEVELS_OFF), // 20 Levels
    0,
    ULT2(MOD_ULT_ITEM_PAUSE_ON), // 22 Item pause
    0,
    ULT3(MOD_ULT_ROOM_COLORS_OFF), // 24 Room colors
    0,
    ULT3(MOD_ULT_PS1_WEAPONS), // 26 Weapons
    0,
    ULT3(MOD_ULT_FULL_SCREEN), // 28 Screen
    0,
    ULT2(MOD_ULT_RUMBLE_OFF), // 30 Rumble
    0,
    ULT3(MOD_ULT_SUBS_OFF), // 32 Subtitles
};
static const char* const g_XName[] = {
    g_NPs1,        g_NSaturn,      g_NUltimate, // 0
    g_NClassic,    g_NUltimate,                 // 3
    g_NPs1,        g_NSaturn,                   // 5
    g_NSaturn,     g_NPsp,                      // 7
    g_NPs1,        g_NSaturn,                   // 9
    g_NSaturn,     g_NPsp,                      // 11
    g_NPsp,        g_NPs1,         g_NJp,       // 13
    g_NPsp,        g_NJp,                       // 16
    _S("English"), _S("Japanese"),              // 18
    g_NOn,         g_NOff,                      // 20
    g_NOff,        g_NOn,                       // 22
    g_NOn,         g_NOff,                      // 24
    g_NSaturn,     g_NPs1,                      // 26
    g_NClassic,    _S("Full"),                  // 28
    g_NOn,         g_NOff,                      // 30
    g_NOn,         g_NOff,                      // 32
};
#define DUB_BITS (MOD_FLAG_PS1_DUB | MOD_FLAG_JP_DUB)
// the rows, in the popup's order (ids: OPT_X_* in include/mod/resident.h)
static const ModXRow g_XRows[] = {
    {g_LBalance, MOD_FLAG_PS1_BALANCE | ULT(MOD_ULT_ON), 0, WHO_A, 3, 0},
    // theirs: the menu's PopBalance (its Classic locks, the records)
    {g_LBalance, MOD_FLAG_PS1_BALANCE, F_MENU, WHO_R | WHO_M, 2, 3},
    {_S("Boss Richter"), MOD_FLAG_BOSS_RIC_SATURN, F_BOSS_R, WHO_A, 2, 5},
    {_S("Boss Maria"), MOD_FLAG_MARIA_BOSS_PSP, F_BOSS_M, WHO_A, 2, 7},
    // the costume / version: the menu swaps the files on its exit
    {_S("Costume"), 0, F_MENU | F_COSTUME, WHO_R, 2, 9},
    {_S("Version"), MOD_FLAG_MARIA_PSP, F_MENU, WHO_M, 2, 11},
    {g_LDub, DUB_BITS, F_CEN | F_VOICE, WHO_A | WHO_R, 3, 13},
    // a Maria: PSP or JP (a PS1 flag shows as PSP, as on her panel)
    {g_LDub, DUB_BITS, F_CEN | F_VOICE, WHO_M, 2, 16},
    {_S("Missing lines"), ULT2(MOD_ULT_FILL_JP), F_CEN | F_PS1DUB | F_VOICE,
     WHO_A, 2, 18},
    {_S("Levels"), ULT2(MOD_ULT_LEVELS_OFF), F_ULT | F_LEVELS, WHO_R | WHO_M, 2,
     20},
    {_S("Item pause"), ULT2(MOD_ULT_ITEM_PAUSE_ON), F_ULT, WHO_A, 2, 22},
    {_S("Room colors"), ULT3(MOD_ULT_ROOM_COLORS_OFF), F_ULT,
     WHO_A | WHO_R | WHO_M, 2, 24},
    {_S("Weapons"), ULT3(MOD_ULT_PS1_WEAPONS), F_ULT, WHO_A, 2, 26},
    {_S("Screen"), ULT3(MOD_ULT_FULL_SCREEN), F_SCREEN, WHO_A | WHO_R | WHO_M,
     2, 28},
    // the voice lines no text box shows (src/subtitles/subtitles.c)
    {_S("Subtitles"), ULT3(MOD_ULT_SUBS_OFF), F_ULT | F_VOICE, WHO_A, 2, 32},
    {_S("Rumble"), ULT2(MOD_ULT_RUMBLE_OFF), F_PAD, WHO_A | WHO_R | WHO_M, 2,
     30},
};
#define X_ROWS LEN(g_XRows)

static u32 XWord(void) {
    return MOD_STATUS_FLAGS | (MOD_ULT_FLAGS << 8) | (MOD_ULT_FLAGS2 << 16) |
           (MOD_ULT_FLAGS3 << 24);
}

static void XSet(u32 w) {
    MOD_STATUS_FLAGS = w;
    MOD_ULT_FLAGS = w >> 8;
    MOD_ULT_FLAGS2 = w >> 16;
    MOD_ULT_FLAGS3 = w >> 24;
}

// shown to this character, now, in kind's popup (0 or F_VOICE)
static s32 XShown(const ModXRow* x, s32 kind) {
    // (WHO_A / WHO_R / WHO_M are 1 << PLAYER_ALUCARD / _RICHTER / _MARIA)
    if (!(x->who & (1 << g_PlayableCharacter)) ||
        (x->flags & F_VOICE) != kind) {
        return 0;
    }
    if ((x->flags & F_ULT) && !MOD_MINIMAP_GAME()) {
        return 0;
    }
    if ((x->flags & F_PS1DUB) && !(MOD_STATUS_FLAGS & MOD_FLAG_PS1_DUB)) {
        return 0;
    }
    return !(x->flags & F_PAD) || MOD_RES->pad; // (the resident's own)
}

// kind's popup row r's table row (NULL past the last)
static const ModXRow* XAt(s32 kind, s32 r) {
    const ModXRow* x;

    for (x = g_XRows; x < &g_XRows[X_ROWS]; x++) {
        if (XShown(x, kind) && r-- == 0) {
            return x;
        }
    }
    return NULL;
}

static s32 XCur(const ModXRow* x) {
    s32 i;

    if (x->flags & F_COSTUME) {
        return MOD_RIC_COSTUME2() != 0;
    }
    for (i = x->n - 1; i > 0; i--) {
        if ((XWord() & x->mask) == g_XVal[x->first + i]) {
            break;
        }
    }
    return i;
}

// a boss is alive: boss Richter (enemy 0x133) or the PSP boss Maria
static s32 XBossAlive(u16 enemyId) {
    Entity* e;

    for (e = &g_Entities[STAGE_ENTITY_START];
         e < &g_Entities[TOTAL_ENTITY_COUNT]; e++) {
        if (e->pfnUpdate && e->hitPoints > 0 && e->enemyId == enemyId) {
            return 1;
        }
    }
    return 0;
}

// locked now (greyed, and a change buzzes): the boss versions go with the
// overlay loaded (cd.c: CEN or CENP.BIN for her, BO6 or BO6RIC2.BIN for him),
// so they wait in that area and while that boss is alive; the Dub and
// Missing lines in Castle Center (its bank goes with CEN / CENP); the
// menu's own locks (menuLocks: bit per table row; its Balance, costume)
static s32 XLocked(const ModXRow* x, u32 menuLocks) {
    if ((menuLocks >> (x - g_XRows)) & 1) {
        return 1;
    }
    if ((x->flags & F_CEN) && g_StageId == STAGE_CEN) {
        return 1;
    }
    if ((x->flags & F_BOSS_R) &&
        (g_StageId == STAGE_BO6 || XBossAlive(0x133))) {
        return 1;
    }
    return (x->flags & F_BOSS_M) &&
           (g_StageId == STAGE_CEN || XBossAlive(MOD_PSP_MARIA_ENEMY));
}

// ---------------------------------------------------------------------------
// kinds 1 and 2: the Minimap and Music popups. A row is a field of the
// Ultimate options bytes (the castle flag bytes from MOD_CF_ULTIMATE, as
// game_mod.h MOD_ULT_* read them): its byte, mask, shift and the value
// stored for choice 0 (the field holds the choice XOR it: an "off" bit's 1)
typedef struct {
    const char* label;
    u8 byte, mask, shift, def; // the field (see above)
    u8 n;                      // its choices
    u8 names;                  // first of its names in g_OptName (0xFF: by row)
} ModOpt;

#define MAP_ROWS 5
#define MUS_ROWS 2

static const char* const g_OptName[] = {
    g_NOff,          g_NOn,                                           // 0
    _S("Top right"), _S("Bot. left"), _S("Bot. right"),               // 2
    _S("1 px"),      _S("Map"),                                       // 5
    g_NOriginal,     _S("Reordered"), g_NOriginal,      _S("Resume"), // 7
};

static const ModOpt g_Opts[MAP_ROWS + MUS_ROWS] = {
    // the Minimap popup (src/minimap/minimap.c)
    {_S("Minimap"), 0, MOD_ULT_MAP_ON_BIT, 1, MOD_ULT_MAP_ON_DEFAULT, 2, 0},
    {_S("Position"), 0, MOD_ULT_MAP_PLACE_MASK, MOD_ULT_MAP_PLACE_SHIFT,
     MOD_ULT_MAP_PLACE_DEFAULT, 3, 2},
    // his frame or the three lines; the colour sets (minimap.c's names)
    {_S("Frame"), 0, MOD_ULT_MAP_LINES, 7, 0, 2, 0xFF},
    {_S("Color"), 0, MOD_ULT_MAP_COLOR_MASK, MOD_ULT_MAP_COLOR_SHIFT, 0,
     MOD_ULT_MAP_COLORS, 0xFF},
    {_S("Dot"), 1, MOD_ULT_MAP_DOT_MASK, 0, 0, MOD_ULT_MAP_DOTS, 5},
    // the Music popup (src/audio/inv_music.c): the inverted castle's track
    // order, and the save rooms' music
    {_S("Reverse OST"), 1, MOD_ULT_INV_MUSIC_OFF, 3, 1, 2, 7},
    {_S("Save music"), 1, MOD_ULT_SAVE_MUSIC_OFF, 4, 1, 2, 9},
};
#define OPT_BYTE(o) g_CastleFlags[MOD_CF_ULTIMATE + (o)->byte]

static const ModOpt* OptFirst(s32 kind) {
    return kind == 2 ? &g_Opts[MAP_ROWS] : g_Opts;
}

static s32 OptCur(const ModOpt* o) {
    s32 v = ((OPT_BYTE(o) & o->mask) >> o->shift) ^ o->def;

    return v < o->n ? v : o->n - 1; // (minimap.c: an old bottom right)
}

// ---------------------------------------------------------------------------
// the entries

// kind's rows shown now
s32 ModOptRows(s32 kind) {
    s32 n = 0;

    if (kind == 1) {
        return MAP_ROWS;
    }
    if (kind == 2) {
        return MUS_ROWS;
    }
    while (XAt(kind, n)) {
        n++;
    }
    return n;
}

// kind's rows from the window's corner, and the menu's cursor on row;
// menuLocks: the menu's own locked rows (bit per Extra table row)
void ModOptDraw(MenuContext* ctx, s32 kind, s32 row, s32 w, u32 menuLocks) {
    const ModOpt* o = OptFirst(kind);
    const ModXRow* x;
    s32 n = ModOptRows(kind);
    s32 r;
    s32 px = ctx->cursorX + 4;
    s32 y = ctx->cursorY + 4;
    s32 v;

    for (r = 0; r < n; r++, o++, y += 16) {
        if (kind & 3) { // the Minimap / Music
            v = OptCur(o);
            MenuDrawStr(o->label, px, y, ctx);
            MenuDrawStr(o->names != 0xFF ? g_OptName[o->names + v]
                                         : ModResFrameName(o - g_Opts, v),
                        px + VALUE_DX, y, ctx);
        } else {
            x = XAt(kind, r);
            if (r == row) { // (the Full hint: the menus' info bar)
                MOD_RES->optScreen = (x->flags & F_SCREEN) != 0;
            }
            D_8013784C = XLocked(x, menuLocks);
            MenuDrawStr(x->label, px, y, ctx);
            MenuDrawStr(g_XName[x->first + XCur(x)], px + VALUE_DX, y, ctx);
        }
    }
    D_8013784C = 0;
    func_800F5E68(
        ctx, row, ctx->cursorX + 2, ctx->cursorY + 2, w - 4, 12, 4, 1);
}

// Left / Right (the menus turn X into Right first) change kind's row:
// wraps, with the menu's move sound (a locked row buzzes). Returns -1
// (nothing changed), the Extra row's OPT_X_* id once changed, or
// OPT_MENU | id for a row its menu changes itself (nothing done here)
s32 ModOptInput(s32 kind, s32 row, u32 menuLocks) {
    const ModOpt* o = &OptFirst(kind)[row];
    const ModXRow* x;
    s32 v;

    if (!(g_pads[0].repeat & (PAD_LEFT | PAD_RIGHT))) {
        return -1;
    }
    if (kind & 3) { // the Minimap / Music
        v = OptCur(o);
        MenuHandleCursorInput(&v, o->n, 5);
        OPT_BYTE(o) =
            (OPT_BYTE(o) & ~o->mask) | (((v ^ o->def) << o->shift) & o->mask);
        return -1;
    }
    x = XAt(kind, row);
    if (!x) {
        return -1;
    }
    if (x->flags & F_MENU) {
        return OPT_MENU | (x - g_XRows);
    }
    if (XLocked(x, menuLocks)) {
        PlaySfx(SFX_UI_ERROR);
        return -1;
    }
    if (x->flags & F_LEVELS) {
        PlaySfx(SFX_UI_MOVE);
        ModResLevels(); // (flips the row, moves the HP)
    } else {
        v = XCur(x);
        MenuHandleCursorInput(&v, x->n, 5); // wraps, SFX_UI_MOVE
        XSet((XWord() & ~x->mask) | g_XVal[x->first + v]);
        if (x->flags & F_SCREEN) {
            // (chosen: no longer the balance's default)
            MOD_ULT_FLAGS3 |= MOD_ULT_SCREEN_SET;
        }
    }
    return x - g_XRows;
}
