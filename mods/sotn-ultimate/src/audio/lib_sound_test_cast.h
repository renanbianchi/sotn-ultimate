// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate: included by src/st/lib/e_shop.c (at file scope, in place,
// after the Sound test's track tables)
//
// The Japanese voice cast's messages in the Librarian's menu, with the JP
// dub: an "Interviews" row above Exit opens the Sound test's
// window with them alone (the Sound test itself stays retail's). The Japanese
// release's sound test (音楽鑑賞) played eight messages recorded in August 1995
// (「平成７年８月に収録され たものです。」); the US release kept their XA
// streams (include/sfx.h JP_VO_*_MESSAGE, US configs 0x344-0x34B) but nothing
// played them, and the XA repack muted them
// (mods/sotn-ultimate/tools/repack_xa.py JP_IDS). Each plays with English
// subtitles (their Japanese transcribed, translated by hand: a draft to check;
// the text and its times are all here).
//
// Data only in .rodata and BSS: the overlay's .data must not move (its
// cutscene script is checked at its retail address, mod_psp_script.h).
#if defined(MOD_ULTIMATE) && VERSION == VER_US
// the Sound test plays the title screen's Sound mode list (the resident's
// g_ModSoundTracks: its order and names, the Saturn and PSP tracks, both
// Nocturnes; 2026-12-11, after Gerardo (aquagon)'s add-on, which
// does the same with a copy of the list)
#define MOD_LIB_TRACKS MOD_SOUND_TRACKS
#define MOD_LIB_CAST 8
#define MOD_LIB_ROWS 7
#define MOD_LIB_FPS 60 // (cue times below in frames: seconds x 60)
#define T(s) ((u16)((s) * MOD_LIB_FPS))

typedef struct {
    u16 t;         // start, frames into the message (the last: its end)
    const char* a; // its lines (b NULL: one line; a NULL: the end)
    const char* b;
} ModLibCue;

static const ModLibCue g_LibCue0[] = {
    {T(0.0), _S("I'm Rika Fukami,"), _S("who played the Succubus.")},
    {T(2.0), _S("I used my voice so much"), _S("that I got hungry.")},
    {T(5.5), _S("Somebody treat me to dinner!"), NULL},
    {T(7.6), NULL, NULL}};
static const ModLibCue g_LibCue1[] = {
    {T(0.0), _S("Hi, I'm Hekiru Shiina."), NULL},
    {T(2.6), _S("Congratulations to everyone"), _S("who cleared the game!")},
    {T(6.2), _S("It was a long journey,"), _S("a long road, wasn't it?")},
    {T(9.7), _S("Did you remember to eat"), _S("while you played?")},
    {T(13.5), _S("No sleep, playing"), _S("late into the night...")},
    {T(18.5), _S("you must have put in"), _S("hours and hours.")},
    {T(23.1), _S("You didn't waste away and"),
     _S("lose three kilos, did you?")},
    {T(27.6), _S("But taking it on again,"), _S("a different way this time,")},
    {T(31.0), _S("could be fun too."), NULL},
    {T(34.2), _S("So, congratulations, really."), NULL},
    {T(37.2), _S("To finish, shall we shout"), _S("'Konami' together?")},
    {T(40.4), _S("Here we go!"), _S("One, two, three...")},
    {T(43.7), _S("Konami!"), NULL},
    {T(45.1), NULL, NULL}};
static const ModLibCue g_LibCue2[] = {
    {T(0.0), _S("I'm Kiyoyuki Yanada,"), _S("who played Richter.")},
    {T(2.9), _S("You there. Don't just"), _S("play games all day...")},
    {T(6.1), _S("train your body once"), _S("in a while, too.")},
    {T(9.3), _S("I hope you lead"), _S("a fulfilling life.")},
    {T(12.0), _S("Farewell."), NULL},
    {T(13.2), NULL, NULL}};
static const ModLibCue g_LibCue3[] = {
    {T(0.0), _S("I'm Ryotaro Okiayu."), _S("I played Alucard:")},
    {T(3.6), _S("18 to look at,"), _S("400 in truth.")},
    {T(8.1), _S("He's really cool...how"), _S("should I put it,")},
    {T(10.6), _S("a beautiful man, isn't he?"), NULL},
    {T(13.3), _S("His lines were pretty"), _S("understated too,")},
    {T(16.9), _S("and I was up against"), _S("Mr. Yanada...")},
    {T(20.5), _S("should I even be saying"), _S("this about myself?")},
    {T(22.8), _S("It was a lot of fun."), NULL},
    {T(24.8), _S("Did you all enjoy it?"), NULL},
    {T(27.1), NULL, NULL}};
