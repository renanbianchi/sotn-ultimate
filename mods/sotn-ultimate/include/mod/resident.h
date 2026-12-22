// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate: the resident module: its RAM, header and entries. Part of
// game_mod.h (included in place there, which include/game.h includes at file
// scope): not included on its own The resident module
// (mods/sotn-ultimate/src/resident/): the mod's self-contained systems (the
// balance tables, the minimap), out of DRA. BIN/ULTIMATE.BIN, read once at boot
// (src/dra/42398.c, mods/sotn-ultimate/src/resident/42398_mod_resident_load.h)
// into the RAM between main.exe's BSS end (0x80099000, main_BSS_END) and DRA
// (0x800A0000), which nothing uses (no symbol, no reference; GDB-checked in
// play with all three characters, the title, the demo and a save load). DRA
// calls its frame entry once per frame of play (game_handlers.c HandlePlay)
// when the magic is there. Built by mods/sotn-ultimate/tools/
// build_resident.sh against the built DRA's addresses
#define MOD_RES_ADDR 0x80099000
#define MOD_RES_MAGIC 0x31534552 // "RES1"
#define MOD_RES_MAGIC_STR "0x31534552"
#define MOD_RES_LEN 0x7000 // the low part's size: the sectors read at boot
// (the whole gap up to DRA since 2026-12-01: room for the Ultimate levelling)
// Its high part (since 2026-12-02): the RAM after the extra language area
// (MOD_LANG_AREA) up to the stack's margin (the survey's deepest stack:
// 0x801FD700; the stack starts at 0x801FFFF0). The file's sectors after the
// low part; the module's boot entry reads them (resident.c ModResBoot), its
// first word MOD_RES_HI_MAGIC. Which files go there: build_resident.sh HI
#define MOD_RES_HI_ADDR (MOD_LANG_AREA + MOD_LANG_AREA_LEN) // 0x801F7800
// its code up to 0x801FCC00 (MOD_RES_HI_MAX; 0x801FC000 until 2026-12-10,
// the subtitle engine; 0x801FC800 until 2026-12-13, the Japanese dub's
// banner loader; 0x801FCB00 until 2026-12-20, the CD borrow moved up for
// the analog-mode lock's room in the low part, user-approved): the RAM
// survey of 2026-12-02 found 0x801F0000-0x801FD6FF never written in a full
// playthrough, the stack's deepest 0x801FD700 -> 2.8 KB of margin.
// MOD_RES_HI_LEN: the sectors read at boot (whole sectors: the JP-dub text pack
// follows in the file), their zeros past MOD_RES_HI_MAX written once there at
// boot (the stack is shallow then)
#define MOD_RES_HI_LEN 0x5800
#define MOD_RES_HI_MAX 0x5400
#define MOD_RES_HI_MAGIC 0x32534552 // "RES2"
#define MOD_RES_HI_MAGIC_STR "0x32534552"
// Richter's functions and ids for the module's moves (src/resident/
// ric_moves.c, gledson999's cut moves): his RicCheckInput passes them, as
// RIC.BIN's addresses move with its code (src/ric/pl_collision.c)
typedef struct {
    void (*setStep)(s16 step);             // RicSetStep
    void (*setAnim)(AnimationFrame* a);    // RicSetAnimation
    void (*setSpeedX)(s32 speed);          // RicSetSpeedX
    Entity* (*factory)(Entity*, u32, s32); // RicCreateEntFactoryFromEntity
    u16 stepBladeDash, stepJump, stepFall; // PL_S_*
    u16 pad;
    u32 bpBladeDash;              // BP_BLADE_DASH
    u32 bpCrossParticles;         // FACTORY(BP_SUBWPN_CROSS_PARTICLES, 5)
    AnimationFrame* animBackflip; // D_8015555C
    void (*afterImage)(void);     // func_8015CC28: his afterimage trail on
} ModRicApi;
typedef struct {
    u32 magic;
    void (*frame)(void);
    u32 (*pad)(u32 bios); // the controller read (0: none; src/input/pad.c)
    s32 (*ricMoves)(s32 checks, const ModRicApi* api); // ric_moves.c
    const struct ModSoundTrack*
        soundTracks;     // the Sound mode's (sound_tracks.c)
    s32 (*xaLoop)(void); // the music's loop cache (xa_loop.c)
    s32 (*credits)(s32 op, void* a, void* b); // the staff roll's additions
    s32 (*jpSfx)(s32 psp); // the JP sound banks (jp_sfx.c; cd.c ModJpSfx)
    // Richter's / the PSP Maria's hearts counter (hud_hearts.c): DRA's
    // DrawRichterHudSubweapon passes its first digit and the HUD's first
    // prim (the holder), gets the prim after the second digit
    struct Primitive* (*hudHearts)(
        struct Primitive* prim, struct Primitive* holder);
    // Richter's / the Marias' heart limit for the balance and the Heart Max
    // Ups taken (vessel.c; the pause menu's Balance and version switches)
    void (*hearts)(void);
    // the pause menu's Balance switch (vessel.c): the heart limit, MakeAll
    // (the level's stats and DEF), returns the HP their levels gave
    s32 (*balance)(void);
    // their status screen's ATT value and, on Ultimate, LEVEL / EXP / NEXT
    // (vessel.c; src/pause_menu/charmenu.c CmStats)
    void (*stats)(void* ctx); // (a MenuContext*)
    // Extra settings' Levels row (vessel.c): flips it, moves the HP
    void (*levels)(void);
    u32 levelFlags; // data: MOD_LEVEL_ON / MOD_LEVEL_FROZEN
    // the Minimap popup's Frame names (minimap.c): the character's frame, or
    // (lines) the three lines
    const char* (*frameName)(s32 row, s32 v); // (row 2 Frame, 3 Color)
    // SEL's file list (minimap.c ModResFileTag): op 0 a save read (a: its
    // SaveData), op 2 its label (a: SEL's text id 6 / 0xA): returns its text,
    // draws it tinted with the ALL; sum: its port's SaveSummary
    s32 (*fileTag)(s32 op, void* a, void* sum, s32 slot);
    // the map's room colours (minimap.c ModResMapCell): DRA's func_800F1B08
    // passes an explored cell's 8 x 5 picture and its stored place
    void (*mapCell)(u8* buf, s32 x, s32 y);
    // boot (resident.c ModResBoot): DRA calls it once, when it has read the
    // low part from the file's sector lba: reads the high part
    void (*boot)(s32 lba);
    // the pause menu's Exit row (exit.c): the main box's rows (the
    // character's, then Exit), and the Sound box's contents (its question
    // while open, else ModSysOptSound). No magic check: loaded at boot
    void (*mainDraw)(void* ctx, s32 x, s32 y);
    void (*exitSound)(void* ctx);
    // the pause menus' popups, one table for every character
    // (src/pause_menu/options.c): kind 0 Extra settings, 1 Minimap, 2 Music,
    // OPT_VOICES Voices (Dub, Missing lines, Subtitles).
    // optRows: the rows shown now; optDraw draws kind's rows in the window
    // (a MenuContext*, w px wide) with the cursor on row; optInput: Left /
    // Right change row (the menus turn X into Right), returning the
    // OPT_X_* row changed, OPT_MENU | id for a row the menu changes itself,
    // or -1. locks: the menu's own locked rows (bit per OPT_X_* id)
    s32 (*optRows)(s32 kind);
    void (*optDraw)(void* ctx, s32 kind, s32 row, s32 w, u32 locks);
    s32 (*optInput)(s32 kind, s32 row, u32 locks);
    // the character sound banks into DRA's stage table
    // (src/characters/shared/char_banks.h; SEL every frame, the pause
    // menu's costume / version switch)
    void (*charBanks)(void);
    // data: 1 while the Extra settings popup's cursor is on the Screen row
    // (options.c ModOptDraw sets it as it draws): the menus' info bar
    // then shows the Full hint (MOD_SCREEN_HINT; 2026-12-19)
    u32 optScreen;
    // SEL's movies (src/st/sel/stream.c PlayMovie, the Konami logo first):
    // their own loop's PadRead value with controller 1's own read (pad.c
    // ModMoviePad; the BIOS's gives nothing in analog mode)
    u32 (*moviePad)(u32 bios);
} ModResHeader;
// (the info bar's font: no ASCII ':' ',' or digits, the full-width ones
// instead; an ASCII '1' draws a star)
#define MOD_SCREEN_HINT "Full\201\106 slower on PS\202\120 hardware"
// the Extra settings table's rows (options.c g_XRows, in its order)
#define OPT_X_BALANCE 0  // Alucard's (PS1 / Saturn / Ultimate)
#define OPT_X_BAL_CHAR 1 // Richter's / the Marias' (Classic / Ultimate)
#define OPT_X_BOSS_RIC 2
#define OPT_X_BOSS_MARIA 3
#define OPT_X_COSTUME 4 // Richter
#define OPT_X_VERSION 5 // the Marias
#define OPT_X_DUB 6     // Alucard, Richter
#define OPT_X_DUB_MARIA 7
#define OPT_X_FILL 8 // Missing lines
#define OPT_X_LEVELS 9
#define OPT_X_ITEM_PAUSE 10
#define OPT_X_ROOM_COLORS 11
#define OPT_X_WEAPONS 12
#define OPT_X_SCREEN 13
#define OPT_X_SUBTITLES 14
#define OPT_X_RUMBLE 15
#define OPT_MENU 0x100
// the Voices popup's kind (options.c F_VOICE: its rows' flag)
#define OPT_VOICES 0x400
// (no magic check, as SEL's: the map is drawn in play, long after the boot
// read; DRA's room went to the boot call)
#define MOD_RES_MAP_CELL(buf, x, y) MOD_RES->mapCell(buf, x, y)
// (SEL has no room for the magic checks: the module is loaded at boot)
#define MOD_RES_FILE_LABEL(sum, slot, textId)                                  \
    ((char*)MOD_RES->fileTag(2, (void*)(textId), sum, slot))
