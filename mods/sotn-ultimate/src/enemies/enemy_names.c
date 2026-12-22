// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate resident module (high part): enemy name fixes that need no
// new text. The US PS1 release (and the PSP's, same records) swapped the
// names of records 0xE9 "Ctulhu" and 0xEC "Malachi":
// their name pointers are exchanged. Called by pause_menu/dub_text.c
// ModDubTextApply whenever the dub's text is applied, after the JP pack:
// with the JP dub that record is the pack's "Devil" (Evil for the other),
// so the first-letter check leaves the JP dub's own names alone, and
// running it again changes nothing.
#include <game.h>

extern EnemyDef g_EnemyDefs[]; // src/dra (DRA's table)
#define CH_C ('C' - 0x20)      // (the names' _S encoding)

void ModEnemyNameFix(void) {
    const char* t = g_EnemyDefs[0xE9].name;

    if ((u8)t[0] == CH_C) {
        g_EnemyDefs[0xE9].name = g_EnemyDefs[0xEC].name;
        g_EnemyDefs[0xEC].name = t;
    }
}
