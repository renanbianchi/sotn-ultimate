#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""SOTN Ultimate: Richter's facing-down stairs stance with its back leg
lowered for a short drop (2026-12-07, prototype: game_mod.h
MOD_RIC_STAIR_LEGS; the author may discard it).

At a landing's edge the slope behind him (the higher step) is shorter than
the stance assumes (its back foot 8 px above the front). For drops of 4..7
px the back leg of frame 212's legs (sprite 0xC4's source, richter_196) is
turned down at the hip: the thigh with RotSprite (Scale2x x3, rotate,
sample back: clean pixel-art lines), the shin hanging from the knee (from
30 deg, his idle's left shin and boot, rows 39-43, as the author chose), the
holes and notches the turn leaves filled. Each is composed with the idle's
top half like the stance itself (gen_ric_stairs.compose) and packed in the
stance's buffer format. Called by gen_ric_stairs.py; writes nothing itself.
Pixel positions below are richter_196's (24x44 at frame 212's origin)."""
import math

import numpy as np

HIP = (7.5, 28.0)    # the thigh turns here
KNEE = (1.5, 32.5)   # the shin hangs from here (below the knee: the knee turns with the thigh, 2026-12-07)
BROWN = set(range(8, 14))
DROPS = (6, 7)  # (8: the stance as it is; 4-5 dropped: both legs side by side looked uncanny in game, 2026-12-07)


def scale2x(g):
    h, w = g.shape
    out = np.zeros((h * 2, w * 2), g.dtype)
    for y in range(h):
        for x in range(w):
            P = g[y, x]
            A = g[y - 1, x] if y > 0 else P
            B = g[y, x + 1] if x < w - 1 else P
            C = g[y, x - 1] if x > 0 else P
            D = g[y + 1, x] if y < h - 1 else P
            e0 = e1 = e2 = e3 = P
            if C == A and C != D and A != B:
                e0 = A
            if A == B and A != C and B != D:
                e1 = B
            if D == C and D != B and C != A:
                e2 = C
            if B == D and B != A and D != C:
                e3 = D
            out[2 * y, 2 * x], out[2 * y, 2 * x + 1] = e0, e1
            out[2 * y + 1, 2 * x], out[2 * y + 1, 2 * x + 1] = e2, e3
    return out


def rotsprite(cells, a, cx, cy):
    xs = [p[0] for p in cells]
    ys = [p[1] for p in cells]
    x0, y0, x1, y1 = min(xs) - 1, min(ys) - 1, max(xs) + 2, max(ys) + 2
    g = np.zeros((y1 - y0, x1 - x0), np.uint8)
    for (x, y), i in cells.items():
        g[y - y0, x - x0] = i
    for _ in range(3):
        g = scale2x(g)
    ca, sa = math.cos(a), math.sin(a)
    out = {}
    for oy in range(y0 - 12, y1 + 12):
        for ox in range(x0 - 12, x1 + 12):
            ux, uy = ox + 0.5 - cx, oy + 0.5 - cy
            sx, sy = cx + ux * ca - uy * sa, cy + ux * sa + uy * ca
            gx, gy = int((sx - x0) * 8), int((sy - y0) * 8)
            if 0 <= gy < g.shape[0] and 0 <= gx < g.shape[1] and g[gy, gx]:
                out[(ox, oy)] = int(g[gy, gx])
    return out


def angle_for(m):
    """the turn lowering the knee (and the hanging shin) by m px"""
    for i in range(0, 91):
        a = math.radians(i)
        ky = HIP[1] - (KNEE[0] - HIP[0]) * math.sin(a) + (KNEE[1] - HIP[1]) * math.cos(a)
        if ky - KNEE[1] >= m - 0.01:
            return a
    return math.radians(90)


def turned(legs, idle, m):
    """legs: frame 212's legs image (2D indices); idle: the idle's image.
    Returns the legs with the back foot m px lower (same origin; taller)."""
    H0, W0 = legs.shape
    thigh = lambda x, y: legs[y, x] in BROWN and x <= 9 and 27 <= y <= 32 and not (x <= 3 and y >= 33)
    shin = lambda x, y: legs[y, x] in BROWN and x <= 3 and 33 <= y <= 35
    leg = lambda x, y: thigh(x, y) or shin(x, y)
    w, h = W0 + 6, H0 + 8
    O = np.zeros((h, w), np.uint8)
    for y in range(H0):
        for x in range(W0):
            if legs[y, x] and not leg(x, y):
                O[y, x] = legs[y, x]
    a = angle_for(m)
    ca, sa = math.cos(a), math.sin(a)
    kx = HIP[0] + (KNEE[0] - HIP[0]) * ca + (KNEE[1] - HIP[1]) * sa
    ky = HIP[1] - (KNEE[0] - HIP[0]) * sa + (KNEE[1] - HIP[1]) * ca
    cells = {(x, y): int(legs[y, x]) for y in range(H0) for x in range(W0) if thigh(x, y)}
    for (ox, oy), i in rotsprite(cells, a, HIP[0], HIP[1]).items():
        if 0 <= ox < w and 0 <= oy < h:
            O[oy, ox] = i
    if a >= math.radians(30):
        # the idle's left shin and boot (rows 39-43, cols 1-5)
        for y in range(39, 44):
            for x in range(1, 6):
                if idle[y, x]:
                    O[int(round(y - 39 + 33 + ky - KNEE[1])), int(round(x - 1 + kx - KNEE[0]))] = idle[y, x]
    else:
        for y in range(33, 36):
            for x in range(0, 4):
                if shin(x, y):
                    O[int(round(y + ky - KNEE[1])), int(round(x + kx - KNEE[0]))] = legs[y, x]
    # holes enclosed by the sprite take a neighbour's colour
    outside = set()
    stack = [(x, y) for x in range(w) for y in (0, h - 1)] + [(x, y) for y in range(h) for x in (0, w - 1)]
    while stack:
        x, y = stack.pop()
        if (x, y) in outside or not (0 <= x < w and 0 <= y < h) or O[y, x]:
            continue
        outside.add((x, y))
        stack += [(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)]
    holes = [(x, y) for y in range(h) for x in range(w) if not O[y, x] and (x, y) not in outside]
    while holes:
        rest = []
        for x, y in holes:
            for nx, ny in ((x - 1, y), (x, y - 1), (x + 1, y), (x, y + 1)):
                if 0 <= nx < w and 0 <= ny < h and O[ny, nx]:
                    O[y, x] = O[ny, nx]
                    break
            else:
                rest.append((x, y))
        if len(rest) == len(holes):
            break
        holes = rest
    # notches in the back leg's columns (0-7): leg right above and below,
    # or on both sides (the gap between the legs, cols 8-9, stays)
    for _ in range(3):
        fill = {}
        for y in range(26, h - 1):
            for x in range(1, 8):
                if O[y, x]:
                    continue
                if O[y - 1, x] and O[y + 1, x]:
                    fill[(x, y)] = O[y - 1, x]
                elif O[y, x - 1] and O[y, x + 1]:
                    fill[(x, y)] = O[y, x - 1]
        for (x, y), v in fill.items():
            O[y, x] = v
    return O


IDLE_HIP = (8.5, 29.5)  # the idle's left (back) leg turns here
IDLE_FOOT_DY = 14.0      # its foot, below the hip (its leg: down and back)
IDLE_FOOT_DX = -6.0
IDLE_BOOT_Y = 40          # the idle's boot: rows 40-43 (put back unturned)
IDLE_ANKLE = (2.5, 40.0)  # where it hangs from the shin


def early(legs, idle, k):
    """Frame 212's legs with its back leg replaced by the idle's left
    (standing) leg, swung back at the hip until its foot is k px higher, on
    the landing at k px onto the slope (2026-12-07: +1..+5; the idle's
    frame and 212's share their origin, (-10, -20)). Swung whole (RotSprite,
    small angles): one thigh, one knee, joined at the hip (raised by rows
    instead, its thigh left the hip and its knee doubled: 2026-12-07).
    The stance's own back thigh goes, row 26 included (left there, it read
    as a knee beside the front leg); the hip rows above the leg take the
    idle's own pixels (its coat over the hip). Returns the image and its
    left edge's shift (a column added on the left for the swung foot)"""
    BACK = 8  # (room for the swung foot: the buffers are 32 wide)
    H = max(legs.shape[0], idle.shape[0]) + 1
    W = max(legs.shape[1], idle.shape[1]) + BACK
    O = np.zeros((H, W), np.uint8)
    st_leg = lambda x, y: legs[y, x] in BROWN and x <= 9 and y >= 26
    for y in range(legs.shape[0]):
        for x in range(legs.shape[1]):
            if legs[y, x] and not st_leg(x, y):
                O[y, x + BACK] = legs[y, x]
    # the swing (the foot back and up): y' = dx sin a + dy cos a
    best = 0.0
    for i in range(0, 600):
        ang = math.radians(i / 10)
        if IDLE_FOOT_DY - (IDLE_FOOT_DX * math.sin(ang) + IDLE_FOOT_DY * math.cos(ang)) >= k - 0.01:
            best = ang
            break
    # the leg down to the ankle swung (RotSprite), the boot itself not
    # (turned, its 4 rows shrank to a few px: "his foot looks tiny", 
    # 2026-12-07): the idle's boot, rows 40-43, put back whole under the
    # swung ankle
    cells = {(x + BACK, y): int(idle[y, x]) for y in range(29, IDLE_BOOT_Y)
             for x in range(0, 10) if idle[y, x] in BROWN}
    for (ox, oy), i in rotsprite(cells, -best, IDLE_HIP[0] + BACK, IDLE_HIP[1]).items():
        if 0 <= ox < W and 0 <= oy < H and not O[oy, ox]:
            O[oy, ox] = i
    sa, ca = math.sin(best), math.cos(best)
    ax, ay = IDLE_ANKLE[0] - IDLE_HIP[0], IDLE_ANKLE[1] - IDLE_HIP[1]
    nx = IDLE_HIP[0] + ax * ca - ay * sa  # (the swing: back and up)
    ny = IDLE_HIP[1] + ax * sa + ay * ca
    dx, dy = int(round(nx - IDLE_ANKLE[0])), int(round(ny - IDLE_ANKLE[1]))
    for y in range(IDLE_BOOT_Y, idle.shape[0]):
        for x in range(0, 8):
            if idle[y, x] in BROWN:
                tx, ty = x + BACK + dx, y + dy
                if 0 <= tx < W and 0 <= ty < H:
                    O[ty, tx] = idle[y, x]
    # the hip: rows 26..31, the stance's columns 0-9, from the idle (its
    # coat flap down to between the legs: the gap under it showed, 
    # 2026-12-07)
    for y in range(26, 32):
        for x in range(0, 10):
            if not O[y, x + BACK] and idle[y, x]:
                O[y, x + BACK] = idle[y, x]
    # enclosed holes, then notches in the back leg's columns
    h, w = O.shape
    outside = set()
    stack = [(x, y) for x in range(w) for y in (0, h - 1)] + [(x, y) for y in range(h) for x in (0, w - 1)]
    while stack:
        x, y = stack.pop()
        if (x, y) in outside or not (0 <= x < w and 0 <= y < h) or O[y, x]:
            continue
        outside.add((x, y))
        stack += [(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)]
    for y in range(h):
        for x in range(w):
            if not O[y, x] and (x, y) not in outside:
                for nx, ny in ((x - 1, y), (x, y - 1), (x + 1, y), (x, y + 1)):
                    if 0 <= nx < w and 0 <= ny < h and O[ny, nx]:
                        O[y, x] = O[ny, nx]
                        break
    for _ in range(2):
        fill = {}
        for y in range(26, h - 1):
            for x in range(1, 9 + BACK - 1):
                if O[y, x]:
                    continue
                if O[y - 1, x] and O[y + 1, x]:
                    fill[(x, y)] = O[y - 1, x]
                elif O[y, x - 1] and O[y, x + 1]:
                    fill[(x, y)] = O[y, x - 1]
        for (x, y), v in fill.items():
            O[y, x] = v
    return O, -BACK