static const ModLibCue g_LibCue4[] = {
    {T(0.0), _S("I'm Masaharu Sato."), NULL},
    {T(2.0), _S("Glad you finished the game."), NULL},
    {T(4.0), _S("Done already?"), NULL},
    {T(6.0), _S("Let's meet again somewhere."), NULL},
    {T(7.7), NULL, NULL}};
static const ModLibCue g_LibCue5[] = {
    {T(0.0), _S("Phew...action-game lines"), _S("wear you out!")},
    {T(4.9), NULL, NULL}};
static const ModLibCue g_LibCue6[] = {
    {T(0.0), _S("I'm Chisa Yokoyama,"), _S("who played Maria.")},
    {T(2.8), _S("This morning I dropped"), _S("my watch in the toilet.")},
    {T(6.0), _S("Somebody please fish it out."), NULL},
    {T(7.8), _S("Just kidding."), _S("I fished it out myself.")},
    {T(9.6), NULL, NULL}};
static const ModLibCue g_LibCue7[] = {
    {T(0.0), _S("My name is Joji Yanami,"), _S("and I am no longer young.")},
    {T(5.8), _S("I've been at this"), _S("a long, long time.")},
    {T(8.6), _S("Mostly I get cast as fools."), NULL},
    {T(11.8), _S("This year it's been hot,"), _S("so hot. It's done me in.")},
    {T(17.8), _S("I meant to get through"), _S("the summer somehow,")},
    {T(21.9), _S("but at my age, there's"), _S("nothing to be done.")},
    {T(25.8), _S("I'm all worn out."), NULL},
    {T(29.4), _S("Somebody help me, please."), NULL},
    {T(32.5), _S("Still, it'll be"), _S("September soon,")},
    {T(35.5), _S("so I expect things"), _S("will work out...")},
    {T(39.8), _S("but I'm getting on,"), _S("you know,")},
    {T(41.6), _S("so maybe nothing will help."), NULL},
    {T(46.1), _S("Well, that's how it is."), _S("Goodbye.")},
    {T(48.7), NULL, NULL}};
#undef T

static const ModLibCue* const g_LibCues[MOD_LIB_CAST] = {
    g_LibCue0, g_LibCue1, g_LibCue2, g_LibCue3,
    g_LibCue4, g_LibCue5, g_LibCue6, g_LibCue7};
// (each with the role the list names: Japanese Wikipedia's cast list and
// Dengeki Online; Sato is also the Ferryman and Death, Shiina young Maria)
static const char* const g_LibCastName[MOD_LIB_CAST] = {
    _S("Rika Fukami (Succubus)"),    _S("Hekiru Shiina (Fairy)"),
    _S("Kiyoyuki Yanada (Richter)"), _S("Ryotaro Okiayu (Alucard)"),
    _S("Masaharu Sato (Librarian)"), _S("Norio Wakamoto (Dracula)"),
    _S("Chisa Yokoyama (Maria)"),    _S("Joji Yanami (Demon)")};

// the message playing's start (BSS: set when the window opens; the playing
// one's index, g_LibCastOn, is after the words: the stage's BSS is packed
// unaligned, a byte before them put g_LibBox at an odd address and the
// Sound test crashed on it, 2026-12-18)
static u32 g_LibCastT0;
// the subtitles' box (the window's last 5 primitives: a half-blended dark
// blue fill and a grey frame, as the menus'), centred above the minimap's
// place (the same with the minimap off; 2026-12-09, mock A at B's
// width); NULL in the Sound test
static Primitive* g_LibBox;
// its width: the widest line of all the messages, plus a margin, centred
// (one box for all of them; 2026-12-09: the text overflowed a fixed
// one); its height: two lines
#define LIB_BOX_PAD 8
#define LIB_BOX_Y0 147
#define LIB_BOX_Y1 179
#define LIB_SUB_Y 153 // two lines (one: centred in the box)

// the main menu's row (D_us_80181310's format: a left margin, the text;
// no margin: a character wider than "Enemy list", its margin 1 put it right
// of centre, in the menu and in the label the menu shrinks to;
// 2026-12-09)
static const char g_LibMenuMessages[] =
    "\000"
    "Interviews";

