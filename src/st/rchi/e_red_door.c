// SPDX-License-Identifier: AGPL-3.0-or-later
#include "rchi.h"

#if defined(MOD_ULTIMATE)
// the area name banner room's layout copy (rodata, after the stage's
// data section, which must not move)
#include "mod_layout.h"
#endif

extern u16 g_RedDoorTiles[2][8];

#include "../e_red_door.h"
