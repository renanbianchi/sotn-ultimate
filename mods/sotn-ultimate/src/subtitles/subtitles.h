// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate resident module: what the subtitle engine's two halves share
// (subtitles_scan.c, the resident's low part: the sound queues and the
// language pack's lines; subtitles.c, the high part: placement and drawing)
#ifndef SUBTITLES_H
#define SUBTITLES_H

// a line of the block (tools/gen_subtitles.py: "SUB1", u16 count, u16 0,
// the lines, their texts; text offsets from the block's start)
typedef struct {
    u16 id;     // the sound / voice id PlaySfx gets
    u16 frames; // shown this long (the clip + a margin)
    u8 stage;   // where it plays: g_StageId,
    u8 mask;    // and MOD_STATUS_FLAGS & mask == value (the dub, the
    u8 value;   // Maria boss's version)
    u8 who;     // SUB_W_*
    u16 text;   // its text: an offset from the block's start
    u16 box;    // its Librarian's-box version (0: none)
} ModSub;
#define SUB_MAGIC 0x31425553 // "SUB1"

// a line in pages: SUB_PAGE then a byte, the frame / 2 (from the line's
// start) the next page shows from (tools/gen_subtitles.py)
#define SUB_PAGE 1
const char* ModSubPage(void); // subtitles_scan.c: the page shown now
extern s16 g_SubFrames;
extern s16 g_SubTimer;
extern const char* g_SubText;
extern const char* g_SubBox;
extern u8 g_SubShop;
extern u8 g_SubWho;

#endif