EARLY = (1, 2, 3, 4, 5)  # px onto the slope: the idle's leg that many px up


def stair_legs(compose, pack, idle_part, down_part):
    """The C lines for the lowered-leg stances (drops 4..7), packed like the
    stance's own buffer"""
    legs, lx, ly = down_part
    idle_img = idle_part[0]
    out = []
    for k in EARLY:
        img, shift = early(legs, idle_img, k)
        out.append(pack(*compose(idle_part, (img, lx + shift, ly))))
    for d in DROPS:
        img = turned(legs, idle_img, 8 - d)
        out.append(pack(*compose(idle_part, (img, lx, ly))))
    L = ["#if defined(MOD_RIC_STAIR_LEGS)",
         "// the facing-down stance with its back foot lower: 1..5 px onto the",
         "// slope the idle's leg 1..5 px up, then drops of 6, 7 px",
         "// px (gen_ric_stair_legs.py; src/characters/richter/pl_setstep_mod_stairs.h)",
         "u8 g_RicStairLegs[%d][RIC_STAIR_BUF] = {" % (len(EARLY) + len(DROPS))]
    for data in out:
        L.append("    {" + ", ".join("0x%02X" % b for b in data) + "},")
    L += ["};", "#endif"]
    return L


# Facing up (frame 211's legs, richter_195 at (-8, -21); its front foot 8 px
# up, on the higher step). Where the step ahead is only k px up (the top
# landing ahead, or the stairs' foot ahead on the flat) its front leg comes
# down (2026-12-08, mock iterations):
# - 1..3 px: the idle's own front leg (its tall boot reaches the coat), k px
#   up, its top k rows tucked under the hip (a lowered stance leg needed a
#   long trouser thigh: "abnormally thick", "look at his proportions");
# - 4, 5: raise 6's leg and boot moved down 2, 1 px, the gap under the coat
#   in the shadow grey (the idle's leg was uncanny at 5: user);
# - 6, 7: the stance's own bent leg 8 - k px down, the gap it leaves under
#   the coat shadowy white (the coat's light grey, its darker grey over the
#   knee and on the right edge), only as wide as the shin.
UP_RAISES = (1, 2, 3, 4, 5, 6, 7)
UP_TOP = 28  # the idle's front boot's top row (idle coordinates)


