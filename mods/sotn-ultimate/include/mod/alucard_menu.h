// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate: the third hand (Holder), Alucard's Extra settings code in
// ARC_F2.BIN. Part of game_mod.h (included in place there, which include/game.h
// includes at file scope): not included on its own The Saturn's third hand
// ("Holder", its equipment[2]; mods/sotn-ultimate/src/items/mod_holder.h):
// Saturn balance, Alucard only. Its item id is kept in saveName[10] (name entry
// writes 0..9, the save summary copies 0..9; cleared at new game in
// InitStatsAndGear). Equip menu row MOD_HOLDER_SLOT (after the 7 retail slots),
// button config action 8 (default L2, virtual PAD_L2)
#define MOD_HOLDER_ITEM g_Status.saveName[10]
#define MOD_HOLDER_ON()                                                        \
    (!MOD_PS1_BALANCE() && g_PlayableCharacter == PLAYER_ALUCARD)
#define MOD_HOLDER_SLOT 7
// The pause menu System screen's "Ultimate settings" row (Alucard games):
// a popup with the Player Select's four Alucard options
// (mods/sotn-ultimate/src/mod_sysopt/ sysopt.c,
// mods/sotn-ultimate/tools/build_sysopt.sh). Its code follows Alucard's sprites
// in BIN/ARC_F2.BIN (retail ARC_F.BIN + the code, a new file at the disc's
// end: no file before it moves; src/dra/cd.c g_LbaBinAlucard loads it,
// MOD_ARC_F_LEN bytes from 0x8013C000 = up to the familiar overlay at
// 0x80170000, a RAM range only Alucard games use this way). DRA's three
// stubs (src/config_us.h) check the magic, its header's first word: the
// address its %hi loads, (ADDR + 0x8000) & ~0xFFFF (build_sysopt.sh checks
// it and that no other player file holds it there). Header: magic, the
// three entries, then the row's info bar text (menu.c D_800A2D48[7])
#define MOD_SYSOPT_ADDR 0x8016DBF0
#define MOD_SYSOPT_MAGIC 0x80170000
#define MOD_SYSOPT_MAGIC_STR "0x80170000"
#define MOD_SYSOPT_BAR_TEXT (MOD_SYSOPT_ADDR + 16)
// then the Exit row's question (src/pause_menu/exit_ask.h): its drawing and
// its buttons (tools/build_sysopt.sh checks the place)
#define MOD_SYSOPT_EXIT ((void**)(MOD_SYSOPT_ADDR + 56))
// the third hand's code there too (src/items/holder_code.c): its table in the
// file's last 16 bytes (tools/build_sysopt.sh): magic, use, food entity
#define MOD_HOLDER_TBL ((u32*)(0x80170000 - 16))
#define MOD_HOLDER_MAGIC 0x484F4C44
#define MOD_ARC_F_LEN 0x34000 // ARC_F2.BIN: up to 0x80170000
