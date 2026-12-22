// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate: the Balance, the weapons' balance, Alucard's Ultimate options
// (castle flag bytes). Part of game_mod.h (included in place there, which
// include/game.h includes at file scope): not included on its own Player Select
// "Balance" row (every character): bit set = the PS1 balance, clear = the
// Saturn's, so new games and retail / older mod saves (0) get the Saturn's. The
// DRA tables hold the PS1 values; the resident module's ModApplyBalance
// (mods/sotn-ultimate/src/balance/balance.c) writes the chosen equipment /
// enemy fields (mods/sotn-ultimate/tools/ gen_saturn_balance.py) every frame of
// play. PS1 balance also brings back Alucard's time-stop dim (src/dra/692E8.c
// BP_120), which the Saturn lacks.
#define MOD_FLAG_PS1_BALANCE 0x40
// Richter / Maria game: the Succubus, Minotaur & Werewolf and Death can be
// fought (their time attack records are real victories). Unset in a save
// from before 2026-11-15, whose records the game's start set: the title's
// load clears them once (src/save_mgr.h ApplySaveData), then sets this
#define MOD_FLAG_BOSSES_ON 0x80
// (every demo plays with it: the resident module sets the flag while one
// plays, resident.c ModDemoBalance)
#define MOD_PS1_BALANCE() (MOD_STATUS_FLAGS & MOD_FLAG_PS1_BALANCE)
// a weapon that behaves differently on the Saturn (the Muramasa's wave:
// src/weapon/w_056.c) does it the Saturn's way with the Saturn weapons'
// balance (MOD_PS1_WEAPONS clear: the Saturn balance, or Ultimate with its
// Weapons row on Saturn, the default). The weapon overlays don't link
// g_CastleFlags (config/undefined_syms.us.txt): the byte is read at its US
// address
#define MOD_SATURN_WEAPON(id) (!MOD_PS1_WEAPONS())
// the weapons' balance (stats, hitboxes, effects): the PS1's with the PS1
// balance, or with Ultimate and its Weapons row on PS1 (MOD_ULT_PS1_WEAPONS)
#define MOD_PS1_WEAPONS()                                                      \
    (MOD_PS1_BALANCE() ||                                                      \
     ((((u8*)0x8003BDEC)[MOD_CF_ULTIMATE] & MOD_ULT_ON) &&                     \
      (((u8*)0x8003BDEC)[MOD_CF_ULTIMATE + 2] & MOD_ULT_PS1_WEAPONS)))
