// SPDX-License-Identifier: AGPL-3.0-or-later
// (only the stage's macro, not no3.h, whose mod shaft code would be
// compiled into this file too: the shared Update calls the trapdoor shaft
// fix in NO3 and NP3, src/st/st_update.h)
#define STAGE_IS_NO3
#include <game.h>
#if defined(MOD_ULTIMATE)
#include "../../../mods/sotn-ultimate/src/screen/forest_bar.h"
#endif
#include "../st_update.h"