def up_front(legs, x, y):
    h, w = legs.shape
    return 0 <= y < h and 0 <= x < w and legs[y, x] in BROWN and x >= 11 and y >= 21


def up_tucked(legs, idle, k, idx, idy):
    H0, W0 = legs.shape
    O = np.zeros((H0 + 2, W0 + 2), np.uint8)
    H, W = O.shape
    for y in range(H0):
        for x in range(W0):
            if legs[y, x] and not up_front(legs, x, y):
                O[y, x] = legs[y, x]
    for y in range(UP_TOP, idle.shape[0]):
        for x in range(13, idle.shape[1]):
            ty = y + idy - k
            if idle[y, x] not in BROWN or ty < UP_TOP + idy:
                continue
            tx = x + idx
            if 0 <= tx < W and 0 <= ty < H:
                O[ty, tx] = idle[y, x]
    # the idle's hip over its boot, where empty
    for y in range(24, UP_TOP + 1):
        for x in range(12, idle.shape[1]):
            tx, ty = x + idx, y + idy
            if idle[y, x] and idle[y, x] not in BROWN and 0 <= tx < W and not O[ty, tx]:
                O[ty, tx] = idle[y, x]
    return O


def up_moved(legs, k):
    m = 8 - k
    H0, W0 = legs.shape
    O = np.zeros((H0 + 2, W0 + 2), np.uint8)
    H = O.shape[0]
    for y in range(H0):
        for x in range(W0):
            if legs[y, x] and not up_front(legs, x, y):
                O[y, x] = legs[y, x]
    for y in range(H0):
        for x in range(W0):
            if up_front(legs, x, y) and y + m < H:
                O[y + m, x] = legs[y, x]
    sx = [x for x in range(W0) for y in range(31, H0) if up_front(legs, x, y)]
    s0, s1 = min(sx), max(sx)
    for x in range(max(10, s0), min(19, W0, s1 + 1)):
        ys = [y for y in range(H0) if up_front(legs, x, y)]
        if not ys or min(ys) > 26:  # (the shin's own edge: no thigh over it)
            continue
        t = min(ys)
        for y in range(t, t + m):
            if not O[y, x]:
                O[y, x] = 3 if y >= t + m - 2 or x == s1 else 4
    for y in range(24, min(36, H)):  # 1 px gaps left beside the coat
        for x in range(9, 14):
            if not O[y, x] and O[y, x - 1] and O[y, x + 1]:
                O[y, x] = O[y, x + 1]
    return O