#define MOD_RES_FILE_TAG(op, a, sum, slot)                                     \
    MOD_RES->fileTag(op, (void*)(a), sum, slot)
// ModResHeader.credits' ops (src/credits/credits.c; SEL's ending.c and
// credits.c call them)
#define MOD_CREDITS_OP_LOAD 0  // before the ending: its text; 1 while reading
#define MOD_CREDITS_OP_START 1 // the roll's music (a: the STAFF name code)
#define MOD_CREDITS_OP_FRAME 2 // every roll frame: 1 skip it, 2 the hold over
#define MOD_CREDITS_OP_CHAIN 3 // a: &scriptCur, b: cutscene_credits
#define MOD_CREDITS_OP_DONE 4  // the roll over: 1 hold (the music playing)
#define MOD_RES_CREDITS(op, a, b)                                              \
    (MOD_RES->magic == MOD_RES_MAGIC                                           \
         ? MOD_RES->credits(op, (void*)(a), (void*)(b))                        \
         : 0)
// DRA's CdSoundCommand6 (the seek to a track's loop entry): the module runs
// it for a track whose loop start its stage bank caches
#define MOD_RES_HUD_HEARTS(prim, holder)                                       \
    (MOD_RES->magic == MOD_RES_MAGIC ? MOD_RES->hudHearts(prim, holder)        \
                                     : (prim)->next->next)
