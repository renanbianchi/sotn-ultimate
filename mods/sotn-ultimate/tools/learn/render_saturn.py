# SPDX-License-Identifier: AGPL-3.0-or-later
"""Render a Saturn stage room's layers (0 and 2) at full Saturn width, the
learners' Saturn inputs, from the author's own disc (disks/saturn).
usage: render_saturn.py STAGE ROOM OUTPREFIX
  STAGE_15 = the Underground Garden (sat_room<R>), STAGE_16 = the Cursed
  Prison (prs_room<R>); writes OUTPREFIX_L0.png and OUTPREFIX_L2.png"""
import os
import sys
from PIL import Image
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../../.."))
sys.path.insert(0, os.path.join(ROOT, "tools/saturn"))
import tile_dumper  # noqa: E402

stage, room, prefix = sys.argv[1], int(sys.argv[2]), sys.argv[3]
SAT = os.path.join(ROOT, "disks/saturn")
prg = open(os.path.join(SAT, stage + ".PRG"), "rb").read()
mp = open(os.path.join(SAT, stage + ".MAP"), "rb").read()
for layer in (0, 2):
    try:
        chars, pal, tmap = tile_dumper.stage_streams(prg, mp, room, layer)
    except Exception as e:  # a room without that layer
        print("layer", layer, "error", e)
        continue
    w, h, px, _ = tile_dumper.render_layer(chars, pal, tmap, transparent_zero=True)
    Image.frombytes("RGBA", (w, h), bytes(px[:w * h * 4])).save("%s_L%d.png" % (prefix, layer))
    print("room", room, "layer", layer, w, h)
