// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate: the JP dub tables, dub texts, grates (g_ModDub). Part of
// game_mod.h (included in place there, which include/game.h includes at file
// scope): not included on its own The JP dub's tables are SEL rodata (no room
// in DRA): SEL copies them into g_ModDub.jp every frame its menu runs
// (src/st/sel/2C048.c Update), which every way into a game passes (new game,
// the prologue, load, after the ending or a game over); DRA plays the JP
// versions only once magic is set
#define MOD_JP_MAGIC 0x4A504455
#define MOD_JP_XA_MAX 256
#define MOD_JP_SFX_MAX 28
typedef struct {
    u32 magic;
    u32 xaBase; // the JP streams' first sector (repack_xa.py --dub-jp)
    // the stage / familiar banks whose JP clips differ from the PSP's:
    // {the PSP bank (its SFX_PSP.BIN sector + 1, as lba_stage.c / cd.c
    // keep it), the JP one: its sector in BIN/JP_SD.BIN + 1, or 0xFFFF =
    // the retail bank}; {0, 0} ends (mods/sotn-ultimate/tools/gen_psp_sfx.py
    // --set jp)
    u16 sfx[MOD_JP_SFX_MAX][2];
    u8 xaBits[60]; // as g_ModPspXaBits, over the same ids
    // per set bit: sector - xaBase (bits 0-14), unk228 (15-25), file (26-31)
    u32 xa[MOD_JP_XA_MAX];
} ModJpDubTable;
// The menu text that follows the Dub row
// (mods/sotn-ultimate/tools/gen_menu_text.py): SEL copies each string's DRA
// address and both versions (PS1, then PSP padded to the PS1 length) here;
// the resident's ModDubTextApply (src/pause_menu/dub_text.c) writes the
// chosen one over the string when the Dub changes
#define MOD_DUB_TEXT_MAGIC 0x54585455
#define MOD_DUB_TEXT_MAX 16
#define MOD_DUB_TEXT_BYTES 384
#define MOD_FIXED_TEXT_BYTES 768
typedef struct {
    // bits 0-2: the table (0 equipment, 1 accessories, 2 enemies, 3 relics,
    // 4 g_MenuStr); bits 3-7: where in the string the versions differ
    u8 table;
    u16 off; // byte offset of the string's pointer in that table
    u8 len;  // bytes of the differing span
} ModDubTextSrc;
typedef struct {
    u8 table; // as ModDubTextSrc
    u8 pos;   // where in DRA's retail string the edit starts
    u16 off;  // byte offset of the string's pointer in that table
    u8 del;   // bytes dropped there (0xFF: the string is the inserted bytes)
    u8 ins;   // bytes inserted there (g_ModFixedTextBytes, in order)
    u8 room;  // its room in g_ModDub.fixedText
} ModFixedTextSrc;
typedef struct {
    u32 magic;
    u32 count;
    struct {
        u8* dst;
        const u8* src[2]; // the PS1 version, the PSP one
        u32 len;
    } e[MOD_DUB_TEXT_MAX];
    u8 bytes[MOD_DUB_TEXT_BYTES];
} ModDubText;
#define MOD_GRATE_MAX 128
#define MOD_GRATE_MAGIC 0x47520000
// DRA's dead VSync-effect buffers (4 KB, src/dra/47BB8.c)
typedef struct {
    u32 cfg[4]; // ModXaConfig's redirected XaMusicConfig
    ModJpDubTable jp;
    ModDubText text;
    // the PSP port's fixed menu strings, which DRA's table entries point to
    // (SEL copies them and sets the pointers:
    // mods/sotn-ultimate/tools/gen_menu_text.py)
    u8 fixedText[MOD_FIXED_TEXT_BYTES];
    // DRA's StoreSaveData, set every frame (game_handlers.c UpdateGame):
    // SEL's saves go through it (save_mgr.h)
    void* storeSave;
    // the castle-access hook's room key and scan countdown
    // (src/pause_menu/game_handlers_mod_access.h): here, not in DRA's BSS, so
    // g_ModDub keeps the address SEL writes to
    u32 accessRoom;
    s32 accessScan;
    // the pause menu open is Richter's / a Maria's, and where its file is
    // (src/pause_menu/menu_mod_charmenu.h: 0 not asked, 1 reading, 2 done)
    u8 charMenu;
    u8 charMenuLoad;
    // their Extra settings changed the costume / version: 1 to load (the
    // menu's exit), 2 loading, 3 loaded (src/pause_menu/menu_mod_charmenu.h
    // ModCharSwapLoad / ModCharSwap)
    u8 charSwap;
    u8 pauseHold; // frames START held while paused (src/dra/5087C.c)
    // the pause menu's Bestiary (src/bestiary/bestiary_row.c): a read of
    // its file or a page's picture running (Start waits), and the main
    // box's row count (game_mod.h MOD_MAIN_ROWS: set by the resident)
    u8 bestBusy;
    u8 mainRows;
    u8 bestPad[1];
    // a costume / version swap changes the Entrance's song: 1 to switch
    // (set by their pause menu, charmenu.c), 2 the stage's bank
    // reloading (src/characters/shared/char_banks.c ModCharSwapMusic)
    u8 swapMusic;
    // the grate tiles the castle-access hook took out (they are the stage
    // overlay's own room data: out until the stage reloads), with their
    // tiles, so a switch to Classic (src/pause_menu/charmenu.c PopBalance) puts
    // them back: grateStage = MOD_GRATE_MAGIC | the stage they are in
    u32 grateStage;
    u32 grateCount;
    struct {
        u16* p;
        u16 v;
        u16 pad;
    } grate[MOD_GRATE_MAX];
    u8 unused[4096 - 16 - sizeof(ModJpDubTable) - sizeof(ModDubText) -
              MOD_FIXED_TEXT_BYTES - sizeof(void*) - 16 - 8 -
              MOD_GRATE_MAX * 8];
} ModDubState;
extern ModDubState g_ModDub;
