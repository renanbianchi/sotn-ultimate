// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate: the Japanese dub's area name banners:
// the original Japanese banners (kanji over the English name) with the
// Japanese version's own reveal (the box shutters open, the text wipes in,
// then away to the left: src/st/e_stage_name_jp.h, drawn on both 128-px
// halves as the PSP does), for every area with a banner, the inverted
// castle's included (their Japanese save screen names).
//
// One file per area (BIN/ARC_F2.BIN, after the Bestiary's screen,
// MOD_JPB_SECTORS each, in the order of the resident's table
// build/us/mod/resident/jp_banners.h): the popup's code and the area's
// picture, read into the demo-key buffer (MOD_JPB_ADDR, as the Bestiary's)
// when an area with a banner loads and the Japanese dub is on.
//
// The resident (src/banners/jp_banner_load.c) holds the area's own popup
// (its entity id from the table) until the file is in, then hands it to
// the file's code; when the buffer is taken (the Bestiary, the Screen
// option's live switch), a popup still on screen ends.
#define MOD_JPB_ADDR 0x801E8000  // DEMO_KEY_PTR (the Bestiary's buffer)
#define MOD_JPB_MAGIC 0x3142504A // "JPB1"
#define MOD_JPB_MAGIC_STR "0x3142504A"
#define MOD_JPB_SECTORS 4 // each area's file (code + picture)
#define MOD_JPB_SIZE (MOD_JPB_SECTORS * 0x800)

typedef struct {
    u32 magic;
    u8 margin; // the text's left x on screen (it is centred: right = 256 - it)
    u8 stage;  // g_StageId
    u16 flag;  // the banner's "seen" byte in g_CastleFlags
    void (*entity)(Entity* self); // the popup
} ModJpbHead;
#define MOD_JPB_HEAD ((ModJpbHead*)MOD_JPB_ADDR)
