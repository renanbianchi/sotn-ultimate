# SPDX-License-Identifier: AGPL-3.0-or-later
# SOTN Ultimate column learner: renders our built room layers (the learners' fin/ inputs).
# See README.md here for its
# inputs, what it writes and the hand additions after it.
"""Render a Garden room's final layers from build/mod-work/gdn (after
pillar fix + repack remap). usage: render_room.py ROOM OUTDIR"""
import json, os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import gdn_assets as g
from PIL import Image
room, out = int(sys.argv[1]), sys.argv[2]
W = g.work_dir(os.environ["WORKNAME"]) if os.environ.get("WORKNAME") else g.WORK
graphics = open(os.path.join(W, "graphics.bin"), "rb").read()
pr = open(os.path.join(W, "palettes.bin"), "rb").read()
pals = [struct.unpack_from("<16H", pr, i) for i in range(0, len(pr), 32)]
td = {k: open(os.path.join(W, f"tiledefs.{k}.bin"), "rb").read() for k in ("gfx_page", "gfx_index", "clut")}
conv = json.load(open(os.path.join(W, "rooms.layers.json")))[room]
for part in ("fg", "bg"):
    c = conv[part]
    d = open(os.path.join(W, c["data"] + ".tilelayout.bin"), "rb").read()
    tm = struct.unpack("<%dH" % (len(d) // 2), d)
    w = c["right"] - c["left"] + 1; w16 = w * 16; h16 = len(tm) // w16
    im = Image.new("RGBA", (w16 * 16, h16 * 16))
    p = im.load()
    for i, t in enumerate(tm):
        if not t: continue
        sl = g.conv_slot(td["gfx_page"][t], td["gfx_index"][t]); pal = pals[td["clut"][t]]
        X, Y = (i % w16) * 16, (i // w16) * 16
        for k in range(256):
            v = graphics[sl * 256 + k]
            if v:
                col = pal[v]
                p[X + k % 16, Y + k // 16] = ((col & 31) * 255 // 31, ((col >> 5) & 31) * 255 // 31, ((col >> 10) & 31) * 255 // 31, 255)
    im.save(os.path.join(out, "final_room%d_%s.png" % (room, part)))
print("ok")
