// SPDX-License-Identifier: AGPL-3.0-or-later
#include "slb.h"
#define BG_BLOCK_NEEDS_SCALE
#include "../../../../../src/st/e_room_bg.h"
// room 2's scene: Classic or Ultimate look
#include "../mod_scene_block.h"

// Saturn port: the Skeleton Leader boss fight (Saturn STAGE_15 room 2, 0x44,
// 0x45, 0x26-0x2D), with the PS1's death puffs and Life Max Up (Saturn 0x46,
// 0x47)
#include "mod_boss_door.h"
#define MOD_BOSS_ANIMSET ANIMSET_OVL(13)
#define MOD_BOSS_DOOR_ANIMSET ANIMSET_OVL(14)
#define MOD_BOSS_DOOR_FRAME 1
#include "e_mod_boss.h"

// the puffs as in the Castle Entrance (params 3: the boss's fire); 1 and 2
// would use another stage's animset and are not used here
#define PAL_PUFF_OPAQUE_OFFSET MOD_PUFF_OPAQUE_OFFSET
#define PUFF_PARAMS_0                                                          \
    {                                                                          \
        ANIMSET_DRA(0xE), 0x0079, 0x0000, DRAW_TPAGE | DRAW_TPAGE2,            \
            puff_anim_one                                                      \
    }
#define PUFF_PARAMS_1 PUFF_PARAMS_0
#define PUFF_PARAMS_2 PUFF_PARAMS_0
#define PUFF_PARAMS_3                                                          \
    {                                                                          \
        ANIMSET_DRA(0xE), 0x0079, 0x0004, DRAW_TPAGE | DRAW_TPAGE2,            \
            puff_anim_one                                                      \
    }
#include "../../../../../src/st/e_explosion_puff_opaque.h"
#include "../../../../../src/st/e_life_up.h"
