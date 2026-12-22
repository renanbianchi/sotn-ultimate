// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate: included by include/game.h (at file scope, in place)
// The definitions are split by feature under include/mod/ (2026-12-07),
// included here in place and in their old order. This file keeps the
// test aids and build switches (build scripts grep them here).
#include "mod/items.h"
#include "mod/stages.h"
// Test aid: the Library card warps along the game's dialogue scenes instead
// (off normally; src/dra/5087C.c ModDlgWarp, list in test_checklist.md
// "Dialogue warp chain"). Hold L2 during the card's flash to repeat the last
// stop, R2 to go back one. Turn it OFF before any release build.
#include "mod_ptbr_build.h"
// test aids (warp chain, cards, gift): OFF since 2026-11-17 (the author: the
// whole game is tested; DRA needed the room for the Richter / Maria
// Classic balance and the held-START menu)
// #define MOD_ULTIMATE_STAGE_TEST
// Test aid, with MOD_ULTIMATE_STAGE_TEST: the Library card walks the areas
// with a first-visit name banner instead of the dialogue scenes, the
// banners' "seen" flags cleared at each warp (src/dra/5087C.c)
// #define MOD_TEST_AREA_NAMES // off
#if defined(MOD_ULTIMATE_STAGE_TEST)
// its arrival teleports that no retail one covers
#define MOD_TP_DLG_FERRY1 0x8C // Underground Caverns room 25, west lake
#define MOD_TP_DLG_FERRY2 0x8D // Underground Caverns room 23, east lake
#define MOD_TP_DLG_DAI 0x8E    // Royal Chapel room 0 (Maria), right door
#define MOD_TP_DLG_NZ0 0x8F    // Alchemy Lab room 1 (Maria), right edge
#define MOD_TP_END 0x90
#else
#define MOD_TP_END 0x8C
#endif
// Test aid: loading a save adds the new items that work so far
// (src/save_mgr.h ModItemsTestGift). Off for normal builds.
// #define MOD_ULTIMATE_ITEMS_TEST // test item gift: off

// The cut Outer Wall "Ghost" (flaming skull, record 0xB1, NO1 entity 0x51,
// src/st/no1/unk_54400.c): no retail room places it. On: NO1 room 13 (the
// tower, layout 14, src/st/no1/mod_layout.h from
// mods/sotn-ultimate/tools/gen_mod_layouts.py) gets three of them, and each
// appears only in some weathers (g_CastleFlags[NO1_WEATHER]: params bits 0-2
// = rain / clear / fog), plus the name "Ghost Skull"
// (mods/sotn-ultimate/tools/gen_menu_text.py; retail has another Ghost,
// 0x09C) and a Librarian entry No.165 at the end of the list (bit 164, set by
// NO1's src/st/collision.h; text mods/sotn-ultimate/tools/
// gen_saturn_bestiary.py, picture BIN/MONSTER2.BIN record 19 from
// mods/sotn-ultimate/tools/ghost_portrait.py). Comment out to get NO1 exactly
// as before (and no name, no list entry).
// On since 2026-11-30, on the Ultimate balance only (every character:
// MOD_MINIMAP_GAME(), src/st/no1/unk_54400.c), its stats set by the
// resident balance table (src/balance/balance.c); user: if people don't
// like it, it can be disabled later. (The line must stay exactly as
// below: build_disc.sh, gen_menu_text.py, build_monster2.py grep it.)
#define MOD_OUTER_WALL_GHOST

// Richter's facing-down stairs stance lowers its back leg on a short drop
// (a landing's edge) instead of switching from his idle at once
// (src/characters/richter/pl_setstep_mod_stairs.h,
// mods/sotn-ultimate/tools/gen_ric_stair_legs.py). A prototype the author
// tries in game (2026-12-07): comment out to drop it
#define MOD_RIC_STAIR_LEGS

