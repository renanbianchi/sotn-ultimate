#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-or-later
# Saturn port mod: build the left-hand (WEAPON1) copy of modded weapons.
#
# The left hand loads the same weapon from WEAPON1.BIN: its own graphics,
# code linked by weapon1.ld (0x8017D000) with g_HandId = 1 (upstream's
# src/weapon/right_hand.c; the header is w_init.c). The decomp links most
# WEAPON1 copies from the retail asm, which would mismatch any weapon the mod
# changes (e.g. weapon 21's food frames), so this compiles those weapons for
# hand 1 the way tools/builds/gen.py compiles hand 0, and splices them
# into a copy of the retail file as build/us/WEAPON1.BIN (make disk prefers
# build/us). Each weapon slot is 0x7000 bytes: 0x4000 graphics, 0x3000 code.
#
# Usage: build_weapon1.sh [--check] ID...   (--check: compare with retail)
set -euo pipefail
cd "$(dirname "$0")/../../.."
CHECK=0
if [ "${1:-}" = "--check" ]; then CHECK=1; shift; fi
OUT=build/us/mod/weapon1
mkdir -p "$OUT"
# always start from the retail file so slots the mod leaves alone stay retail
if [ $CHECK = 0 ]; then cp disks/us/BIN/WEAPON1.BIN "$OUT/WEAPON1.BIN"; fi

