// The stage name banner's mod hook (src/st/e_stage_name_us.h): a banner of
// our own, loaded by the popup itself into the name's VRAM page. The PT-BR
// disc's Portuguese banners (mod_ptbr_names.h, when the language is PT) and
// the inverted castle's English banners (mod_inv_names.h, which the retail
// game lacks; inv_names.py). MOD_SN_DYN: this stage has one (its rows, 40
// or 63 for two lines, set per popup).
#if defined(MOD_PTBR)
#include "../../include/mod_ptbr_names.h"
#endif
#if defined(MOD_ULTIMATE)
#include "../../include/mod_inv_names.h"
#endif

#if defined(MOD_PTBR) && !defined(MOD_PTBR_NAME_NONE)
#define SN_HAS_PT
#endif
#if defined(MOD_ULTIMATE) && !defined(MOD_INV_NAME_NONE)
#define SN_HAS_INV
// (the banner's "seen" flag: its own, not NULL_STAGE_FLAG, NO0's)
#undef STAGE_FLAG
#define STAGE_FLAG MOD_INV_FLAG
#endif

#if defined(SN_HAS_PT) || defined(SN_HAS_INV)
#define MOD_SN_DYN
#if defined(SN_HAS_PT)
#if defined(MOD_PTBR_NAME_BLOCK)
#define SN_DATA ((u_long*)(0x801E8000 + MOD_PTBR_NAME_BLOCK))
#define SN_PT()                                                                \
    (MOD_PTBR_TEXT_PT() && *(u32*)0x801E8000 == MOD_PTBR_NAMES_MAGIC)
#else
#define SN_DATA ((u_long*)g_ModPtbrStageName)
#define SN_PT() (MOD_PTBR_TEXT_PT())
#endif
#endif
#define SN_ROWS snRows
#define SN_SH snSh
#define SN_TOP snTop
#define SN_STRIPS snStrips
#define SN_LOAD()                                                              \
    (snRows = self->ext.stpopup.modRows, snSh = snRows > 40,                   \
     snTop = 177 - (snRows >> 1), snStrips = (snRows + snSh) >> snSh)
#define SN_LOCAL                                                               \
    s32 snRows, snSh, snTop, snStrips;                                         \
    SN_LOAD()

static void ModPtbrStageName(Entity* self) {
    GfxBank** banks;
    GfxBank* keep;
    GfxBank* bank;

    self->ext.stpopup.modRows = 40;
#if defined(SN_HAS_PT)
    if (SN_PT()) {
        self->ext.stpopup.modRows = MOD_PTBR_NAME_ROWS;
        bank = (GfxBank*)g_ModPtbrNameBank;
    } else
#endif
    {
#if defined(SN_HAS_INV)
        // (English, or a language with no banner of its own here)
        self->ext.stpopup.modRows = MOD_INV_NAME_ROWS;
        bank = (GfxBank*)g_ModInvNameBank;
#else
        return; // (a stage room is tight: NO4 on the PT-BR disc)
#endif
    }
    banks = g_api.o.gfxBanks;
    keep = banks[0];
    banks[0] = bank;
    g_api.LoadGfxAsync(ANIMSET_OVL(0));
    banks[0] = keep;
}
#else
#define SN_ROWS 40
#define SN_SH 0
#define SN_STRIPS 40
#define SN_LOCAL
#define ModPtbrStageName(self)

// the text's top row on screen (157 for the retail 40 rows: centred on 177)
#define SN_TOP (177 - (SN_ROWS >> 1))
#endif
