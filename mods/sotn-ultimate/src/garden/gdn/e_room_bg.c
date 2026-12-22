// SPDX-License-Identifier: AGPL-3.0-or-later
#include "gdn.h"
#define BG_BLOCK_NEEDS_SCALE
#include "../../../../../src/st/e_room_bg.h"
// room 2's scene: Classic or Ultimate look
#include "../mod_scene_block.h"

// Saturn port: the PS1 enemies in the Garden (Saturn STAGE_15 0x36 and 0x20)
extern EInit g_EInitThornweed;
extern EInit g_EInitCorpseweed;
extern EInit g_EInitCorpseweedProjectile;
#define CORPSEWEED_TPAGE MOD_THORNWEED_TPAGE
#define CORPSEWEED_PAL PAL_THORNWEED_CORPSEWEED
#define CORPSEWEED_PROJ_PAL (PAL_THORNWEED_CORPSEWEED + 3)
#include "../../../../../src/st/e_thornweed_corpseweed.h"

extern EInit g_EInitSlinger;
extern EInit g_EInitSlingerPieces;
extern EInit g_EInitSlingerRib;
#include "../../../../../src/st/e_slinger.h"

// Saturn port: the Red Gargoyle (Saturn STAGE_15 0x23-0x25)
#define MOD_GARGOYLE_ANIMSET ANIMSET_OVL(7)
#include "../../enemies/e_mod_gargoyle.h"

// Saturn port: the Skeleton Breeder and its Skeleton Beast (Saturn 0x40-0x43)
#define MOD_SKBREEDER_ANIMSET ANIMSET_OVL(8)
#include "../../enemies/e_mod_skeleton_breeder.h"

// Saturn port: the Water Leaper and its spawner (Saturn 0x34-0x35)
#define MOD_LEAPER_ANIMSET ANIMSET_OVL(9)
#include "../../enemies/e_mod_leaper.h"

// Saturn port: the Gardener, its thrown shears and its shears hitbox (Saturn
// 0x3D-0x3F)
#define MOD_GARDENER_ANIMSET ANIMSET_OVL(10)
#include "../../enemies/e_mod_gardener.h"

// Saturn port: the Human Face Tree, its faces, falling faces, blood, leaves
// and trunk base (Saturn 0x2E-0x33)
#define MOD_TREE_ANIMSET ANIMSET_OVL(11)
#include "e_mod_tree.h"

// Saturn port: the Man Eater and its burst pieces (Saturn 0x3B-0x3C)
#define MOD_MANEATER_ANIMSET ANIMSET_OVL(12)
#include "../../enemies/e_mod_maneater.h"
