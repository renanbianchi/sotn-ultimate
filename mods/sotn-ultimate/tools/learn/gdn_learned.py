# SPDX-License-Identifier: AGPL-3.0-or-later
# SOTN Ultimate column learner: the Garden's per-strip drop columns (gdn_columns.txt).
# See README.md here for its
# inputs, what it writes and the hand additions after it.
"""His per-strip drop column (0-4), learned from the sheet; '.' = no sheet
data there (keep the converter's column 4)."""
import numpy as np
from PIL import Image
PH = {
    1: "1111111101111111111111111111111111113313313313313313313313313432",
    3: "1111110000000000000000000000000033003000300030003000333322131111",
    2: "4444344443434444",
}
def narrow_learned(img, room):
    s = PH[room]; H, W = img.shape[:2]
    out = np.zeros((H, W * 4 // 5, 4), img.dtype)
    for k in range(W // 20):
        ph = int(s[k]) if k < len(s) and s[k] != "." else 4
        keep = [c for c in range(20) if c % 5 != ph]
        out[:, k * 16:(k + 1) * 16] = img[:, k * 20:(k + 1) * 20][:, keep]
    return out
