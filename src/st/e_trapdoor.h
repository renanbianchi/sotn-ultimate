// SPDX-License-Identifier: AGPL-3.0-or-later
static s32 g_TrapDoorFlag = 0; // 0 = Closed, 1 = Open

static u8 trapdoor_anim[] = {1, 27, 6, 28, 6, 29, 129, 30, 255};

// trap door that leads to underground garden in saturn version.
// also opens the one leading to the save room
#if defined(MOD_ULTIMATE)
// Saturn rule (STAGE_01 0x060DF308 / STAGE_0X 0x060E24A4): the door is open
// in NP3 always, and in NO3 once Death has robbed Alucard. Closed doors open
// from below only; there is no hit check.
static s32 ModTrapDoorIsOpen(void) {
#if defined(STAGE_IS_NP3)
    return 1;
#else
    return g_CastleFlags[IVE_BEEN_ROBBED] &&
           g_PlayableCharacter == PLAYER_ALUCARD;
#endif
}

// The Entrance's shaft under the trapdoor (moved from the resident,
// mods/sotn-ultimate/src/castle/trapdoor.c, 2026-12-16: resident room):
// the trapdoor opens its two collision tiles (fg words 0xA8E / 0xA90 of its
// room, (2,38)-(3,40)) when its entity first runs with the player below it,
// and in NP3 always. Those words are the stage's own room data in RAM, so
// after a stage load they are closed again until then: a super jump up the
// shaft below ((2,41)-(2,44), mods/sotn-ultimate/src/castle/*_mod_shaft.h)
// reached them on the room's first frame, before the entity had run, and
// Alucard hit his head on an invisible ceiling, once per stage load (player
// report; GDB-checked 2026-11-28). With the player in the shaft, they are
// opened here first, as the entity itself would (player below: open).
// Called by the stage's Update (src/st/st_update.h), which runs twice as a
// room loads, before the player's first update in it.
void ModTrapDoorShaft(void) {
    RoomHeader* r;
    u16* fg;

    if (g_Tilemap.left != 2 || g_Tilemap.top != 41) {
        return;
    }
    for (r = g_api.o.rooms; r->left != 0x40; r++) {
        if (r->left == 2 && r->top == 38) {
            fg = g_api.o.tileLayers[r->load.tileLayoutId].fg->layout;
            fg[0xA8E / 2] = 0x6C8;
            fg[0xA90 / 2] = 0x6C9;
            return;
        }
    }
}

static void ModTrapDoorSetColl(s32 open) {
    if (open) {
        g_Tilemap.fg[0xA8E / 2] = 0x6C8;
        g_Tilemap.fg[0xA90 / 2] = 0x6C9;
    } else {
        g_Tilemap.fg[0xA8E / 2] = 0x129;
        g_Tilemap.fg[0xA90 / 2] = 0x132;
    }
}

void EntityTrapDoor(Entity* self) {
    switch (self->step) {
    case 0:
        InitializeEntity(g_EInitStInteractable);
        self->animCurFrame = 27;
        self->zPriority = 0x6A;
        self->hitboxState = 1;
        self->hitboxWidth = 16;
        self->hitboxHeight = 4;
        if (ModTrapDoorIsOpen()) {
            self->animCurFrame = 30;
            ModTrapDoorSetColl(1);
            self->step = 128;
            break;
        }
        ModTrapDoorSetColl(0);
        if (PLAYER.posY.val >= self->posY.val) {
            ModTrapDoorSetColl(1);
            self->step = 2;
        } else {
            self->step = 1;
        }
        break;

    case 1:
        if (ModTrapDoorIsOpen()) {
            self->step = 2;
        }
        break;

    case 2:
        AnimateEntity(trapdoor_anim, self);
        break;
    }
    (void)g_TrapDoorFlag;
}
#else
void EntityTrapDoor(Entity* self) {
    Entity* player;

    switch (self->step) {
    case 0:
        InitializeEntity(g_EInitStInteractable);
        self->animCurFrame = 27;
        self->zPriority = 0x6A;
        self->hitboxState = 1;
        self->hitboxWidth = 16;
        self->hitboxHeight = 4;

        if (g_TrapDoorFlag == 0) {
            player = &PLAYER;
            if (player->posY.val < self->posY.val) {
                g_Tilemap.fg[0xA8E / 2] = 0x129;
                g_Tilemap.fg[0xA90 / 2] = 0x132;
                DestroyEntity(self);
                break;
            }
            g_Tilemap.fg[0xA8E / 2] = 0x6C8;
            g_Tilemap.fg[0xA90 / 2] = 0x6C9;
        } else {
            self->animCurFrame = 30;
            g_Tilemap.fg[0xA8E / 2] = 0x6C8;
            g_Tilemap.fg[0xA90 / 2] = 0x6C9;
            self->step = 128;
        }

    case 1:
        if (self->hitFlags) {
            g_TrapDoorFlag = 1;
            self->step++;
        }
        break;

    case 2:
        AnimateEntity(trapdoor_anim, self);
        break;
    }
}
#endif
