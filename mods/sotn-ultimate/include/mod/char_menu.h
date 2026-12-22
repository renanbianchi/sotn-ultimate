// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate: Richter's / the Marias' pause menu, their levels, the char
// menu overlay. Part of game_mod.h (included in place there, which
// include/game.h includes at file scope): not included on its own Richter and
// the Marias have a pause menu, Alucard's trimmed
// (mods/sotn-ultimate/src/pause_menu/menu_mod_charmenu.h), and their own button
// set-up, in both balances. Ultimate: START opens it. Classic: START gives
// the retail PAUSE banner; held MOD_PAUSE_HOLD frames while paused, their
// menu (src/dra/5087C.c; 2026-11-17). Never at the prologue.
#define MOD_CHAR_MENU()                                                        \
    (g_PlayableCharacter != PLAYER_ALUCARD && g_StageId != STAGE_ST0)
#define MOD_PAUSE_HOLD 90 // 1.5 s
// Richter / a Maria with the Ultimate balance (Player Select "Classic" =
// MOD_FLAG_PS1_BALANCE = the retail rules): every room open
// (src/pause_menu/game_handlers_mod_access.h, the stage hooks), the Succubus,
// Minotaur & Werewolf and Death fightable, 100 HP, running in save rooms,
// Richter's stagger cancel
#define MOD_RIC_ULTIMATE()                                                     \
    (g_PlayableCharacter != PLAYER_ALUCARD && !MOD_PS1_BALANCE())
// Ultimate levels for Richter and the Marias (2026-12-01; the
// numbers may change with the players' feedback: they all live here). EXP
// as Alucard's (DRA 5D5BC.c, his table g_ExpNext); frozen on Classic.
// Each level: HP as Alucard's (g_LevelHPIncrease), +MOD_LEVEL_HEARTS to the
// heart limit, +MOD_LEVEL_DMG_PCT % damage (func_800FD664, before the
// inverted castle's x2), STR/CON/INT/LCK +1 every 2 levels (Alucard's coin
// flip on average) and DEF +1 every MOD_LEVEL_DEF_EVERY levels (src/dra/
// menu.c). All derived from the level, so Classic simply doesn't apply them
// (the pause menu's Balance switch moves the HP: src/pause_menu/charmenu.c).
// The level-ups themselves: src/progression/vessel.c (one byte the resident
// module sets every frame and on every switch, vessel.c ModLevelSync: 1 their
// levels count (Richter / a Maria, Ultimate, Extra settings' Levels on, not the
// prologue), 2 their EXP is frozen (Classic or Levels off); Alucard 0. DRA
// reads it: it has no room for the checks themselves)
#define MOD_LEVEL_ON() (MOD_RES->levelFlags & 1)
#define MOD_LEVEL_FROZEN() (MOD_RES->levelFlags & 2)
#define MOD_LEVEL_DMG_PCT 2
#define MOD_LEVEL_HEARTS 2
#define MOD_LEVEL_STAT_EVERY 2
#define MOD_LEVEL_DEF_EVERY 3
// their EXP (DRA 5D5BC.c): each level above the enemy takes a third off
// (retail, min 1), so past ~50-60 nearly every kill gives 1. From
// MOD_LEVEL_EXP_FROM on, at most MOD_LEVEL_EXP_CAP of those levels count
// (at least ~13% of its EXP; the bonus for levels below is capped at 5 too)
#define MOD_LEVEL_EXP_FROM 50 // (60 until 2026-12-14)
#define MOD_LEVEL_EXP_CAP 5
#define MOD_LEVEL_STAT()                                                       \
    (MOD_LEVEL_ON() ? (g_Status.level - 1) / MOD_LEVEL_STAT_EVERY : 0)
#define MOD_LEVEL_DEF()                                                        \
    (MOD_LEVEL_ON() ? (g_Status.level - 1) / MOD_LEVEL_DEF_EVERY : 0)
// the menu open is theirs (set when it opens: src/dra/menu.c)
#define MOD_IN_CHAR_MENU() (g_ModDub.charMenu)
// the main box's rows (each character's, then Exit: src/pause_menu/exit.c)
// the main box's rows: Alucard's six / Richter's and the Marias' three,
// and the Bestiary's on Ultimate (src/pause_menu/exit.c sets it every
// frame, before DRA's menu runs)
#define MOD_MAIN_ROWS() (g_ModDub.mainRows)
// the System list's first row (retail 0x30): a row higher, room for the
// 10 rows of Alucard's (Extra settings, Voices, Minimap, Music after the
// retail six; 2026-12-12); src/pause_menu/sysopt.c, charmenu.c
#define MOD_SYS_Y 0x20
// its drawing code, src/pause_menu/charmenu.c (after ARC_F2.BIN's loaded part),
// read into g_Pix[1] while the menu is open (the demo-key load with
// g_LoadOvlIdx MOD_CHARMENU_OVL, src/dra/cd.c): the magic, then its entries
#define MOD_CHARMENU_MAGIC 0x554E4D43
#define MOD_CHARMENU_MAGIC_STR "0x554E4D43"
#define MOD_CHARMENU_OVL 0x7E
// its size: g_Pix[1] to [3] (24 KB; tools/build_charmenu.sh checks it)
#define MOD_CHARMENU_SIZE 0x6000
// the Exit row's question (src/pause_menu/exit.c opens it; its drawing and
// buttons in the menu code files: src/pause_menu/exit_ask.h)
typedef struct {
    u8 state; // 0 closed, 1 asking, 2 the reset
    u8 cur;   // 0 Yes, 1 No
    u16 hold; // the buttons that shut it, kept from the menu until let go
} ModExitAsk;
typedef struct {
    u32 magic;
    void (*main)(void* ctx, s32 x, s32 y); // the main box's rows
    void (*stats)(void* ctx);              // the status screen
    void (*sysDraw)(void* ctx);            // MenuSystemDraw
    void (*sysStep)(void);                 // MENU_STEP_SYSTEM
    void (*btnDraw)(void* ctx);            // MenuButtonConfigDraw
    void (*btnStep)(void);                 // MENU_STEP_SYSTEM_BUTTONS
    s32 (*popDraw)(void* ctx);  // MenuSoundConfigDraw: Extra settings' popup
    void (*cmdDraw)(void* ctx); // MenuSpellsDraw: Commands
    void (*cmdStep)(void);      // MENU_STEP_SPELL_INIT: Commands
    void (*exitDraw)(void* ctx, ModExitAsk* s);             // exit_ask.h
    u32 (*exitPad)(u32 v, u32 tap, u32 now, ModExitAsk* s); // exit_ask.h
} ModCharMenuBlob;
// Richter's / the Marias' own button set-up (their menu's System screen),
// saved with the game: one word each in g_Settings.timeAttackRecords'
// unused slots 28..30 (zero at a new game; the time attack reads 0..27
// only). 3 bits per action f (Alucard's row order, the default button
// g_ButtonMask[f]): its button ^ f, so 0 = the default buttons. Applied in
// gameplay by src/dra/pads.c (MOD_CHAR_MENU: not at the prologue)
#define MOD_PAD_CHAR()                                                         \
    (g_PlayableCharacter == PLAYER_RICHTER ? 0 : MOD_MARIA_PSP() ? 1 : 2)
#define MOD_PAD_WORD(c) (g_Settings.timeAttackRecords[28 + (c)])
#define MOD_CHARMENU_BLOB ((ModCharMenuBlob*)g_Pix[1])
#define MOD_CHARMENU_OK() (MOD_CHARMENU_BLOB->magic == MOD_CHARMENU_MAGIC)
