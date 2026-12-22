// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate: what the resident (src/bestiary/bestiary_row.c) and the
// Bestiary's screen (src/bestiary/bestiary.c, read from the disc when it
// opens) share. A port of Gerardo (aquagon)'s Bestiary (his fork's
// src/menu/bestiary_blob.h); what differs here is where it lives:
// - the screen's code is read into the demo-key buffer and the save buffer
//   after it (DEMO_KEY_PTR 0x801E8000 - 0x801EBFFF: the credits and the
//   Screen switch borrow the same buffer; nothing uses either while the
//   pause menu is open), by the same demo-key load borrowing as the staff
//   roll's (src/credits/credits.c): no DRA change, and nothing of the
//   character's is overwritten (his familiar's code area is Richter's own
//   file in Richter's games);
// - its window is the Sound box's (MENU_DG_CFG_SOUND, set full screen while
//   the Bestiary is open, as the Exit row's question borrows it: DRA draws
//   its contents through the resident's exitSound);
// - the row is the resident's (the main box's 7th for Alucard, 4th for
//   Richter / the Marias, just above Exit), Ultimate only.
// The file is after the staff roll's text in BIN/ARC_F2.BIN
// (build_bestiary.sh writes build/us/mod/bestiary/best_loc.h).
#ifndef BESTIARY_H
#define BESTIARY_H
#define MOD_BEST_ADDR 0x801E8000  // DEMO_KEY_PTR
#define MOD_BEST_SIZE 0x4000      // up to the CD buffer at 0x801EC000
#define MOD_BEST_MAGIC 0x54534542 // "BEST"
#define MOD_BEST_MAGIC_STR "0x54534542"
typedef struct {
    s32 own;   // the window is the Bestiary's (until it has shut)
    s32 page;  // 1: an enemy's page
    s32 cur;   // the list's cursor
    s32 top;   // its first row shown
    s32 fresh; // the Bestiary was just entered
    s32 left;  // the screen was left (Triangle): the resident's cleanup
} ModBestShared;
typedef struct {
    u32 magic;
    void (*screen)(MenuContext* ctx, ModBestShared* sh);
} ModBestBlob;
#define MOD_BEST_BLOB ((ModBestBlob*)MOD_BEST_ADDR)

// (src/dra/dra.h MENU_DG_MAIN, MENU_DG_BG, MENU_DG_CFG_SOUND; menu.h
// MENU_STEP_OPENED: the screen's file does not include DRA's headers)
#define BEST_DG_MAIN 0
#define BEST_DG_BG 1
#define BEST_DG_WIN 11
#define BEST_STEP_OPENED 0x10
#define MOD_STEP_BEST 0x7F // (no DRA case: the menu waits)

static const char g_BestName[] = _S("Bestiary");
// (his Retrans text option: not in this build)
#define BEST_RT() 0
#define BEST_NAME_W 64
#endif
