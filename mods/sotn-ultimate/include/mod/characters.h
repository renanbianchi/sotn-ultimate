// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate: the characters: Maria / Richter versions, the boss versions,
// the status flags. Part of game_mod.h (included in place there, which
// include/game.h includes at file scope): not included on its own The Saturn's
// New Game character select (src/st/sel/2C048.c): Maria's portrait, and she can
// be chosen.
#define MOD_ULTIMATE_MARIA
// START skips any dialogue / cutscene from a fresh game.
// Retail allows the skip only once the scene's "seen" bit in
// g_Settings.D_8003CB04 is set (or g_GameClearFlag); the Saturn discs use the
// same rule. Those bits are read ONLY by the skip checks (every stage, boss
// and ST0 cutscene, C and asm), so DRA starts with all of them set instead of
// 0 (boot init in 42398.c, new game / Richter init in 5F60C.c); loading a
// save ORs the saved bits in (save_mgr.h), so they stay set. The skip runs
// the rest of the script in fast mode, so scene results stay the same.
// Saves keep the bits (harmless: they only allow the skip).
#define MOD_SKIP_ANY_CUTSCENE
#define MOD_ALL_SCENES_SEEN 0xFFFFFFFF
// Richter's alternate costume (the character select's Richter "Saturn"
// version). Stored in g_Status.D_80097C40, which only Alucard
// (Muramasa kill count) and Maria (second subweapon) use, so it survives a
// Richter-mode save/load without changing the save layout. SEL writes it on
// every Richter start (0 = normal costume, also on the retail "RICHTER" name
// path); the prologue's Richter plays in Alucard's game, so it never matches
// there. src/dra/cd.c loads BIN/RIC2.BIN
// (mods/sotn-ultimate/tools/build_ric2.py) instead of RIC.BIN when it is set:
#define MOD_RIC_COSTUME2_MAGIC 0x32434952 // "RIC2"
#define MOD_RIC_COSTUME2()                                                     \
    (g_PlayableCharacter == PLAYER_RICHTER &&                                  \
     g_Status.D_80097C40 == MOD_RIC_COSTUME2_MAGIC)
// Per-game mod choices made on the character select, kept in
// g_Status.saveName[11]: saveName is 12 bytes but only 0..9 are ever
// written (SEL's name entry writes 0..7 and zeroes 8/9, name changes strcpy
// at most 9 bytes) or read (the save summary copies 0..9), and new-game
// setup (InitStatsAndGear) never clears it, so it survives from SEL into the
// game and through save/load (whole PlayerStatus; the retail/SAT1 save
// converters copy saveName..D_80097C40 as is) without changing the save
// layout. Retail saves hold 0 there. SEL writes the byte on every new game.
#define MOD_STATUS_FLAGS g_Status.saveName[11]
// Saturn port: Alucard sprinting with the Godspeed Shoes (his sprint runs
// in player step 0x13 = Player_FlameWhip, the same number as on the
// Saturn). The Saturn's doors open in that step too (warp 0x060DEEB8).
#define MOD_SPRINTING()                                                        \
    (PLAYER.step == 0x13 && g_PlayableCharacter == PLAYER_ALUCARD)
#define MOD_FLAG_BOSS_RIC_SATURN 1 // Alucard game: boss Richter's Saturn look
#define MOD_FLAG_MARIA_PSP 2       // Maria game: PSP version (BIN/MARIA2.BIN)
#define MOD_BOSS_RIC_SATURN()                                                  \
    (g_PlayableCharacter == PLAYER_ALUCARD &&                                  \
     (MOD_STATUS_FLAGS & MOD_FLAG_BOSS_RIC_SATURN))
#define MOD_MARIA_PSP() (MOD_STATUS_FLAGS & MOD_FLAG_MARIA_PSP)
// the PSP Maria's prize drops as on the PSP (its e_collect.h): the cross,
// stopwatch, rebound stone and agunea drops (items 16, 18, 20, 22) are
// small hearts (item 0); the others show her own subweapons
// (mods/sotn-ultimate/src/characters/maria_psp/ mar2.c swaps their frames)
#define MOD_MARIA_PSP_NO_SUBWPN(id)                                            \
    (MOD_MARIA_PSP() && (id) >= 16 && (id) < 23 && !((id) & 1))
// Alucard game: the PSP Maria fight in the Castle Center (src/dra/cd.c
// loads BIN/CENP.BIN, mods/sotn-ultimate/tools/build_cenp.sh, instead of
// CEN.BIN)
#define MOD_FLAG_MARIA_BOSS_PSP 4
// the player variants of the character sound banks
// (src/characters/shared/char_banks.h, builder/node/char_banks.ts;
// docs/sound_banks.md)
#define MOD_WHO_ALUCARD 1
#define MOD_WHO_RICHTER 2     // the PS1 costume
#define MOD_WHO_RICHTER_SAT 4 // the Saturn costume (MOD_RIC_COSTUME2)
#define MOD_WHO_MARIA_PSP 8   // MOD_MARIA_PSP
#define MOD_WHO_MARIA_SAT 16
#define MOD_WHO_ALL 0xFF
#define MOD_MARIA_BOSS_PSP()                                                   \
    (g_PlayableCharacter == PLAYER_ALUCARD &&                                  \
     (MOD_STATUS_FLAGS & MOD_FLAG_MARIA_BOSS_PSP))
// her PSP stats where the PSP's own record (PSP dra.bin enemy 0x190 "Maria
// Renard") differs from the mod's 0x198 (the Saturn boss's, HP 400 on both,
// weak DARK on both, no exp or drops): the CENP fight's damage (cen_psp/
// mod_cenp.c CenpDealDamage) and the Library page (lib/e_shop.c); her
// contact attack 25 is mod_cenp.c CENP_ATTACK
#define MOD_PSP_MARIA_ENEMY 0x198
#define MOD_PSP_MARIA_LEVEL 46
#define MOD_PSP_MARIA_DEFENSE 10
#define MOD_PSP_MARIA_STRONG 0x1000 // ELEMENT_HOLY
#define MOD_PSP_MARIA_IMMUNE 0x0200 // ELEMENT_STONE
