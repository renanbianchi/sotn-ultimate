// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate resident module (resident.c): its own read of controller 1,
// and DualShock rumble.
//
// The game reads the pads through the BIOS (main.exe libetc PadInit:
// PAD_init, polled in the vertical blank; PadRead copies what it got). Its
// poll leaves a DualShock's motor bytes at 0 and gives nothing for any
// controller but a digital one (a DualShock in analog mode: no input at
// all). This talks to the controller port itself (SIO0), once per frame
// when DRA's ReadPads asks (src/dra/pads.c, MOD_RES_PAD), and hands back
// controller 1's buttons in PadRead's layout; analog mode's buttons work,
// and its left stick doubles the D-pad.
//
// Rumble: once per controller (its id), the DualShock's config commands map
// its motors to the poll's first two bytes (0x43 enter, 0x4D map, 0x43
// leave); each poll then sends the small motor (on / off) and the large
// one's speed. The BIOS's own poll still runs in the vertical blank and
// sends 0 for both, so the motors run from our poll to the next vertical
// blank (steady on a DualShock in DuckStation, analog and digital mode).
// What they do each frame is rumble.c's (RumbleUpdate: the sounds that
// start, the player's hit reactions). Extra settings' Rumble row turns it
// off (MOD_ULT_RUMBLE_OFF).
//
// The port is also the memory card's: it is used in every game state (the
// menus too, so analog mode works there: 2026-12-20) but never while
// the game's card-idle flag D_800978C4 is clear or a save room uses the
// card (PadCardBusy), with interrupts off for the exchange (the BIOS's own
// vertical blank poll waits for it). Meanwhile, and if the controller does
// not answer, the BIOS's value stands (and its poll stops the motors).
// Rumble runs in play only.
#include <game.h>

// src/dra/62DEC.c, the save room (func_80105428)
extern s32 D_801379BC; // its step (0x201: formatting a card)
extern s32 D_80137E4C; // its card steps (func_80103ED4): 6 and up, done
extern s32 D_80137E54; // the card steps asked for (stays set to the next
                       // save room, after they are done)

// SIO0 (the controller / memory card port) and the interrupt status
#define JOY_DATA (*(volatile u8*)0x1F801040)
#define JOY_STAT (*(volatile u32*)0x1F801044)
#define JOY_CTRL (*(volatile u16*)0x1F80104A)
#define I_STAT (*(volatile u32*)0x1F801070)
#define JOY_TX_READY 0x01
#define JOY_RX_READY 0x02
#define IRQ_SIO0 0x80
// transmit on, port 1 selected (/JOY1 low), the /ACK interrupt on; plus
// the acknowledge bit after each byte
#define JOY_SELECT 0x1003
#define JOY_ACK 0x0010
#define PAD_TIMEOUT 0x800

// the controller's commands
#define PAD_CMD_POLL 0x42
#define PAD_CMD_CONFIG 0x43 // first data byte: 1 enter, 0 leave
#define PAD_CMD_MOTORS 0x4D // data byte i: the motor it drives (0xFF none)

// (all in .data: the module is loaded as is)
static u32 g_PadFrame = 0xFFFFFFFF; // g_Timer of the last poll
u32 g_PadPressed = 0;               // PadRead's layout, 1 = pressed
static s32 g_PadOk = 0;
static s32 g_PadId = 0;     // the controller's id byte (0x41 digital, 0x73
                            // analog)
static s32 g_PadMapped = 0; // the id its motors were last mapped for
// a controller answering since it was plugged in / the game booted: the
// first answer switches a DualShock to analog mode once (2026-12-21,
// as many DualShock games do), its ANALOG button free; a mode chosen with
// the button after that stays
static u8 g_PadSeen = 0;
#define PAD_CMD_MODE 0x44 // data: 0 digital / 1 analog, 3 locked / 2 free
// rumble: the motors' values for the next poll (rumble.c sets them)
u8 g_RumbleSmall = 0; // the small motor (0 off, 0xFF on)
u8 g_RumbleBig = 0;   // the large motor's speed

static void PadDelay(s32 n) {
    volatile s32 i;

    for (i = 0; i < n; i++) {
    }
}

