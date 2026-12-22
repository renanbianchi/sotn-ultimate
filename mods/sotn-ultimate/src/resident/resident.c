// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate resident module: the mod's self-contained systems, out of
// DRA, in the RAM no one uses between main.exe's BSS and DRA
// (game_mod.h MOD_RES_ADDR, 0x80099000). BIN/ULTIMATE.BIN, read once at
// boot by DRA (42398_mod_resident_load.h); DRA calls ModResFrame once per
// frame of play (src/dra/game_handlers.c HandlePlay, MOD_RES_FRAME) when
// the header's magic is there. Built against the built DRA's addresses by
// mods/sotn-ultimate/tools/build_resident.sh (this file first: its header
// starts the module).
//
// This file: the table DRA, the menus and the stages call through, the boot,
// and what runs each frame. The systems themselves live in their features'
// folders (src/<feature>/; build_resident.sh lists the files).
#include <game.h>

// the systems, by the folder they live in (src/)
void ModDemoBalance(void);    // demo/demo.c
void ModCharBanksApply(void); // characters/shared/char_banks.c
void ModRbo6Kneel(void);      // characters/shared/dracula_intro.c
void ModRicGroundKick(void);  // characters/richter/ric_moves.c
void ModCharTrail(void);
void ModDubTextApply(void); // pause_menu/dub_text.c
void ModKromHook(void);
void ModPortraitVram(void);  // pause_menu/exit.c
void ModScreenDefault(void); // screen/screen_default.c
void ModFullScreen(void);    // screen/fullscreen.c
void ModHandOrder(void);     // items/hand_order.c
void ModLevelSync(void);     // progression/vessel.c
void ModVessel(void);
void ModApplyBalance(void); // balance/balance.c
void ModJewelRoom(void);    // balance/jewel.c
void ModMinimap(void);      // minimap/minimap.c
void ModMapShaftCell(void);
void ModMapPercent(void);
void ModSubtitles(void); // subtitles/subtitles.c
void ModInvMusic(void);  // audio/inv_music.c
extern s8 g_DubTextWas;  // pause_menu/dub_text.c

// the header DRA reads (first in .text, at MOD_RES_ADDR; game_mod.h
// ModResHeader): the frame entry, the controller read (pad.c), Richter's
// cut moves (ric_moves.c)
__asm__(
    ".text\n"
    ".word " MOD_RES_MAGIC_STR "\n"
    ".word ModResFrame\n"
    ".word ModPadRead\n"
    ".word ModRicMoves\n"
    ".word g_ModSoundTracks\n"
    ".word ModXaLoop\n"
    ".word ModCredits\n"
    ".word ModResJpSfx\n"
    ".word ModResHudHearts\n"
    ".word ModResHearts\n"
    ".word ModResBalance\n"
    ".word ModResStats\n"
    ".word ModResLevels\n"
    ".word 0\n" // levelFlags (vessel.c ModLevelSync)
    ".word ModResFrameName\n"
    ".word ModResFileTag\n"
    ".word ModResMapCell\n"
    ".word ModResBoot\n"
    ".word ModMainDraw\n"  // exit.c
    ".word ModExitSound\n" // exit.c
    ".word ModOptRows\n"   // src/pause_menu/options.c
    ".word ModOptDraw\n"
    ".word ModOptInput\n"
    ".word ModCharBanksApply\n" // characters/shared/char_banks.c
    ".word 0\n"                 // optScreen (options.c ModOptDraw)
    ".word ModMoviePad\n"       // input/pad.c
    // the high part's first word (build_resident.sh puts .hi_head first
    // at MOD_RES_HI_ADDR)
    ".section .hi_head,\"a\"\n"
    ".word " MOD_RES_HI_MAGIC_STR "\n"
    ".text\n");

// main.exe's libcd (retail main.exe: these never move), as DRA's boot read
// (42398_mod_resident_load.h)
#define MOD_CD_READ ((int (*)(int, u_long*, int))0x8001C080) // CdRead
#define MOD_CD_READ_SYNC ((int (*)(int, u_char*))0x8001C188) // CdReadSync

// The high part (game_mod.h MOD_RES_HI_ADDR): the file's sectors after the
// low part, read at boot right after DRA read the low one (the CD is free
// then: no music yet). Tried up to four times, as DRA does
void ModResBoot(s32 lba) {
    CdlLOC loc;
    s32 i;

    *(u32*)MOD_RES_HI_ADDR = 0;
    for (i = 0; i < 4 && *(u32*)MOD_RES_HI_ADDR != MOD_RES_HI_MAGIC; i++) {
        CdIntToPos(lba + MOD_RES_LEN / 0x800, &loc);
        CdControl(CdlSetloc, (u_char*)&loc, NULL);
        MOD_CD_READ(
            MOD_RES_HI_LEN / 0x800, (u_long*)MOD_RES_HI_ADDR, CdlModeSpeed);
        MOD_CD_READ_SYNC(0, NULL);
    }
#if !defined(MOD_PTBR) // (the PT-BR disc keeps its own pack there)
    // the JP dub's text pack (gen_jp_retrans.py, after the high part in the
    // file; dub_text.c): checked by its magic there, no retry needed (the
    // JP dub falls back to the PSP wording)
    *(u32*)MOD_LANG_AREA = 0;
    CdIntToPos(lba + (MOD_RES_LEN + MOD_RES_HI_LEN) / 0x800, &loc);
    CdControl(CdlSetloc, (u_char*)&loc, NULL);
    MOD_CD_READ(
        MOD_LANG_AREA_LEN / 0x800, (u_long*)MOD_LANG_AREA, CdlModeSpeed);
    MOD_CD_READ_SYNC(0, NULL);
#endif
    ModKromHook();     // dub_text.c: the descriptions' down-right arrow
    g_DubTextWas = -1; // DRA's strings are retail again: the Dub text too
    // a reload of DRA (it reads this file again: after the castle-turning
    // video, 2026-12-04) puts DRA's stage table back to the retail
    // area files, and the next area can load before ModResFrame runs: the
    // Screen "Full" files go back in now (fullscreen.c)
    if (*(u32*)MOD_RES_HI_ADDR == MOD_RES_HI_MAGIC) {
        ModFullScreen();
    }
}

void ModResFrame(void) {
    ModDemoBalance(); // (first: everything after reads the balance)
    // the character sound banks every frame of play, before the frame's
    // stage load: SEL applies them at its frame's start, before its input,
    // so a save picked (or a character confirmed) on SEL's last frame left
    // the previous game's banks: Saturn Richter got the ride bank, whose
    // cache is another track's, so his Entrance loop had its gap again (player
    // report 2026-12-19, GDB: the bank's track 0x23B, his 0x23D)
    // (and the Entrance's song after a costume swap: ModCharSwapMusic)
    ModCharBanksApply();
    ModDubTextApply(); // (the Dub's menu text; was DRA's)
    ModScreenDefault();
    ModHandOrder();
    ModFullScreen();
    ModLevelSync();
    ModRbo6Kneel();
    ModApplyBalance();
    ModMinimap();
    ModMapShaftCell();
    ModMapPercent();
    ModSubtitles();
    ModJewelRoom();
    ModInvMusic();
    ModVessel();
    ModRicGroundKick(); // ric_moves.c (his ground Spin Kick's landing)
    ModPortraitVram();  // exit.c (their menu portrait's VRAM rows back)
    ModCharTrail();     // ric_moves.c (his / the Marias' trail)
}
