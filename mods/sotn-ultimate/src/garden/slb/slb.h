// SPDX-License-Identifier: AGPL-3.0-or-later
#include <stage.h>

// Saturn port: the Skeleton Leader's boss stage, the Underground Garden's room
// 2 (Saturn STAGE_15, cell (21,44)) as a stage of its own, built from the
// Garden's sources (mods/sotn-ultimate/src/garden/gdn) and its asset pipeline
// (mods/sotn-ultimate/tools/slb_assets.py, build_slb.sh); stage STAGE_TE5,
// the unused retail TE5 files (src/dra/lba_stage.c).
#define STAGE_IS_SLB

// Saturn port: the Saturn-only music
// (mods/sotn-ultimate/tools/gen_saturn_music.py)
#include "../../../../../src/dra/mod_xa_music.h"
#define MOD_BOSS_MUSIC MU_MOD_SKELETON_LEADER
#define MOD_GDN_STAGE_MUSIC MU_MOD_UNDERGROUND_GARDEN
// the boss stage's own sound bank (the boss's two Saturn sounds and the
// reward jingle's instrument: mods/sotn-ultimate/tools/builder/src/
// stage_sounds.ts, key "slb")
#include "mod_slb_sfx.h"

enum Palettes {
    PAL_NONE = 0,
};

// the Garden's ids up to E_GREY_PUFF, then the boss's
typedef enum EntityID {
    E_NONE,
    E_BREAKABLE,
    E_EXPLOSION,
    E_PRIZE_DROP,
    E_NUMERIC_DAMAGE,
    E_RED_DOOR,
    E_INTENSE_EXPLOSION,
    E_SOUL_STEAL_ORB,
    E_ROOM_FOREGROUND,
    E_STAGE_NAME_POPUP,
    E_EQUIP_ITEM_DROP,
    E_RELIC_ORB,
    E_PERSISTENT_ITEM_DROP,
    E_ENEMY_BLOOD,
    E_MESSAGE_BOX,
    E_DUMMY_0F,
    E_DUMMY_10,
    E_ID_11,
    E_ID_12,
    E_ID_13,
    E_EXPLOSION_VARIANTS,
    E_GREY_PUFF,
    // Saturn port: the boss fight (Saturn 0x44, 0x45, 0x26-0x2D;
    // e_mod_boss.h), its death puffs and the Life Max Up (PS1 entities)
    E_MOD_BOSS_CONTROLLER,
    E_MOD_BOSS_DOOR,
    E_MOD_BOSS,
    E_MOD_BOSS_SWORD,
    E_MOD_BOSS_BONE,
    E_MOD_BOSS_BOMB,
    E_MOD_BOSS_GHOST,
    E_MOD_BOSS_DEBRIS,
    E_MOD_BOSS_BEAM,
    E_MOD_BOSS_WAVE,
    E_EXPLODE_PUFF_OPAQUE,
    E_LIFE_UP_SPAWN,
} EntityID;
#define E_EXPLOSION_PUFF_OPAQUE E_EXPLODE_PUFF_OPAQUE

// the boss's death fire palette (mods/sotn-ultimate/tools/gdn_assets.py)
#include "mod_psx_sprites.h"

extern EInit g_EInitLockCamera;
extern EInit g_EInitObtainable;
extern EInit g_EInitParticle;
extern EInit g_EInitInteractable;
extern EInit g_EInitCommon;