// Soul Prison Wight, PS1-style effects
// (mods/sotn-ultimate/src/enemies/e_mod_wight.h, palettes from
// mods/sotn-ultimate/tools/wight_ps1.py via rprs_assets.py). SPIRIT: the death
// spirit is the Wight's own standing frame in yellow, additive and stretched
// the Saturn's way, instead of the Saturn's low-res frame 71 polygon. GLOW:
// the olive spirit layer of its sprites (palette indices 14/15) becomes an
// additive pulsing yellow copy of the frame.
#define MOD_WIGHT_PS1_SPIRIT
#define MOD_WIGHT_PS1_GLOW
// Underground Garden / Hell Garden: the PS1 Castle Entrance's art for their
// stairs and stonework (the Saturn art narrowed to 256 px makes them uneven):
// mods/sotn-ultimate/tools/gdn_tile_swap.py, the chosen cells in
// mods/sotn-ultimate/tools/gdn_ps1_tiles. Read by the asset tools only.
#define MOD_GDN_PS1_TILES
// Cursed Prison / Soul Prison: their staircases (step teeth, rim, stringer)
// drawn from the PS1 Underground Caverns' stairs and recoloured into each
// cell's palette, and the Prison corridor's ceiling slopes from the Soul
// Prison's clean floor slopes:
// mods/sotn-ultimate/tools/gdn_tile_swap.py with the cells in
// mods/sotn-ultimate/tools/prs_ps1_tiles. Read by the asset tools only.
// off: Soldjermon's narrowing (tools/prs_cells.txt) lines
// the stairs and slopes up with the stonework; these tiles were drawn for the
// old default column and sat a few px off
// #define MOD_PRS_PS1_TILES
#include "mod_ptbr_build.h"
// The extra language area: main.exe's InitHeap range (src/main/main.c), which
// the game never allocates from (GDB RAM survey 2026-12-02: never written,
// from the title through the prologue, every character and the ending). A
// translation pack lives here: the PT-BR disc's (MOD_PTBR_*, its format and
// loader: mods/sotn-ultimate/tools/build_ptbr.py,
// src/main_menu/2C048_mod_ptbr.h), and it is free for another language's (a
// Simplified Chinese pack, for one) in the same format. The resident
// module's high part follows it (MOD_RES_HI_ADDR)
#define MOD_LANG_AREA 0x801F0000
// (reserved for language packs: never borrowed for code; the PT-BR blob takes
// 28,884 B of it) the subtitle lines are part of the language pack (a
// language's own lines): the area's last word points at its subtitles block
// (tools/gen_subtitles.py, written by tools/gen_jp_retrans.py after the JP
// text; src/subtitles/subtitles.c checks the block's magic: none on the PT-BR
// disc yet)
#define MOD_LANG_AREA_LEN 0x7800
#define MOD_SUB_PTR (*(u8**)(MOD_LANG_AREA + MOD_LANG_AREA_LEN - 4))
// the JP dub's text pack read there at boot (tools/gen_jp_retrans.py)
#define MOD_JP_TEXT_MAGIC 0x54524A50 // "PJRT"
#if defined(MOD_PTBR)
#define MOD_PTBR_BLOB ((u32*)MOD_LANG_AREA)
#define MOD_PTBR_MAGIC 0x31425450
#define MOD_PTBR_MAX MOD_LANG_AREA_LEN
#define MOD_PTBR_CODE 0x801F0090
#define MOD_PTBR_TEXT_PT()                                                     \
    (MOD_PTBR_BLOB[1] == MOD_PTBR_MAGIC && !MOD_PTBR_BLOB[2])
#endif
// the Librarian's visit (src/st/lib/e_shop.c): pausing off with the enemies
// paused. A familiar's spell or greeting turns pausing off alone (the Sword
// Brothers' spin, the Fairy's first words: the minimap vanished in the
// Library through them; GDB, 2026-12-17)
#define MOD_LIB_SHOP_ON()                                                      \
    (g_StageId == STAGE_LIB && !g_PauseAllowed &&                              \
     g_unkGraphicsStruct.pauseEnemies)

#include "mod/banner_page.h"
#include "mod/characters.h"
#include "mod/dubs.h"
#include "mod/options.h"
#include "mod/resident.h"
#include "mod/char_menu.h"
#include "mod/alucard_menu.h"
#include "mod/dub_data.h"
