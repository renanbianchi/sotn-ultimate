// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate resident module (resident.c): Richter's cut moves, by
// gledson999 (his "Richter kick + double jump" mod, used with his
// permission): the Spin Kick, the Double Jump and the Soul Fly, with his
// animations (his src/ric/pl_anims.c ric_anim_spin_kick / double_jump /
// soul_fly) and his RicSetSpinKick / RicSetDoubleJump / RicSetSoulFly as he
// wrote them. Ultimate balance only. Their conditions are the ones he meant
// (in his RicCheckInput, `checks & 0x40 && air || button` let the button
// work anywhere): Circle and L1 in the air, Jump again in the air once.
// Richter's backflip moves to Down + Jump in the air.
//
// Richter's own code calls this from RicCheckInput (src/ric/pl_collision.c,
// MOD_RES_RIC_MOVES) with its functions (ModRicApi): RIC.BIN has no room
// left, and its addresses move with its code.
#include <game.h>
#include <sfx.h>

// the moves used since Richter left the ground (the kick and the second
// jump once an air time; the Soul Fly at will, as the PSP Maria's dashes;
// no second jump after a kick or a Soul Fly: their Blade Dash step ends in a
// fall with unk44 cleared, so kick + double jump went on forever;
// 2026-11-24). Cleared on the ground
#define AIR_KICK 1
#define AIR_JUMP2 2 // the double jump or the backflip
#define AIR_FLY 4
static s32 g_RicAir = 0;

// his animations (pose = the frame; hitbox 0 as he set them)
// (body hitboxes, 2026-12-06: his hitbox 0 had none, nothing touched
// him in these moves): 2, his jump pose's, for 0x17; 4, his Blade Dash's
// (src/ric pl_anims.c D_801555C8), for the kick poses (0x38-0x3F unused
// in retail); 1, his main one (retail's for 0x91), for the Soul Fly
static AnimationFrame g_RicSpinKick[] = {
    POSE(2, 0x17, 2), POSE(2, 0x37, 4),  POSE(2, 0x38, 4), POSE(2, 0x39, 4),
    POSE(2, 0x3A, 4), POSE(6, 0x3B, 4),  POSE(2, 0x3C, 4), POSE(2, 0x3D, 4),
    POSE(2, 0x3E, 4), POSE(16, 0x3F, 4), POSE_END};
// from the ground: the same, its last turning pose held
// until he is down again (ModRicGroundKick ends it there)
static AnimationFrame g_RicSpinKickGround[] = {
    POSE(2, 0x17, 2), POSE(2, 0x37, 4),   POSE(2, 0x38, 4), POSE(2, 0x39, 4),
    POSE(2, 0x3A, 4), POSE(6, 0x3B, 4),   POSE(2, 0x3C, 4), POSE(2, 0x3D, 4),
    POSE(2, 0x3E, 4), POSE(255, 0x3F, 4), POSE_END};
#define GROUND_KICK_LAST 9 // its last pose's index
static u8 g_RicGroundKick __attribute__((section(".data"))) = 0;
// (his hitbox 0, no body box: nothing touched Richter all through it and
// its 80-frame fall, 2026-12-06. Retail hitboxes for these frames,
// src/ric pl_anims.c D_80155964: 2 for his jump / fall poses 0x17 / 0x18,
// 5, the curled one, for the somersault 0x1B-0x1F)
static AnimationFrame g_RicDoubleJump[] = {
    POSE(3, 0x17, 2), POSE(3, 0x1B, 5),  POSE(3, 0x1C, 5),
    POSE(3, 0x1D, 5), POSE(3, 0x1E, 5),  POSE(3, 0x1F, 5),
    POSE(3, 0x17, 2), POSE(80, 0x18, 2), POSE_END};
static AnimationFrame g_RicSoulFly[] = {
    POSE(20, 0x92, 1), POSE(2, 0x91, 1), POSE_END};

