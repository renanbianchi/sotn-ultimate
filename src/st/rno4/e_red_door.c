// SPDX-License-Identifier: AGPL-3.0-or-later
#include "rno4.h"

#include "../e_red_door.h"

#if defined(MOD_ULTIMATE)
// Saturn port: room table copies and the room's layout with the red door
// (rodata, after the stage's data section, which must not move)
#include "mod_rooms.h"
#include "mod_layout.h"
#include "mod_layout2.h"
#endif
