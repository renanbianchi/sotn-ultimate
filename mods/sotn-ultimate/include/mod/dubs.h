// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate: the dubs (PS1 / PSP / JP), their voice ranges. Part of
// game_mod.h (included in place there, which include/game.h includes at file
// scope): not included on its own PSP dub toggle (Player Select, every
// character): bit set = the PS1 dub and script ("classic"), clear = the PSP
// English dub and script, so retail and older mod saves (0) get the PSP dub.
// Voices: src/dra/sound.c ModXaConfig (the PSP recordings' table:
// mods/sotn-ultimate/tools/repack_xa.py); scripts: the stages'
// SetCutsceneScript swaps a retail script for its PSP copy (generated
// mod_psp_script.h, mods/sotn-ultimate/tools/psp_script.py; CEN: mod_psp_cen.h)
#define MOD_FLAG_PS1_DUB 8
#define MOD_PSP_DUB_ON() (!(MOD_STATUS_FLAGS & MOD_FLAG_PS1_DUB))
// PSP Maria game: her two subweapon slots are stored in the two-slot layout
// (mods/sotn-ultimate/src/characters/maria_psp/mar2.c: D_80097C40 = front,
// subWeapon = back). Clear = a new game (SEL rewrites the byte) or a save from
// before the two slots (subWeapon = her only subweapon, D_80097C40 = anything:
// it is Alucard's Muramasa counter): MarPsxInit converts that (back = the Doll,
// as a PSP new game) and sets the bit
#define MOD_FLAG_MARIA_SUB2 0x10
#define MOD_PSP_XA_FIRST 0x358 // first / last voice id with a PSP version
#define MOD_PSP_XA_LAST 0x532
// The third dub, "JP" (Player Select "Dub" row: PSP / PS1 / JP): the
// Japanese voices (the PSP's Japanese recordings; Maria's CEN scene: the
// Saturn's takes) with the PSP English script as subtitles. Bit set and
// MOD_FLAG_PS1_DUB clear = JP; MOD_PSP_DUB_ON() stays true (the PSP script
// copies, and the PSP sound banks where the Japanese clips are the same);
// the voices (sound.c ModXaConfig), the grunts and the banks whose clips
// differ (BIN/JP_SD.BIN, src/dra/cd.c) check MOD_JP_DUB_ON() first
#define MOD_FLAG_JP_DUB 0x20
#define MOD_JP_DUB_ON()                                                        \
    ((MOD_STATUS_FLAGS & (MOD_FLAG_PS1_DUB | MOD_FLAG_JP_DUB)) ==              \
     MOD_FLAG_JP_DUB)
