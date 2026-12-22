// SPDX-License-Identifier: AGPL-3.0-or-later
// Links into: the resident module (mods/sotn-ultimate/tools/build_resident.sh),
// its high part (with its one user, the JP banner loader; 2026-12-20).
//
// SOTN Ultimate: a file read into the demo-key buffer, borrowing the
// demo-key load (the Japanese dub's area banners, src/banners/
// jp_banner_load.c). A CD load pauses the drive, which ends a playing XA
// track while DRA still counts it as playing (silence, and the pause menu's
// suspend then kept the read file's place: 2026-12-14, the Reverse Mine
// and Caverns), so the caller reads while an area loads, before its music
// starts: g_IsUsingCd set at once, so DRA's Play_WaitStagePrg (waiting for
// the CD) waits for this read too.
#include <game.h>
#include "../../../../src/dra/dra.h" // CdFile

extern CdFile g_LbaBinDemokey; // src/dra/cd.c (the load borrowed)

static s32 g_ModBorrowLoc = 0; // the demo-key file's own sector, while we read

// read size bytes from sector loc into the demo-key buffer
void ModCdBorrow(u32 loc, u32 size) {
    g_ModBorrowLoc = g_LbaBinDemokey.loc;
    g_LbaBinDemokey.loc = loc;
    g_LbaBinDemokey.size = size;
    g_LoadOvlIdx = 0; // (DEMO_KEY_PTR)
    g_LoadFile = CdFile_DemoKey;
    g_CdStep = CdStep_LoadInit;
    g_IsUsingCd = 1;
}

// every frame: 1 while our read runs; once done, the demo-key file back
s32 ModCdBorrowDone(void) {
    if (!g_ModBorrowLoc) {
        return 0;
    }
    if (g_CdStep != CdStep_None) {
        return 1;
    }
    g_LbaBinDemokey.loc = g_ModBorrowLoc;
    g_LbaBinDemokey.size = 0x2000;
    g_ModBorrowLoc = 0;
    return 0;
}