// one byte out, one in (-1: no answer). ack: the controller pulls /ACK
// when more bytes follow; wait for it. (Three loops of its own again: a
// shared wait function broke analog mode's longer exchange, user
// report 2026-12-21)
static s32 PadByte(s32 out, s32 ack) {
    s32 t, in;

    for (t = 0; !(JOY_STAT & JOY_TX_READY); t++) {
        if (t > PAD_TIMEOUT) {
            return -1;
        }
    }
    JOY_DATA = out;
    for (t = 0; !(JOY_STAT & JOY_RX_READY); t++) {
        if (t > PAD_TIMEOUT) {
            return -1;
        }
    }
    in = JOY_DATA;
    if (ack) {
        for (t = 0; !(I_STAT & IRQ_SIO0); t++) {
            if (t > PAD_TIMEOUT) {
                return -1;
            }
        }
        I_STAT = ~IRQ_SIO0;
        JOY_CTRL = JOY_SELECT | JOY_ACK;
    }
    return in;
}

// one command to controller 1: 0x01, cmd, then (after its id and 0x5A) its
// data bytes, two per halfword in the id's low nibble, tx[i] going out with
// them and in[i] what came back. The id (-1: no answer)
static s32 PadCmd(s32 cmd, u8* tx, u8* in) {
    s32 id, n, i, b, c;

    JOY_CTRL = JOY_SELECT;
    PadDelay(64); // (/JOY1 settles)
    I_STAT = ~IRQ_SIO0;
    id = -1;
    // the third byte: 0x5A, or 0x00 from a DualShock whose ANALOG button
    // changed the mode after its motors were mapped (it asks to be set up
    // again, and stays so until it is: config mode clears it). Refused
    // before, so the poll failed every frame from then on: no input in
    // analog mode, menus or play (player report 2026-12-21, GDB: FF 73 00).
    // Taken as an answer, and the motors mapped again (PadPoll)
    if (PadByte(0x01, 1) >= 0 && (b = PadByte(cmd, 1)) >= 0 &&
        ((c = PadByte(0, 1)) == 0x5A || !c)) {
        if (!c) {
            g_PadMapped = 0;
        }
        n = (b & 0x0F) * 2;
        if (n >= 2 && n <= 8) {
            for (i = 0; i < n; i++) {
                c = PadByte(tx[i], i < n - 1);
                if (c < 0) {
                    break;
                }
                in[i] = c;
            }
            if (i == n) {
                id = b;
            }
        }
    }
    JOY_CTRL = 0;
    I_STAT = ~IRQ_SIO0;
    PadDelay(64); // (/JOY1 high between commands)
    return id;
}

// a DualShock config command (cmd, its first two data bytes, the rest
// fill) between config mode's enter and leave
static void PadConfig(s32 cmd, s32 b0, s32 b1, s32 fill) {
    u8 tx[8], in[8];
    s32 i;

    for (i = 0; i < 8; i++) {
        tx[i] = 0;
    }
    tx[0] = 1;
    if (PadCmd(PAD_CMD_CONFIG, tx, in) < 0) {
        return; // (not a DualShock: no config mode)
    }
    for (i = 0; i < 8; i++) {
        tx[i] = fill;
    }
    tx[0] = b0;
    tx[1] = b1;
    PadCmd(cmd, tx, in);
    for (i = 0; i < 8; i++) {
        tx[i] = 0;
    }
    PadCmd(PAD_CMD_CONFIG, tx, in);
}

// a DualShock's motors on the poll's first two data bytes (small, large;
// the other bytes none)
#define PadMapMotors() PadConfig(PAD_CMD_MOTORS, 0, 1, 0xFF)

// The game's own "memory card idle" flag: cleared by every card step of the
// main menu (select.c) and the save rooms (62DEC.c) until it is done, and
// read by DRA's soft reset (42398.c), which a card operation must not meet.
// The BIOS's read gives nothing for a DualShock in analog mode, so the menus
// took no input: ours runs in every game state now,
// the menus' card screens included, except while this flag (or a save room,
// PadCardBusy) says the card is in use
extern s32 D_800978C4;

// the left stick, past these, presses the D-pad (vertical needs more:
// Up + attack throws the subweapon)
#define STICK_X 0x40
#define STICK_Y 0x58

