#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# Saturn port mod: build the Skeleton Leader's boss stage assets (stage SLB).
#
# The Saturn fights the Skeleton Leader in the Underground Garden's room 2
# (STAGE_15, cell (21,44), one screen). Here that room is a stage of its own,
# as the PS1's boss rooms are (the Garden's overlay, sound bank and sprite
# pages had no room left for it): stage STAGE_TE5 (0x4A), the unused retail
# TE5 files (build/us/TE5.BIN, F_TE5.BIN, SD_ZKTE5; mods/sotn-ultimate/tools/
# build_slb.sh). Same pipeline as the Garden: this runs
# mods/sotn-ultimate/tools/gdn_assets.py with the boss stage's values. The
# conversion and the tile packing are the whole Garden's (the same tiles, in
# the same places: build/us/F_TE5.BIN and the tile pages 12-15 with the red
# mist behind the room), but only room 2 is written, as the stage's room 0,
# with a transition cell on its left, (20,44), into teleport 0x7E back to the
# Garden's room 3 (the stage writes that teleport, see
# mods/sotn-ultimate/src/garden/slb/st_update.c). The Garden's own record for
# (21,44) is the transition cell the other way (gdn_assets.ROOM_TRANSITIONS).
# Sprites: room 2's garden scene and the boss with its door pillar, one
# graphics bank (gfxBanks 1; with the tile pages 0, the stage's first).
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gdn_assets as ga  # noqa: E402
from mod_work import work_dir  # noqa: E402

ROOT = ga.ROOT

ga.OUT = os.path.join(ROOT, "assets/st/slb")
ga.SRC = os.path.join(ROOT, "mods/sotn-ultimate/src/garden/slb")
ga.WORK = work_dir("slb")
ga.CONFIG = os.path.join(ROOT, "mods/sotn-ultimate/config/mod_slb_assets.us.yaml")
ga.BUILD_CONFIG = os.path.join(ROOT, "build/us/slb_assets.us.yaml")
ga.F_FILE = os.path.join(ROOT, "build/us/F_TE5.BIN")
ga.KEEP_ROOMS = [2]
ga.ROOM_TRANSITIONS = {}
ga.EXITS = [((20, 44), ga.TP_BOSS_STAGE)]
ga.BOSS_DOOR = True
# one context, room 2's; gfxBanks 0 = its sprites plus the tile pages (the
# stage loads it when it starts; the pause menu's reload), 2 = the pages alone
ga.CONTEXT_BANKS = {"2": 1}
ga.RELOAD_BANKS = {"2": 0}
ga.ROOM_CONTEXT = {2: "2"}
ga.PAGE_BANK = 2
ga.SPRITE_GROUPS = {"scene": ("2",), "boss": ("2",)}
ga.SPRITE_SETS = [(3, "decorations")] + ga.BOSS_SPRITE_SETS
ga.PALETTE_BLOCKS = {}
ga.PSX_SPRITES = []
ga.STAGE_NAME_ROOMS = ()
ga.PUFF_PALETTE = True
ga.SATURN_IDS = {0x11: "E_ID_11", 0x44: "E_MOD_BOSS_CONTROLLER"}

# the Skeleton Leader narrowed by least-loss columns that keep its rare
# colours (reviewed with the 2026-12-18)
SKELETON_LEADER_BANK = 0x060F43C4
ga.saturn_sprites.COLUMN_PICK.add(SKELETON_LEADER_BANK)
ga.saturn_sprites.RARE_PICK.add(SKELETON_LEADER_BANK)
# its thrown pieces (frames 83-86) spin: a transparent border round their
# images (as the Skeleton Breeder's, gdn_assets.py)
ga.saturn_sprites.PAD_IMAGES.update((SKELETON_LEADER_BANK, i) for i in (46, 49, 50))

if __name__ == "__main__":
    ga.main()
