// SPDX-License-Identifier: AGPL-3.0-or-later
#include "slb.h"

// Saturn port: as the Garden's (its collected-item bits 800-807); the boss
// stage places no heart drops
#define HEART_DROP_CASTLE_FLAG 800

#if TARGET == TARGET_PSP
#define GOLD_COLLECT_TEXT                                                      \
    _S("$1"), _S("$25"), _S("$50"), _S("$100"), _S("$250"), _S("$400"),        \
        _S("$700"), _S("$1000"), _S("$2000"), _S("$5000"),
#endif

#include "../../../../../src/st/e_collect.h"