// Alucard's Ultimate balance: the Saturn's (MOD_FLAG_PS1_BALANCE clear) plus
// the mod's own features (mods/sotn-ultimate/src/resident/), chosen in the
// Extra settings popup (src/pause_menu/sysopt.c), and the minimap's options
// (the System screen's Minimap row, shown with Ultimate). Kept in castle flag
// byte MOD_CF_ULTIMATE (include/game.h): saved with the game, 0 in a new
// game and in an older save, so each field is stored XOR its default.
// Bit 0: Ultimate. Bit 1: the minimap on. Bits 2-3: its place (0 top right,
// 1 bottom left, 2 bottom right). Bits 4-6: its border colours (0-5,
// src/minimap/minimap.c)
#define MOD_ULT_FLAGS g_CastleFlags[MOD_CF_ULTIMATE]
#define MOD_ULT_ON 0x01
#define MOD_ULT_MAP_ON_BIT 0x02
#define MOD_ULT_MAP_ON_DEFAULT 1 // (while it is tested: on; later 0)
#define MOD_ULT_MAP_PLACE_SHIFT 2
#define MOD_ULT_MAP_PLACE_MASK 0x0C
// top right (2026-12-19; bottom left before: a save that chose top
// right then reads bottom left, and the reverse; bottom right, stored 3
// then, stays: minimap.c)
#define MOD_ULT_MAP_PLACE_DEFAULT 0
#define MOD_ULT_MAP_COLOR_SHIFT 4
#define MOD_ULT_MAP_COLOR_MASK 0x70
// (0 Natural: a character frame's own colours, Lines' Green set; 1-5
// Blue Crimson Navy Purple Teal; 6 Green. Saved 0 was Green: unchanged look)
#define MOD_ULT_MAP_COLORS 7
// bit 7: the Minimap popup's Frame = Lines (the three lines); clear, the
// first time: the character's own frame (Gold / Bronze / Vine / Silver:
// tools/gen_minimap_frames.py, src/minimap/minimap.c; 2026-12-02)
#define MOD_ULT_MAP_LINES 0x80
// the next castle flag byte: bits 0-1 the minimap's dot (0 one pixel, 1 the
// SELECT map cursor's glow at 3 x 3)
#define MOD_ULT_FLAGS2 g_CastleFlags[MOD_CF_ULTIMATE + 1]
#define MOD_ULT_MAP_DOT_MASK 0x03
#define MOD_ULT_MAP_DOTS 2
#define MOD_ULT_MAP_DOT() (MOD_ULT_FLAGS2 & MOD_ULT_MAP_DOT_MASK)
// bit 2: rumble off (a DualShock's motors: src/input/pad.c). Every
// balance; the Extra settings row shows when the module has its pad driver
#define MOD_ULT_RUMBLE_OFF 0x04
#define MOD_ULT_RUMBLE_ON() (!(MOD_ULT_FLAGS2 & MOD_ULT_RUMBLE_OFF))
// Bits 3-5 are "off" bits: clear (a new game, an older save) = on, so every
// Ultimate feature is on the first time; a choice made stays, whatever the
// Balance does in between.
// bit 3: Reverse OST off (the Music popup; Ultimate balance, every
// character; src/audio/inv_music.c: seven inverted areas play their
// first-castle counterpart's track)
#define MOD_ULT_INV_MUSIC_OFF 0x08
// bit 4: Save music off (the Music popup; Ultimate balance, every character;
// src/audio/inv_music.c: the save rooms, the clock rooms and the boss
// rooms resume the area's track where it stopped)
#define MOD_ULT_SAVE_MUSIC_OFF 0x10
// bit 5: Item pause on (Extra settings, Ultimate Alucard: his max-up /
// level-up caption stops time as in Classic; off, the default, as
// Richter's and the Marias' never do; src/progression/vessel.c)
#define MOD_ULT_ITEM_PAUSE_ON 0x20
// bit 7: Levels off (Extra settings, Richter and the Marias, Ultimate;
// 2026-12-01): their levels as on Classic (EXP frozen, the level's bonuses
// gone; the level and EXP kept for when it's on again). See MOD_LEVEL_*
#define MOD_ULT_LEVELS_OFF 0x80
// the castle flag byte after those (0x2FB): bit 0 Room colors off (Extra
// settings, every Ultimate game; src/minimap/minimap.c
// ModResMapCell: the loading rooms teal, the rooms behind breakable walls
// magenta). An "off" bit: on the first time
#define MOD_ULT_FLAGS3 g_CastleFlags[MOD_CF_ULTIMATE + 2]
#define MOD_ULT_ROOM_COLORS_OFF 0x01
// bit 1: Screen Full (Extra settings, every character and balance): the
// whole 240 rows drawn, no black bars (paul_met's Quality Hack v1.3, used
// with his permission: src/dra/42398.c func_800E34DC). Bit 2: the player
// chose the Screen; until then the resident module keeps bit 1 at the
// balance's default, Classic (the bars) on every balance (resident.c
// ModScreenDefault; 2026-12-19: Ultimate was Full before), so DRA
// only reads bit 1
#define MOD_ULT_FULL_SCREEN 0x02
#define MOD_ULT_SCREEN_SET 0x04
// bit 3: Weapons PS1 (Extra settings, Alucard's Ultimate; 2026-12-07):
// his weapons' stats, hitboxes and effects (the Muramasa's wave) as on the
// PS1 instead of the Saturn's (clear, the default). Classic follows the
// Balance row: PS1 balance PS1 weapons, Saturn balance the Saturn's
#define MOD_ULT_PS1_WEAPONS 0x08
#define MOD_FULL_SCREEN() (MOD_ULT_FLAGS3 & MOD_ULT_FULL_SCREEN)
// bit 4: Subtitles off (Extra settings, Alucard's Ultimate;
// 2026-12-10): the voice lines no text box shows get subtitles
// (src/subtitles/subtitles.c). An "off" bit: on the first time
#define MOD_ULT_SUBS_OFF 0x10
#define MOD_SUBS_ON()                                                          \
    (MOD_ALU_ULTIMATE() && !(MOD_ULT_FLAGS3 & MOD_ULT_SUBS_OFF))