static const char* ModLibMenuStr(s32 i) {
    return i == MOD_LIB_ROW_MESSAGES ? g_LibMenuMessages : D_us_80181310[i];
}

// with the JP dub, the row goes above Exit (the lists' last row)
static void ModLibMenuRows(Entity* self) {
    s32 n = self->ext.et_801B15C0.unk84;

    if (!MOD_JP_DUB_ON()) {
        return;
    }
    self->ext.et_801B15C0.unk88[n] = self->ext.et_801B15C0.unk88[n - 1];
    self->ext.et_801B15C0.unk88[n - 1] = MOD_LIB_ROW_MESSAGES;
    self->ext.et_801B15C0.unk84 = n + 1;
}

// the Sound test's entity (func_us_801B8A00): params 1 = the messages
#define MOD_LIB_IS_CAST(self) ((self)->params == 1)
static s32 ModLibCount(Entity* self) {
    return MOD_LIB_IS_CAST(self) ? MOD_LIB_CAST : MOD_LIB_TRACKS;
}
// the list's last first row
#define MOD_LIB_LAST (ModLibCount(self) - MOD_LIB_ROWS)

static const char* ModLibName(Entity* self, s32 i) {
    return MOD_LIB_IS_CAST(self) ? g_LibCastName[i]
                                 : MOD_RES->soundTracks[i].name;
}

// the pick: retail's track, or a message (its XA voice:
// JP_VO_FUKAMI_RIKA_MESSAGE on, in order) and its subtitles' start
// MU_NOCTURNE plays the PSP's English recording with the PSP dub (both dub
// bits clear) and the Japanese one otherwise (src/dra/sound.c ModXaConfig,
// as its stream starts or loops): as the title's Sound mode does, its two
// rows set the dub bits for the one picked while it plays; the player's
// own come back before any other track and as the Sound test closes
#define MOD_LIB_DUB_BITS (MOD_FLAG_PS1_DUB | MOD_FLAG_JP_DUB)
static u32 g_LibDubKeep; // 0x100 | the player's dub bits, while forced
// the message playing (its index + 1; 0: none), after the words above
static u8 g_LibCastOn;
static void ModLibDubRestore(void) {
    if (g_LibDubKeep) {
        MOD_STATUS_FLAGS = (MOD_STATUS_FLAGS & ~MOD_LIB_DUB_BITS) |
                           (g_LibDubKeep & MOD_LIB_DUB_BITS);
        g_LibDubKeep = 0;
    }
}

static void ModLibPlay(Entity* self, s32 i) {
    u16 id;

    if (!MOD_LIB_IS_CAST(self)) {
        ModLibDubRestore();
        id = MOD_RES->soundTracks[i].id;
        if ((id & 0x7FFF) == MU_NOCTURNE) {
            g_LibDubKeep = 0x100 | (MOD_STATUS_FLAGS & MOD_LIB_DUB_BITS);
            MOD_STATUS_FLAGS &= ~MOD_LIB_DUB_BITS;
            if (id == MOD_SOUND_NOCTURNE_JP) {
                MOD_STATUS_FLAGS |= MOD_FLAG_JP_DUB;
            }
        }
        g_api.PlaySfx(id & 0x7FFF);
        return;
    }
    g_api.PlaySfx(JP_VO_FUKAMI_RIKA_MESSAGE + i);
    g_LibCastOn = i + 1;
    g_LibCastT0 = g_GameTimer;
}

static s16 ModLibWidth(const char* s);