// his RicSetSpinKick
static void RicSetSpinKick(const ModRicApi* api) {
    api->setStep(api->stepBladeDash);
    api->setAnim(g_RicSpinKick);
    g_CurrentEntity->velocityY = 0;
    api->setSpeedX(FIX(4.0));
    api->factory(g_CurrentEntity, api->bpBladeDash, 0);
    g_api.PlaySfx(0x66C);
    // (his attack grunt too, the Blade Dash's: 2026-11-24)
    g_api.PlaySfx(SFX_VO_RIC_ATTACK_C);
}

// his RicSetDoubleJump
static void RicSetDoubleJump(const ModRicApi* api) {
    api->setAnim(g_RicDoubleJump);
    g_Player.unk44 |= (0x20 | 0x01);
    PLAYER.velocityY = FIX(-4.25);
    api->afterImage(); // (his trail, as Alucard's second jump:
                       // 2026-11-24)
}

// Richter's own backflip (src/ric/pl_steps.c RicStepJump, its step_s 2),
// in the air at any time
static void RicBackflip(const ModRicApi* api) {
    PLAYER.step = api->stepJump;
    PLAYER.step_s = 2;
    api->setAnim(api->animBackflip);
    api->setSpeedX(FIX(-1.5));
    PLAYER.velocityY = g_Player.unk72 ? 0 : FIX(-2.625);
    g_Player.unk44 = (g_Player.unk44 | 0xA) & ~4;
}

// his RicSetSoulFly
static void RicSetSoulFly(const ModRicApi* api) {
    api->setStep(api->stepBladeDash);
    api->setAnim(g_RicSoulFly);
    g_CurrentEntity->velocityY = 0;
    api->setSpeedX(FIX(5.0));
    api->factory(g_CurrentEntity, api->bpCrossParticles, 0);
    g_api.PlaySfx(0x69E);
}

// Richter's RicCheckInput: true when one of the moves started
s32 ModRicMoves(s32 checks, const ModRicApi* api) {
    s32 air = PLAYER.step == api->stepJump || PLAYER.step == api->stepFall;

    // Circle on the ground (standing, walking, crouching: src/ric ric.h
    // PL_S_STAND 0, WALK 1, CROUCH 2): a 2 px hop, then the Spin Kick
    // (2026-12-06, a mock), its last pose held until he lands
    // (running too, PL_S_RUN 25: 2026-12-11)
    if (!MOD_PS1_BALANCE() && !air && (PLAYER.step <= 2 || PLAYER.step == 25) &&
        (g_Player.padTapped & PAD_CIRCLE)) {
        PLAYER.posY.i.hi -= 2;
        RicSetSpinKick(api);
        api->setAnim(g_RicSpinKickGround);
        g_RicGroundKick = 1;
        return 1;
    }
    if (MOD_PS1_BALANCE() || !air) {
        if (PLAYER.step != api->stepBladeDash) {
            g_RicAir = 0; // (on the ground)
        }
        return 0;
    }
    if ((g_Player.padTapped & PAD_CIRCLE) && !(g_RicAir & AIR_KICK)) {
        g_RicAir |= AIR_KICK;
        RicSetSpinKick(api);
        return 1;
    }
    // Down + Jump: the backflip (Ultimate, 2026-11-24; retail: Jump
    // again at a backward jump's start, src/ric/pl_steps.c RicStepJump);
    // Jump: his double jump. One of them a jump (unk44 1: the double jump,
    // 8: the backflip), so neither cancels the other
    if ((g_Player.padTapped & PAD_CROSS) && !(g_Player.unk44 & (1 | 8)) &&
        !g_RicAir) {
        g_RicAir |= AIR_JUMP2;
        if (g_Player.padPressed & PAD_DOWN) {
            RicBackflip(api);
            return 1;
        }
        RicSetDoubleJump(api);
        g_Player.unk44 &= ~4; // (nor the retail backflip after it)
        return 1;
    }
    if (g_Player.padTapped & PAD_L1) {
        g_RicAir |= AIR_FLY;
        RicSetSoulFly(api);
        return 1;
    }
    return 0;
}

