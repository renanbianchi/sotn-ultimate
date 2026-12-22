// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate: the Saturn's new stages (Garden, Prison, Skeleton Leader),
// their teleports. Part of game_mod.h (included in place there, which
// include/game.h includes at file scope): not included on its own The Saturn's
// new stages take unused stage slots (normal / inverted castle pairs must be X
// / X | 0x20). Underground Garden = 0x11, built as the unused TE1 disc files
// (mods/sotn-ultimate/tools/build_gdn.sh).
#define MOD_STAGE_GDN 0x11
// Saturn port: the Cursed Prison (Saturn STAGE_16), in the unused stage
// slot 0x10 (STAGE_NO0_ALT, referenced nowhere), built as the TE2 files
#define MOD_STAGE_PRS 0x10
// Saturn port: the inverted castle's pair (RSTAGE15 / RSTAGE16), forced to
// X | STAGE_INVERTEDCASTLE_FLAG: the shared teleport table serves both
// castles. Soul Prison = 0x30 (TE4 files,
// mods/sotn-ultimate/tools/build_rprs.sh), Hell Garden = 0x31 (TE3 files,
// mods/sotn-ultimate/tools/build_rgdn.sh). lba rows 0x30/0x31 were unused
// fillers.
#define MOD_STAGE_RPRS 0x30
#define MOD_STAGE_RGDN 0x31
#if MOD_STAGE_RPRS != (MOD_STAGE_PRS | STAGE_INVERTEDCASTLE_FLAG) ||           \
    MOD_STAGE_RGDN != (MOD_STAGE_GDN | STAGE_INVERTEDCASTLE_FLAG)
#error "the inverted stages must be the normal ones | 0x20"
#endif
// The Hell Garden (MOD_STAGE_RGDN) exists on the disc (was used by the old
// Saturn-stage Library card test chain; unused now)
#define MOD_HAS_RGDN
// New teleports (D_800A245C in src/dra/5087C.c), appended after the 131
// retail ones (0x00..0x82; src/dra/5087C.c asserts the count). As on the
// Saturn: Castle Entrance shaft (2,44) and the warp room (2,45) lead into the
// Garden, and back.
#define MOD_TP_FIRST 0x83
#define MOD_TP_NP3_TO_GDN 0x83
#define MOD_TP_GDN_TO_NP3 0x84
#define MOD_TP_GDN_TO_WRP 0x85
#define MOD_TP_WRP_TO_GDN 0x86
// the Cursed Prison's links (Saturn teleports 0x49..0x4C)
#define MOD_TP_NO4_TO_PRS 0x87
#define MOD_TP_PRS_TO_NO4 0x88
#define MOD_TP_NO0_TO_PRS 0x89
#define MOD_TP_PRS_TO_NO0 0x8A
// the first visit's Entrance (NO3) shaft into the Garden (the Saturn's
// STAGE_0X has the shaft too)
#define MOD_TP_NO3_TO_GDN 0x8B
// Saturn port: the Skeleton Leader's room (the Garden's room 2, cell (21,44))
// is a stage of its own, the boss stage, in the unused retail stage slot
// STAGE_TE5 with the TE5 disc files (mods/sotn-ultimate/tools/slb_assets.py,
// build_slb.sh). DRA's teleport table has no room for two more: both ways
// use the retail debug teleport 0x7E ({16, 132, room 0, STAGE_TE1}: only the
// TE rows' start-in-stage field names it, never in play), which the stage
// being left writes in RAM every frame (both stages' st_update.c): into the
// boss stage's room 0 by its left edge, back into the Garden's room 3 by its
// right edge (room 3 is (17,44)-(20,44), 4 screens). The doorway's floor is
// the Garden's standard door height (as MOD_TP_NP3_TO_GDN's)
#define MOD_STAGE_SLB STAGE_TE5
#define MOD_TP_BOSS_STAGE 0x7E
#define MOD_SLB_DOOR_X 16
#define MOD_GDN_BOSS_DOOR_X (4 * 256 - 16)
#define MOD_GDN_BOSS_DOOR_Y 132
#define MOD_GDN_BOSS_DOOR_ROOM 3
// the castle flag (collectible bit numbering: g_CastleFlags[0x100 + bit / 8])
// that keeps the Skeleton Leader beaten (no PS1 time-attack event for him;
// the Saturn's was its own event 22): g_CastleFlags[0x167] bit 7
#define MOD_GDN_BOSS_FLAG 831
#define MOD_GDN_BOSS_BEATEN()                                                  \
    (g_CastleFlags[0x100 + (MOD_GDN_BOSS_FLAG >> 3)] &                         \
     (1 << (MOD_GDN_BOSS_FLAG & 7)))
