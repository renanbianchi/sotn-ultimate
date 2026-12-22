// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate resident module, high part: the menu overlay's movies'
// controller read. SEL's PlayMovie (src/st/sel/stream.c) runs its own loop
// and reads the BIOS's PadRead for Start / Cross, which gives nothing for a
// DualShock in analog mode: the Konami logo could not be skipped once
// auto-analog was on. SEL's ModSelMoviePad
// (src/main_menu/2C048_mod_player_select.h) passes the BIOS's value here
// (ModResHeader.moviePad). The game's frame timer stops while a movie
// plays, so this polls on each call (pad.c PadPoll)
#include <game.h>

s32 PadPoll(void);       // pad.c
extern u32 g_PadPressed; // pad.c

u32 ModMoviePad(u32 bios) {
    return PadPoll() ? (bios & 0xFFFF0000) | g_PadPressed : bios;
}