// The afterimage trail of Richter and the Marias (src/ric pl_utils.c
// InitRicAfterImage, src/maria the same): each ghost keeps where the player
// was ON SCREEN (its prim's x0 / y0, retail: the run's spacing the author
// wants kept, 2026-12-06). In his Spin Kick (the Blade Dash step, 4 px a
// frame) the camera follows him, so those ghosts sat on him or, the camera
// catching up, AHEAD of him (user's tester 2026-12-06). In the kick only
// the ghosts move with the scroll (they stay where he was in the room:
// behind him), and a ghost still on him (kicking into a wall, GDB: ghosts
// at his x: only the kick's leg past his sprite) is hidden (frame 0, as
// the trail's own fade does). Everywhere, a ghost ahead of the player the
// way he moves (not faces: his backdash) is hidden. Alucard's trail (DRA)
// is left as retail
static s16 g_TrailX __attribute__((section(".data"))) = 0;
static s16 g_TrailY __attribute__((section(".data"))) = 0;
static s16 g_TrailPx __attribute__((section(".data"))) = 0; // his room x

void ModCharTrail(void) {
    Entity* e = &g_Entities[E_AFTERIMAGE_1];
    Primitive* prim;
    s32 dx, dy, sx, sy;
    s32 kick, stuck, wx;

    sx = g_Tilemap.scrollX.i.hi - g_TrailX;
    sy = g_Tilemap.scrollY.i.hi - g_TrailY;
    g_TrailX = g_Tilemap.scrollX.i.hi;
    g_TrailY = g_Tilemap.scrollY.i.hi;
    if (g_PlayableCharacter == PLAYER_ALUCARD || g_GameState != Game_Play ||
        !(e->flags & FLAG_HAS_PRIMS)) {
        return;
    }
    kick = g_PlayableCharacter == PLAYER_RICHTER &&
           PLAYER.step == 24; // (src/ric ric.h PL_S_BLADEDASH)
    // (stopped in the room this frame: kicking into a wall)
    wx = PLAYER.posX.i.hi + g_Tilemap.scrollX.i.hi;
    stuck = wx == g_TrailPx;
    g_TrailPx = wx;
    if (!kick || sx < -64 || sx > 64 || sy < -64 || sy > 64) {
        sx = sy = 0; // (a room change: no shift)
    }
    for (prim = &g_PrimBuf[e->primIndex]; prim != NULL; prim = prim->next) {
        prim->x0 -= sx;
        prim->y0 -= sy;
        dx = prim->x0 - PLAYER.posX.i.hi;
        dy = prim->y0 - PLAYER.posY.i.hi;
        if (PLAYER.velocityX < 0) {
            dx = -dx; // (> 0: ahead of him, the way he moves)
        }
        if ((PLAYER.velocityX && dx > 1) ||
            (kick && stuck && dx > -8 && dx < 8 && dy > -8 && dy < 8)) {
            prim->x1 = 0;
        }
    }
}

// each frame (resident.c ModResFrame, before the player's update): his
// ground Spin Kick's last pose falls (his fall gravity, 28/128 a frame) and
// ends as he is down (its timer to 1: the Blade Dash step then stands him)
void ModRicGroundKick(void) {
    if (!g_RicGroundKick) {
        return;
    }
    // (the Prologue plays Richter with g_PlayableCharacter still Alucard's:
    // the kick never ended there, 2026-12-11)
    if ((g_PlayableCharacter != PLAYER_RICHTER && g_StageId != STAGE_ST0) ||
        g_GameState != Game_Play || PLAYER.step != 24 ||
        PLAYER.anim != g_RicSpinKickGround) {
        g_RicGroundKick = 0;
        return;
    }
    if (PLAYER.pose < GROUND_KICK_LAST) {
        return;
    }
    if (g_Player.vram_flag & TOUCHING_GROUND) {
        PLAYER.velocityY = 0;
        PLAYER.poseTimer = 1;
        g_RicGroundKick = 0;
        return;
    }
    PLAYER.velocityY += FIX(28.0 / 128);
}