#define MOD_RES_LEVELS()                                                       \
    do {                                                                       \
        if (MOD_RES->magic == MOD_RES_MAGIC) {                                 \
            MOD_RES->levels();                                                 \
        }                                                                      \
    } while (0)
#define MOD_RES_BALANCE()                                                      \
    (MOD_RES->magic == MOD_RES_MAGIC ? MOD_RES->balance() : 0)
#define MOD_RES_STATS(ctx)                                                     \
    do {                                                                       \
        if (MOD_RES->magic == MOD_RES_MAGIC) {                                 \
            MOD_RES->stats(ctx);                                               \
        }                                                                      \
    } while (0)
#define MOD_RES_HEARTS()                                                       \
    do {                                                                       \
        if (MOD_RES->magic == MOD_RES_MAGIC) {                                 \
            MOD_RES->hearts();                                                 \
        }                                                                      \
    } while (0)
#define MOD_RES_XA_LOOP() (MOD_RES->magic == MOD_RES_MAGIC && MOD_RES->xaLoop())
// SEL's Sound mode list (mods/sotn-ultimate/src/main_menu/
// 2C048_mod_player_select.h), kept in the module: SEL has no room
typedef struct ModSoundTrack {
    const char* name;
    u16 id;
} ModSoundTrack;
#define MOD_SOUND_TRACKS 45
// MU_NOCTURNE plays the PSP's English recording with the PSP dub and the
// Japanese one otherwise (src/dra/sound.c ModXaConfig): this id sets the
// JP dub bit while it plays
#define MOD_SOUND_NOCTURNE_JP (MU_NOCTURNE | 0x8000)
#define MOD_RES ((ModResHeader*)MOD_RES_ADDR)
// map completion's maximum, in tenths: the Saturn's 211.2% (its 1990 rooms
// x 1000 / 942). The mod's map has 1996 countable cells: the Saturn's 1990
// + the six Reverse Caverns ceiling cells src/dra/5087C.c g_ModRcavCeil
// marks (and counts) from the cell below (2026-11-15; a save one room short
// of full had 1995, the six ceilings among them: GDB 2026-12-11). Both
// percentages are scaled to them: the map screen's (resident minimap.c
// ModMapPercent: rooms x 2112 / 1996) and the file list's (ModResFileTag:
// the saved rooms x 1990 / 1996 before SEL's x 1000 / 942). Capping at 2112
// instead showed 211.2% six rooms early
#define MOD_MAP_PCT_MAX 2112
#define MOD_MAP_ROOMS 1996     // the mod's countable map cells, both castles
#define MOD_MAP_ROOMS_SAT 1990 // the Saturn's (211.2%)
// DRA's ReadPads (src/dra/pads.c): PadRead's value, or the module's own
#define MOD_RES_HAS_PAD() (MOD_RES->magic == MOD_RES_MAGIC && MOD_RES->pad)
#define MOD_RES_PAD(bios)                                                      \
    (MOD_RES->magic == MOD_RES_MAGIC && MOD_RES->pad ? MOD_RES->pad(bios)      \
                                                     : (bios))
// Richter's RicCheckInput: one of his cut moves started
#define MOD_RES_RIC_MOVES(checks, api)                                         \
    (MOD_RES->magic == MOD_RES_MAGIC && MOD_RES->ricMoves(checks, api))
#define MOD_RES_FRAME()                                                        \
    do {                                                                       \
        if (MOD_RES->magic == MOD_RES_MAGIC) {                                 \
            MOD_RES->frame();                                                  \
        }                                                                      \
    } while (0)