// controller 1's state (the motors' values going out with the poll): its
// buttons, active low, then the sticks (RX RY LX LY) in analog mode
s32 PadPoll(void) {
    u8 tx[8], data[8];
    s32 id, i;

    for (i = 0; i < 8; i++) {
        tx[i] = 0;
        data[i] = 0xFF;
    }
    tx[0] = g_RumbleSmall;
    tx[1] = g_RumbleBig;
    EnterCriticalSection();
    id = PadCmd(PAD_CMD_POLL, tx, data);
    if (id >= 0 && !g_PadSeen) {
        g_PadSeen = 1;
        PadConfig(PAD_CMD_MODE, 1, 2, 0); // (a digital pad: no config mode)
        g_PadMapped = 0; // (the motors mapped again in its new mode)
    }
    if (id >= 0 && id != g_PadMapped) {
        g_PadMapped = id; // (once per id: a pad without config mode is
                          // not asked again)
        PadMapMotors();
    }
    ExitCriticalSection();
    if (id < 0) {
        g_PadMapped = 0; // (unplugged: map it again when it is back)
        g_PadSeen = 0;
        return 0;
    }
    g_PadId = id;
    g_PadPressed = ~((data[0] << 8) | data[1]) & 0xFFFF;
    if ((id >> 4) == 7 && (id & 0x0F) >= 3) {
        if (data[4] < 0x80 - STICK_X) {
            g_PadPressed |= PAD_LEFT;
        } else if (data[4] > 0x80 + STICK_X) {
            g_PadPressed |= PAD_RIGHT;
        }
        if (data[5] < 0x80 - STICK_Y) {
            g_PadPressed |= PAD_UP;
        } else if (data[5] > 0x80 + STICK_Y) {
            g_PadPressed |= PAD_DOWN;
        }
    }
    return 1;
}

// a save room reading / writing / formatting the card now
static s32 PadCardBusy(void) {
    return (D_80137E54 && D_80137E4C < 6) || D_801379BC == 0x201;
}

// DRA's ReadPads (MOD_RES_PAD): PadRead's value (both controllers), with
// controller 1's own read in its low half when there is one
void ModXaReverb(void);    // xa_loop.c
void ModTacticsGear(void); // resident.c
void RumbleUpdate(void);   // rumble.c
void ModSubScan(void);     // subtitles/subtitles.c
void RumbleReset(void);
void ModFullScreen(void); // fullscreen.c
u32 ModExitPad(u32 v);    // exit.c (the pause menu's Exit question)
void ModVesselDrop(void); // vessel.c
void ModFileCentre(void); // filecentre.c
void ModJpBanner(void);   // banners/jp_banner_load.c

static u32 ModPadRead2(u32 bios);

u32 ModPadRead(u32 bios) { return ModExitPad(ModPadRead2(bios)); }

static u32 ModPadRead2(u32 bios) {
    // (the music loop cache's reverb switch, here: DRA reads the pads
    // every frame of every state, a save's load included, which the
    // play-only ModResFrame missed)
    ModXaReverb();
    // the PSP Maria Tactics demo's gear and fight (resident.c), before
    // its loads (they go through the Now Loading screen)
    ModTacticsGear();
    // the Screen "Full" area files and code values (fullscreen.c) before any
    // area loads: a save's load, a new game and the ending's return load
    // their first area outside play (2026-12-04: the first area after
    // a load came up in its retail file)
    ModFullScreen();
    // the Japanese dub's area banners: their file read, the area's popup
    // handed to it (after ModFullScreen: its reads first)
    ModJpBanner();
    if (g_GameState == Game_Title) {
        ModVesselDrop(); // vessel.c (captions waiting from the last game)
    }
    ModFileCentre(); // filecentre.c (the memory card screens centred)
    // the card in use: the BIOS's read meanwhile. In play the save room's
    // own steps (PadCardBusy: D_800978C4 is clear for its whole sequence,
    // its Yes / No questions too, which then took no input in analog mode:
    // player report 2026-12-21); out of play the game's card-idle flag (the
    // main menu clears it only while a card step runs)
    if (g_GameState == Game_Play ? PadCardBusy() : !D_800978C4) {
        RumbleReset();
        return bios;
    }
    if (g_PadFrame != g_Timer) { // (ReadPads asks twice a frame)
        g_PadFrame = g_Timer;
        if (g_GameState == Game_Play) {
            RumbleUpdate();
            ModSubScan();
        } else {
            RumbleReset(); // (no rumble for what was played out of play)
        }
        g_PadOk = PadPoll();
    }
    if (!g_PadOk) {
        return bios;
    }
    return (bios & 0xFFFF0000) | g_PadPressed;
}
