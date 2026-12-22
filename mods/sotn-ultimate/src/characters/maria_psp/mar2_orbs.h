// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate (PSP Maria): the life orbs of her Genbu Item Crash as on the
// PSP (included by mar2.c; user bug report 2026-12-05).
//
// The PSP's stages run their Soul Steal orbs (E_SOUL_STEAL_ORB, the orbs an
// attack with hit effect 2 knocks out of an enemy: the crash's vortex) their
// own way in a Maria game (src/st/e_particles_maria.h, compiled for the PSP
// only): the orb flies into the turtle (g_Player.unk20 while unk5C) and adds
// to g_Player.unk24, and it sets g_Player.unk28 to the second behaviour. At
// the crash's end Maria's own orb (E_UNK_18, func_pspeu_092BFF78, which
// calls unk28) flies from the turtle to her; on reaching her it clears
// unk2C and the crash (EntityMariaTurtleCrash step 6) heals unk24 at once,
// with the heal sound. The PS1 stages have only Alucard's orb (a heal of 8
// per orb, through healKind, which her handler runs silently) and unk28 is
// never set, so her orb did nothing and stayed in its slot.
//
// Here, from her overlay (no stage code: E_SOUL_STEAL_ORB is 7 in every
// stage, ours included): each frame a stage orb in its slots (160-191) that
// has started is switched to Mar2OrbAbsorb (the PSP's func_psp_0923AD68 from
// its step 1; the stage's own step 0 already set it up, and its hitbox only
// opens at frame 16) and unk28 to Mar2OrbHeal (func_psp_0923B2F0). Each orb
// adds 8, not the PSP's 4: the heal per orb Alucard's orb gives (user: "the
// character is already hard as-is"). Her orb with no unk28 (the crash hit
// nothing, on the PSP too) is cleared instead of staying in its slot.

#define MAR2_E_SOUL_STEAL_ORB 7 // every stage's (stage enums)
#define MAR2_ORB_HEAL 8         // per orb (the PSP: 4)

// the stages' helpers the PSP code uses (src/st/st_common.h, animate_entity.h)
static u16 Mar2OrbAngle(Entity* a, Entity* b) {
    return ratan2(b->posY.i.hi - a->posY.i.hi, b->posX.i.hi - a->posX.i.hi);
}

static u16 Mar2OrbTurn(u16 delta, u16 base, u16 target) {
    u16 diff = (s16)(target - base);
    u16 ret = diff & 0x800 ? (0x800 - diff) & 0x7FF : diff;

    if (ret > delta) {
        return diff & 0x800 ? base - delta : base + delta;
    }
    return target;
}

static void Mar2OrbAnimate(u8* frames, Entity* e) {
    u8* f = frames + e->pose * 2;

    if (!e->poseTimer) {
        if (!f[0]) {
            e->pose = 0;
            f = frames;
        }
        e->poseTimer = f[0];
        e->animCurFrame = f[1];
        e->pose++;
    }
    e->poseTimer--;
}

// (the PS1 retail tables, src/st/e_particles.h)
static u8 g_Mar2OrbAnim[] = {4, 2, 3, 3, 3, 4, 3, 5, 3, 6, 3, 3, 0, 0};
static s16 g_Mar2OrbSprt[] = {
    -3,  -3,  8,  8,  208, 104, 216, 112, -3,  -3,  8,  8,  200, 104, 208, 112,
    -7,  -7,  16, 15, 200, 112, 216, 127, -11, -11, 24, 23, 128, 104, 152, 127,
    -11, -11, 24, 23, 152, 104, 176, 127, -11, -11, 24, 23, 176, 104, 200, 127,
};