// the window's primitives, as it opens (func_us_801B8A00 step 0)
static void ModLibInit(Entity* self) {
    Primitive* p;
    const ModLibCue* c;
    s32 i, n, w, x0, x1;

    g_LibCastOn = 0;
    g_LibBox = NULL;
    if (!MOD_LIB_IS_CAST(self)) {
        return;
    }
    for (n = 0, p = &g_PrimBuf[self->primIndex]; p; p = p->next) {
        n++;
    }
    for (i = 0, p = &g_PrimBuf[self->primIndex]; i < n - 5; i++) {
        p = p->next;
    }
    for (w = 0, i = 0; i < MOD_LIB_CAST; i++) {
        for (c = g_LibCues[i]; c->a; c++) {
            n = ModLibWidth(c->a);
            w = n > w ? n : w;
            if (c->b) {
                n = ModLibWidth(c->b);
                w = n > w ? n : w;
            }
        }
    }
    x0 = 128 - w / 2 - LIB_BOX_PAD;
    x1 = 128 + (w + 1) / 2 + LIB_BOX_PAD;
    g_LibBox = p;
    p->type = PRIM_G4;
    PRED(p) = 0;
    PGRN(p) = 0;
    PBLU(p) = 0x40;
    p->x0 = p->x2 = x0;
    p->x1 = p->x3 = x1;
    p->y0 = p->y1 = LIB_BOX_Y0;
    p->y2 = p->y3 = LIB_BOX_Y1;
    p->priority = 0x1FB;
    p->drawMode = DRAW_HIDE;
    for (i = 0; i < 4; i++) {
        p = p->next;
        p->type = PRIM_LINE_G2;
        p->r0 = p->r1 = p->g0 = p->g1 = p->b0 = p->b1 = 0x80;
        p->x0 = i == 3 ? x1 : x0;
        p->x1 = i == 2 ? x0 : x1;
        p->y0 = i == 1 ? LIB_BOX_Y1 : LIB_BOX_Y0;
        p->y1 = i == 0 ? LIB_BOX_Y0 : LIB_BOX_Y1;
        p->priority = 0x1FC;
        p->drawMode = DRAW_HIDE;
    }
}

static void ModLibBox(s32 on) {
    Primitive* p = g_LibBox;
    s32 i;

    if (!p) {
        return;
    }
    p->drawMode = on ? DRAW_TPAGE | DRAW_COLORS | DRAW_TRANSP : DRAW_HIDE;
    for (i = 0; i < 4; i++) {
        p = p->next;
        p->drawMode = on ? DRAW_DEFAULT : DRAW_HIDE;
    }
}

// prims drawn by the 8 px font from p (func_us_801B1064), at priority pr:
// 0x11 the list (drawn into the box's off-screen picture between its
// environment prims at 0x10 and 0x13), 0x1FC on the screen
static Primitive* ModLibText(
    Primitive* p, s16 x, s16 y, const char* s, u16 pr) {
    Primitive* q = func_us_801B1064(p, x, y, s, 0x196);

    for (; p != q && p != NULL; p = p->next) {
        p->priority = pr;
    }
    return q;
}

// a line's width as func_us_801B1064 draws it: a space 4 px, i and l 7,
// an apostrophe 6, the others 8 (the game's strings end 0xFF 0x00)
static s16 ModLibWidth(const char* s) {
    s16 w = 0;
    u8 ch;

    while ((ch = *s++) != 0xFF) {
        w += !ch                              ? 4
             : ch == CH('i') || ch == CH('l') ? 7
             : ch == CH('\'')                 ? 6
                                              : 8;
    }
    return w;
}

// func_us_801B8958: the list's 7 rows, then the subtitles of the message
// playing (centred, near the screen's bottom), then the rest hidden
static void ModLibDraw(Primitive* prim, Entity* self) {
    const ModLibCue* c;
    s16 y;
    s32 i, j, t, on;

    y = 16;
    j = self->ext.et_801B6F30.unk82;
    for (i = 0; i < MOD_LIB_ROWS; i++, j++) {
        prim = ModLibText(prim, 16, y, ModLibName(self, j), 0x11);
        y += 12;
    }
    on = 0;
    if (g_LibCastOn) {
        t = g_GameTimer - g_LibCastT0;
        c = g_LibCues[g_LibCastOn - 1];
        while (c[1].a && c[1].t <= t) {
            c++;
        }
        if (!c->a || (!c[1].a && c[1].t <= t)) {
            g_LibCastOn = 0; // (its end)
        } else {
            on = 1;
            y = c->b ? LIB_SUB_Y : LIB_SUB_Y + 5;
            prim =
                ModLibText(prim, 128 - ModLibWidth(c->a) / 2, y, c->a, 0x1FD);
            if (c->b) {
                prim = ModLibText(
                    prim, 128 - ModLibWidth(c->b) / 2, y + 11, c->b, 0x1FD);
            }
        }
    }
    ModLibBox(on);
    while (prim != NULL && prim != g_LibBox) {
        prim->drawMode = DRAW_HIDE;
        prim = prim->next;
    }
}
#endif
