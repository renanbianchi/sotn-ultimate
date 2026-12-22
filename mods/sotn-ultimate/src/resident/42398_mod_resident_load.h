// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate: included by src/dra/42398.c (at file scope, in place)
// The resident module (game_mod.h MOD_RES_ADDR; mods/sotn-ultimate/src/
// resident/): BIN/ULTIMATE.BIN read once at boot, before DRA uses the CD,
// the way main.exe reads DRA (src/main/main.c: set the place, read, wait).
// Its RAM is never written by the game, so it stays for the whole session
// main.exe's libcd (config/symbols.us.txt; main.exe is retail, so these never
// move). DRA's link only lists the libcd calls retail DRA makes (splat's
// undefined_funcs_auto), which do not include these two
#define MOD_CD_READ ((int (*)(int, u_long*, int))0x8001C080) // CdRead
#define MOD_CD_READ_SYNC ((int (*)(int, u_char*))0x8001C188) // CdReadSync
#ifndef OFF_BIN_ULTIMATE
#define OFF_BIN_ULTIMATE 0 // (the first compile, before the disc's sectors)
#endif
static void ModResidentLoad(void) {
    CdlLOC loc;
    s32 i;

    MOD_RES->magic = 0;
    for (i = 0; OFF_BIN_ULTIMATE && i < 4; i++) {
        CdIntToPos(OFF_BIN_ULTIMATE, &loc);
        CdControl(CdlSetloc, (u_char*)&loc, NULL);
        MOD_CD_READ(MOD_RES_LEN / 0x800, (u_long*)MOD_RES_ADDR, CdlModeSpeed);
        MOD_CD_READ_SYNC(0, NULL);
        if (MOD_RES->magic == MOD_RES_MAGIC) {
            // its high part (game_mod.h MOD_RES_HI_ADDR): the module reads it
            MOD_RES->boot(OFF_BIN_ULTIMATE);
            break;
        }
    }
}
