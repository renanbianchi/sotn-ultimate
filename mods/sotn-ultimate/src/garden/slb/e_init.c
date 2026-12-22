// SPDX-License-Identifier: AGPL-3.0-or-later
#include "slb.h"

void EntityBreakable(Entity*);
void EntityExplosion(Entity*);
void EntityPrizeDrop(Entity*);
void EntityDamageDisplay(Entity*);
void EntityRedDoor(Entity*);
void EntityIntenseExplosion(Entity*);
void EntitySoulStealOrb(Entity*);
void EntityRoomForeground(Entity*);
void EntityStageNamePopup(Entity*);
void EntityEquipItemDrop(Entity*);
void EntityRelicOrb(Entity*);
void EntityPersistentItemDrop(Entity*);
void EntityEnemyBlood(Entity*);
void EntityMessageBox(Entity*);
void EntityDummy(Entity*);
void EntityDummy(Entity*);
void EntityModSceneBlock(
    Entity*); // (EntityBackgroundBlock, ../mod_scene_block.h)
void EntityLockCamera(Entity*);
void EntityUnkId13(Entity*);
void EntityExplosionVariants(Entity*);
void EntityGreyPuff(Entity*);
void EntityModBossController(Entity*);
void EntityModBossDoor(Entity*);
void EntityModBoss(Entity*);
void EntityModBossSword(Entity*);
void EntityModBossBone(Entity*);
void EntityModBossBomb(Entity*);
void EntityModBossGhost(Entity*);
void EntityModBossDebris(Entity*);
void EntityModBossBeam(Entity*);
void EntityModBossWave(Entity*);
void EntityExplosionPuffOpaque(Entity*);
void EntityLifeUpSpawn(Entity*);

PfnEntityUpdate EntityUpdates[] = {
    EntityBreakable,
    EntityExplosion,
    EntityPrizeDrop,
    EntityDamageDisplay,
    EntityRedDoor,
    EntityIntenseExplosion,
    EntitySoulStealOrb,
    EntityRoomForeground,
    EntityStageNamePopup,
    EntityEquipItemDrop,
    EntityRelicOrb,
    EntityPersistentItemDrop,
    EntityEnemyBlood,
    EntityMessageBox,
    EntityDummy,
    EntityDummy,
    EntityModSceneBlock,
    EntityLockCamera,
    EntityUnkId13,
    EntityExplosionVariants,
    EntityGreyPuff,
    // Saturn port: the Skeleton Leader's fight
    EntityModBossController,
    EntityModBossDoor,
    EntityModBoss,
    EntityModBossSword,
    EntityModBossBone,
    EntityModBossBomb,
    EntityModBossGhost,
    EntityModBossDebris,
    EntityModBossBeam,
    EntityModBossWave,
    EntityExplosionPuffOpaque,
    EntityLifeUpSpawn,
};

// clang-format off
EInit g_EInitBreakable = {ANIMSET_OVL(1), 0x00, 0x00, PAL_NONE, ENEMY_BREAKABLE};
#include "../../../../../src/st/e_init_common.h"
EInit g_EInitEnemy3 = {ANIMSET_OVL(1), 0x00, 0x00, PAL_NONE, ENEMY_COMMON};
