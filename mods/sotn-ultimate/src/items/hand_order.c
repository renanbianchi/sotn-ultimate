// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate resident module: the Saturn's order of the hand items.
#include <game.h>

// Saturn port, every balance: the hand items in the Saturn's order. The
// menu's sort keeps g_Status.equipHandOrder inside each category, and DRA's
// InitStatsAndGear writes the id order; the Saturn inserted its new hand
// items among the retail ones (its ids 70, 71, 169) where the port appends
// them (169, 170, 171; 172..175 last on both: tools/gen_saturn_items.py
// saturn_id): 0..69, 169, 170, 70..166, 171, 167, 168, 172..175. Written in
// play once the order is still the id order (a new game; an older save in
// that order too: only those five items move). From the SOTN Ultimate
// add-on (Gerardo, aquagon-drag; there in SEL and DRA, which have no room).
// Only while all of 70..171 still hold their own ids: the rewrite is then a
// reshuffle of those ids. Checking 70 and 169 alone also rewrote orders
// AddToInventory had moved (an older save in play): an id twice, another
// gone (player report 2026-12-15; SEL's load repairs those saves:
// src/save_mgr.h ModFixHandOrder)
void ModHandOrder(void) {
    u8* o = g_Status.equipHandOrder;
    s32 i, id;

    if (g_GameState != Game_Play) {
        return;
    }
    for (i = 70; i < 172; i++) {
        if (o[i] != i) {
            return;
        }
    }
    for (i = 70; i < 172; i++) {
        if (i < 72) {
            id = i + 99;
        } else if (i < 169) {
            id = i - 2;
        } else if (i == 169) {
            id = 171;
        } else {
            id = i - 3;
        }
        o[i] = id;
    }
}