for id in "$@"; do
    VERSION=us mipsel-linux-gnu-cpp -DW_$id -DWEAPON1 -lang-c -Iinclude -Iinclude/psxsdk \
        -undef -Wall -fno-builtin -Dmips -D__GNUC__=2 -D__OPTIMIZE__ -D__mips__ -D__mips \
        -Dpsx -D__psx__ -D__psx -D_PSYQ -D__EXTENSIONS__ -D_MIPSEL -D_LANGUAGE_C \
        -DLANGUAGE_C -DNO_LOGS -DHACKS -DUSE_INCLUDE_ASM -D_internal_version_us -DSOTN_STR \
        src/weapon/w_$id.c | tools/sotn_str/target/release/sotn_str process --sjis |
        bin/cc1-psx-26 -G0 -w -funsigned-char -fpeephole -ffunction-cse \
            -fpcc-struct-return -fcommon -fverbose-asm -msoft-float -g -quiet \
            -mcpu=3000 -fgnu-linker -mgas -gcoff -O2 |
        bin/cmaspsx 2.34 |
        mipsel-linux-gnu-as -Iinclude -march=r3000 -mtune=r3000 -no-pad-sections \
            -O1 -G0 -o "$OUT/w_$id.c.o"
    # the objects upstream links for hand 0 (build.ninja's w0_$id.elf), with
    # this hand-1 compile of the weapon and right_hand.c (g_HandId = 1) in
    # place of left_hand.c; a data .s it lists is assembled here as is
    OBJS=$(python3 - "$id" "$OUT" <<'EOF'
import re, sys
wid, out = sys.argv[1:]
t = open("build.ninja").read()
m = re.search(r"^build build/us/weapon/w0_%s\.elf: psx-ld weapon0\.ld \| \$\n(.*?)\n  version" % wid,
              t, re.S | re.M)
objs = m.group(1).replace("$", " ").split()
res = []
for o in objs:
    if o == "build/us/src/weapon/w_%s.c.o" % wid:
        res.append("%s/w_%s.c.o" % (out, wid))
    elif o == "build/us/src/weapon/left_hand.c.o":
        res.append("build/us/src/weapon/right_hand.c.o")
    else:
        res.append(o)
assert "%s/w_%s.c.o" % (out, wid) in res and "build/us/src/weapon/right_hand.c.o" in res, objs
print(" ".join(res))
EOF
)
    # the weapon's own BSS that splat lists at its hand-0 address (e.g.
    # w_017's D_7B000_8017B0F4): the hand-1 copy has it 0x3000 higher
    DEFSYMS=$(mipsel-linux-gnu-nm -u "$OUT/w_$id.c.o" | awk '{print $2}' |
        python3 -c '
import re, sys
want = set(sys.stdin.read().split())
for l in open("build/us/config/undefined_syms_auto.us.weapon.txt"):
    m = re.match(r"(\w+) = 0x([0-9A-Fa-f]+);", l.strip())
    if m and m.group(1) in want and 0x8017A000 <= int(m.group(2), 16) < 0x8017D000:
        print("--defsym=%s=0x%X" % (m.group(1), int(m.group(2), 16) + 0x3000))
')
    mipsel-linux-gnu-ld -nostdlib --no-check-sections -Map "$OUT/w1_$id.map" -T weapon1.ld \
        -T config/undefined_syms.us.txt -T build/us/config/undefined_funcs_auto.us.weapon.txt \
        -T build/us/config/undefined_syms_auto.us.weapon.txt -o "$OUT/w1_$id.elf" \
        $OBJS $DEFSYMS
    mipsel-linux-gnu-objcopy -O binary "$OUT/w1_$id.elf" "$OUT/w1_$id.bin"
    # pointers the link cannot move: the decomp's data .s (assembled as is)
    # spells some table entries as raw bytes, which only the first entry of
    # a table gets as a symbol (e.g. w_001's punch animations,
    # D_B000_8017AF44: entries 1-4 kept hand 0's 0x8017AF28 / 0x8017AEF8,
    # so a left punch took its hitboxes from the right hand's weapon). Any
    # data word pointing into hand 0 (0x8017A000-0x8017CFFF) is one of
    # them: the hand-1 copy has it 0x3000 higher
    python3 - "$OUT/w1_$id.map" "$OUT/w1_$id.bin" <<'EOF'
import re, struct, sys
mapf, binf = sys.argv[1:]
d = bytearray(open(binf, "rb").read())
# (weapon1.ld: one section, .data and .rodata first, then .text: the data
# ends where the first code does)
code = [int(m.group(1), 16) for m in re.finditer(
    r"^ \.text\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)", open(mapf).read(), re.M)
    if int(m.group(2), 16)]
n = 0
for k in range(0, min(code) - 0x8017D000, 4):
    v = struct.unpack_from("<I", d, k)[0]
    if 0x8017A000 <= v < 0x8017D000:
        struct.pack_into("<I", d, k, v + 0x3000)
        n += 1
open(binf, "wb").write(d)
if n:
    print("weapon %s hand 1: %d hand-0 pointers moved" % (mapf.split("w1_")[-1][:3], n))
EOF
    size=$(stat -c %s "$OUT/w1_$id.bin")
    if [ "$size" -gt 12288 ]; then echo "FAIL weapon $id hand 1 code is $size bytes (> 0x3000)"; exit 1; fi
    truncate -c -s 12288 "$OUT/w1_$id.bin"
    slot=$((10#$id * 0x7000))
    # the graphics: upstream's WEAPON1 ones (assets/weapon1, which differ
    # from WEAPON0's for some weapons), with the mod's edits (e.g. weapon
    # 21's Saturn foods, port_saturn_food.py)
    gfx=build/us/assets/weapon1/f1_$id.bin
    [ "$(stat -c %s "$gfx")" = 16384 ] || { echo "FAIL $gfx is not 0x4000 bytes"; exit 1; }
    if [ $CHECK = 1 ]; then
        if cmp -s <(tail -c +$((slot + 0x4000 + 1)) disks/us/BIN/WEAPON1.BIN | head -c 12288) "$OUT/w1_$id.bin"; then
            echo "OK   weapon $id hand 1 code matches retail WEAPON1"
        else
            echo "DIFF weapon $id hand 1 code differs from retail WEAPON1:"
            cmp -l <(tail -c +$((slot + 0x4000 + 1)) disks/us/BIN/WEAPON1.BIN | head -c 12288) "$OUT/w1_$id.bin" | head -5
        fi
        continue
    fi
    dd if="$gfx" of="$OUT/WEAPON1.BIN" bs=1 seek=$slot conv=notrunc status=none
    dd if="$OUT/w1_$id.bin" of="$OUT/WEAPON1.BIN" bs=1 seek=$((slot + 0x4000)) conv=notrunc status=none
    echo "weapon $id: hand 1 copy spliced into WEAPON1.BIN"
done
[ $CHECK = 1 ] || cp "$OUT/WEAPON1.BIN" build/us/WEAPON1.BIN