def up_shifted(legs, k):
    """raise 6's whole leg (boot and its shadowy thigh) 6 - k px down,
    behind the coat; the gap over it in the shadow grey"""
    six = up_moved(legs, 6)
    H0, W0 = legs.shape
    O = np.zeros((H0 + 2, W0 + 2), np.uint8)
    H, W = O.shape
    for y in range(H0):
        for x in range(W0):
            if legs[y, x] and not up_front(legs, x, y):
                O[y, x] = legs[y, x]
    base = O.copy()
    d = 6 - k
    for y in range(H):
        for x in range(W):
            if six[y, x] and not base[y, x] and y + d < H and not O[y + d, x]:
                O[y + d, x] = six[y, x]
    for x in range(10, W):
        ys = [y for y in range(21, H) if O[y, x] and not base[y, x]]
        if not ys:
            continue
        t = min(ys)
        above = [y for y in range(18, t) if base[y, x]]
        if not above or t - max(above) > 6:
            continue
        for y in range(max(above) + 1, t):
            O[y, x] = 3
    return O


def stair_up_legs(compose, pack, idle_part, up_part, fx, fy):
    """The C lines for the facing-up stances with the front foot lower
    (UP_RAISES), packed for frame 211's origin, each its own size"""
    legs, lx, ly = up_part
    idle_img, ix, iy = idle_part
    L = ["#if defined(MOD_RIC_STAIR_LEGS)",
         "// the facing-up stance with its front foot 1..7 px up",
         "// (gen_ric_stair_legs.py; src/characters/richter/pl_setstep_mod_stairs.h)"]
    for n, k in enumerate(UP_RAISES):
        img = (up_tucked(legs, idle_img, k, ix - lx, iy - ly) if k <= 3
               else up_shifted(legs, k) if k <= 5 else up_moved(legs, k))
        c = compose(idle_part, (img, lx, ly))
        data = pack(*c, fx, fy)
        data = data[:4 + data[0] * data[1] // 2]
        L.append("static u8 ric_stair_up%d[] = {%s};" % (k, ", ".join("0x%02X" % b for b in data)))
    # [0]: sprite 0xC3's own (the full stance), set by RicInit
    L.append("u8* g_RicStairUp[%d] = {NULL, %s};" % (len(UP_RAISES) + 1, ", ".join("ric_stair_up%d" % k for k in UP_RAISES)))
    L.append("#endif")
    return L