// steer toward pl at the given turn and speed steps, move, draw
static void Mar2OrbFly(Entity* self, Entity* pl) {
    Primitive* prim;
    s16* spr;
    u16 angle;

    if (self->scaleX < 0x100) {
        self->scaleX = self->scaleY += 0x10;
    }
    if (self->ext.soulStealOrb.unk7E < 0x200) {
        self->ext.soulStealOrb.unk7E += 4;
    }
    if (self->ext.soulStealOrb.unk80 < 0x800) {
        self->ext.soulStealOrb.unk80 += 0x10;
    }
    angle = Mar2OrbAngle(self, pl);
    self->ext.soulStealOrb.angle = angle = Mar2OrbTurn(
        self->ext.soulStealOrb.unk7E, self->ext.soulStealOrb.angle, angle);
    self->velocityX = rcos(angle) * self->ext.soulStealOrb.unk80 / 16;
    self->velocityY = rsin(angle) * self->ext.soulStealOrb.unk80 / 16;
    self->posX.val += self->velocityX;
    self->posY.val += self->velocityY;
    prim = &g_PrimBuf[self->primIndex];
    Mar2OrbAnimate(g_Mar2OrbAnim, self);
    prim->tpage = 0x18;
    prim->clut = 0x194; // PAL_UNK_194
    spr = &g_Mar2OrbSprt[(self->animCurFrame - 1) << 3];
    prim->x0 = prim->x2 = self->posX.i.hi + *spr++;
    prim->y0 = prim->y1 = self->posY.i.hi + *spr++;
    prim->x1 = prim->x3 = prim->x0 + *spr++;
    prim->y2 = prim->y3 = prim->y0 + *spr++;
    prim->u0 = prim->u2 = *spr++;
    prim->v0 = prim->v1 = *spr++;
    prim->u1 = prim->u3 = *spr++;
    prim->v2 = prim->v3 = *spr;
    prim->priority = self->zPriority;
    prim->drawMode = DRAW_DEFAULT;
}

// a stage's orb (func_psp_0923AD68, step 1): into the turtle during the
// crash, else to her
static void Mar2OrbAbsorb(Entity* self) {
    Entity* pl =
        g_Player.unk5C && g_Player.unk20 ? (Entity*)g_Player.unk20 : &PLAYER;

    self->ext.soulStealOrb.unk82++;
    if (self->ext.soulStealOrb.unk82 == 16) {
        self->hitboxState = 1;
    }
    if (abs(pl->posX.i.hi - self->posX.i.hi) < 8 &&
        abs(pl->posY.i.hi - self->posY.i.hi) < 8) {
        g_Player.unk24 += MAR2_ORB_HEAL;
        DestroyEntity(self);
        return;
    }
    Mar2OrbFly(self, pl);
}

// her orb at the crash's end (func_psp_0923B2F0): to her; there, the heal
static void Mar2OrbHeal(Entity* self) {
    s32 primIndex;

    switch (self->step) {
    case 0:
        primIndex = g_api.AllocPrimitives(PRIM_GT4, 1);
        if (primIndex == -1) {
            break; // (no primitive: the heal now)
        }
        // (InitializeEntity(g_EInitObtainable) in the stage; her overlay
        // has none: what the orb uses)
        self->animSet = ANIMSET_DRA(0);
        self->zPriority = PLAYER.zPriority + 2;
        self->flags |= FLAG_HAS_PRIMS;
        self->primIndex = primIndex;
        g_PrimBuf[primIndex].drawMode = DRAW_HIDE;
        self->ext.soulStealOrb.angle = rand() % ROT(360);
        self->ext.soulStealOrb.unk80 = 0x200;
        self->ext.soulStealOrb.unk7E = 0;
        self->hitboxState = 0;
        self->step = 1;
        return;
    case 1:
        self->ext.soulStealOrb.unk82++;
        if (self->ext.soulStealOrb.unk82 == 16) {
            self->hitboxState = 1;
        }
        if (abs(PLAYER.posX.i.hi - self->posX.i.hi) < 8 &&
            abs(PLAYER.posY.i.hi - self->posY.i.hi) < 8) {
            break;
        }
        Mar2OrbFly(self, &PLAYER);
        return;
    default:
        return;
    }
    g_Player.unk2C = 0;
    DestroyEntity(self);
}

void func_pspeu_092BFF78(Entity* self); // her orb (src/maria/pl_blueprints.c)

// each frame, from MarPsxMain
static void Mar2Orbs(void) {
    Entity* e;
    s32 i;

    for (i = 160, e = &g_Entities[160]; i < 192; i++, e++) {
        if (e->entityId == MAR2_E_SOUL_STEAL_ORB && e->step >= 1 &&
            e->pfnUpdate != NULL && e->pfnUpdate != Mar2OrbAbsorb) {
            e->pfnUpdate = Mar2OrbAbsorb;
            g_Player.unk28 = Mar2OrbHeal;
        }
    }
    for (i = 8, e = &g_Entities[8]; i < 16; i++, e++) {
        if (e->pfnUpdate == func_pspeu_092BFF78 && g_Player.unk28 == NULL) {
            DestroyEntity(e);
        }
    }
}
