// SPDX-License-Identifier: AGPL-3.0-or-later
// Links into: the resident module (mods/sotn-ultimate/tools/build_resident.sh),
// called from resident.c ModResFrame every frame of play.
//
// Saturn port: the menu text that follows the Dub row (PSP text with the PSP
// and JP dubs, the PS1's with the PS1 dub;
// mods/sotn-ultimate/tools/gen_menu_text.py). SEL leaves both versions of each
// string and its address in g_ModDub.text (main_menu/2C048_mod_player_select.h
// ModDubTextCopy); the chosen one is written over DRA's string (each fits the
// PS1 string's bytes). Until 2026-12-09 DRA did this every frame
// (game_handlers.c ModApplyDubText); here it runs when the Dub changes, or
// SEL has filled the table again (a new game, a load), or DRA was read
// again; DRA is back to retail there. The JP dub also gets its text pack.
#include <game.h>

// (-1: apply again; resident.c ModResBoot sets it when DRA is read again,
// its retail strings back)
s8 g_DubTextWas __attribute__((section(".data"))) = -1;
static u32 g_DubTextCount __attribute__((section(".data"))) = 0;

// The JP dub's text pack (mods/sotn-ultimate/tools/gen_jp_retrans.py: the
// 2009 fan retranslation's names / descriptions that fit the PS1 font; table
// places found by Gerardo, aquagon-drag): read at boot into MOD_LANG_AREA
// (resident.c ModResBoot). Each entry: a DRA name / description pointer,
// its text in the pack, and the retail pointer (kept here the first time)
typedef struct {
    const u8** field;
    const u8* text;
    const u8* retail;
} ModJpText;

static void ModJpTextApply(s32 jp) {
    u32* pack = (u32*)MOD_LANG_AREA;
    ModJpText* e = (ModJpText*)(pack + 2);
    s32 n;

    if (pack[0] != MOD_JP_TEXT_MAGIC) {
        return;
    }
    for (n = pack[1]; n; n--, e++) {
        if (!e->retail) {
            e->retail = *e->field;
        }
        *e->field = jp ? e->text : e->retail;
    }
}

void ModEnemyNameFix(void); // enemies/enemy_names.c
void ModDubTextApply(void) {
    ModDubText* t = &g_ModDub.text;
    const u8* s;
    u8* d;
    s32 i, n, dub, count;

    // 0 PS1, 1 PSP, 2 JP
    dub = MOD_JP_DUB_ON() ? 2 : MOD_PSP_DUB_ON() != 0;
    count = t->magic == MOD_DUB_TEXT_MAGIC ? t->count : 0;
    if (dub == g_DubTextWas && count == g_DubTextCount) {
        return;
    }
    for (i = 0; i < count; i++) {
        d = t->e[i].dst;
        s = t->e[i].src[dub != 0];
        n = t->e[i].len; // (never 0: every entry is a string; do-while
        do {             // keeps the low part in its size, 2026-12-16)
            *d++ = *s++;
        } while (--n);
    }
    ModJpTextApply(dub == 2);
    ModEnemyNameFix(); // (enemies/enemy_names.c, the high part)
    g_DubTextWas = dub;
    g_DubTextCount = count;
}

// A down-right arrow for the descriptions (the JP dub's wolf dash relic,
// 2026-12-10): they're drawn with the BIOS kanji font (DRA
// func_80106A28 asks Krom2RawAdd for each character), which has no
// diagonal arrows. Its glyph, in the BIOS arrows' style (1 px line, a two-arm
// head), is given for SJIS 0x81AD (unassigned: the BIOS has nothing there).
// main.exe's Krom2RawAdd stub (li t2, 0xB0; jr t2; li t1, 0x51), which only
// func_80106A28 calls, jumps here; all else goes on to the BIOS as before.
// In memory only (the PT-BR disc hooks the same stub for its own glyphs)
#define MOD_GLYPH_DIAG 0x81AD
#define KROM2RAWADD ((volatile u32*)0x80015218)
#define FLUSH_CACHE ((void (*)(void))0x800192CC)
static const u8 g_ModGlyphDiag[30] __attribute__((aligned(4))) = {
    0x00, 0x00, 0x40, 0x00, 0x20, 0x00, 0x10, 0x00, 0x08, 0x00,
    0x04, 0x00, 0x02, 0x00, 0x01, 0x00, 0x00, 0x80, 0x00, 0x44,
    0x00, 0x24, 0x00, 0x14, 0x00, 0x0C, 0x00, 0x7C, 0x00, 0x00};
// the stub's own BIOS call (B0h function 51h)
void* ModKromBios(s32 ch);
__asm__(".pushsection .text\n.align 2\n.set push\n.set noreorder\n.globl "
        "ModKromBios\nModKromBios:\n"
        "li $t2, 0xB0\n"
        "jr $t2\n"
        "li $t1, 0x51\n"
        ".set pop\n.popsection\n");
static void* ModKrom(s32 ch) {
    if (ch == MOD_GLYPH_DIAG) {
        return (void*)g_ModGlyphDiag;
    }
    return ModKromBios(ch);
}

void ModKromHook(void) {
#if !defined(MOD_PTBR)
    u32 j = 0x08000000 | (((u32)ModKrom >> 2) & 0x03FFFFFF);

    if (KROM2RAWADD[0] != j) {
        KROM2RAWADD[0] = j;
        KROM2RAWADD[1] = 0; // (the jump's delay slot)
        FLUSH_CACHE();
    }
#endif
}