// bit 6: Missing lines Japanese (Extra settings, Alucard games, every
// balance; 2026-11-30). With the PS1 dub, the lines the PS1 never
// recorded (the Pixie's and the Nose Demon's voice lines and sounds, the
// fairy's Nocturne, the Saturn Maria fight's lines) play the PSP's English
// takes (clear, the default) or the Japanese ones; every line the PS1 has
// stays the PS1's. The other dubs have every line: the bit does nothing there
#define MOD_ULT_FILL_JP 0x40
#define MOD_FILL_JP()                                                          \
    ((MOD_STATUS_FLAGS & MOD_FLAG_PS1_DUB) &&                                  \
     (MOD_ULT_FLAGS2 & MOD_ULT_FILL_JP))
// the PS1 dub with the English takes (the Maria fights' PSP-line scripts)
#define MOD_FILL_EN_PS1()                                                      \
    ((MOD_STATUS_FLAGS & MOD_FLAG_PS1_DUB) &&                                  \
     !(MOD_ULT_FLAGS2 & MOD_ULT_FILL_JP))
// the voice ids the PS1 dub fills (src/dra/sound.c ModXaConfig; id - 0x300;
// the US disc holds the Japanese takes there, never localised): the Saturn
// Maria fight's 0x3C1-0x3C3 (0x3C4 has no English take: the PSP-line scripts
// cut it), the Nose Demon's 0x45E-0x46F (PSP boyz*) and the Pixie's
// 0x4A1-0x4D7 (PSP elbs*)
#define MOD_XA_FILL(i)                                                         \
    ((u32)((i) - 0xC1) < 3 || (u32)((i) - 0x15E) < 0x12 ||                     \
     (u32)((i) - 0x1A1) < 0x37)
#define MOD_ALU_ULTIMATE()                                                     \
    (g_PlayableCharacter == PLAYER_ALUCARD && !MOD_PS1_BALANCE() &&            \
     (MOD_ULT_FLAGS & MOD_ULT_ON))
// MOD_ALU_ULTIMATE() without the character test, for DRA code only Alucard
// runs (his player steps): DRA's code pad is nearly full
#define MOD_ALU_ULT_DRA() (!MOD_PS1_BALANCE() && (MOD_ULT_FLAGS & MOD_ULT_ON))
// the minimap's games: Alucard's Ultimate balance; Richter's and the
// Marias' Ultimate (their Balance row: the PS1 balance flag clear)
#define MOD_MINIMAP_GAME()                                                     \
    (g_PlayableCharacter == PLAYER_ALUCARD ? MOD_ALU_ULTIMATE()                \
                                           : !MOD_PS1_BALANCE())
#define MOD_INV_MUSIC_ON()                                                     \
    (MOD_MINIMAP_GAME() && !(MOD_ULT_FLAGS2 & MOD_ULT_INV_MUSIC_OFF))
#define MOD_SAVE_MUSIC_ON()                                                    \
    (MOD_MINIMAP_GAME() && !(MOD_ULT_FLAGS2 & MOD_ULT_SAVE_MUSIC_OFF))
// a stage's track as DRA's stage table holds it now (g_StagesLba at
// 0x800A3AD8, rows 0x2C, musicId at +0x18; build_disc.sh checks the
// address): the inverted boss rooms that put their area's track back after
// the fight read it, so the music option above reaches them. The stage
// overlays don't link g_StagesLba
#define MOD_STAGE_MUSIC(stage) (*(u32*)(0x800A3AD8 + 0x18 + (stage) * 0x2C))
// ... and its area file's sector (ovlOff, +4): the Screen "Full" copies
// (src/screen/fullscreen.c)
#define MOD_STAGE_OVL(stage) (*(u32*)(0x800A3AD8 + 0x04 + (stage) * 0x2C))
// ... and its tileset's (gfxOff, +0)
#define MOD_STAGE_GFX(stage) (*(u32*)(0x800A3AD8 + 0x00 + (stage) * 0x2C))
#define MOD_ULT_MAP_ON()                                                       \
    ((MOD_ULT_FLAGS & MOD_ULT_MAP_ON_BIT ? 1 : 0) ^ MOD_ULT_MAP_ON_DEFAULT)
#define MOD_ULT_MAP_PLACE()                                                    \
    (((MOD_ULT_FLAGS & MOD_ULT_MAP_PLACE_MASK) >> MOD_ULT_MAP_PLACE_SHIFT) ^   \
     MOD_ULT_MAP_PLACE_DEFAULT)
#define MOD_ULT_MAP_COLOR()                                                    \
    ((MOD_ULT_FLAGS & MOD_ULT_MAP_COLOR_MASK) >> MOD_ULT_MAP_COLOR_SHIFT)
