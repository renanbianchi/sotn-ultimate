# Column learners

The Saturn's art is drawn for a 320-pixel-wide screen. SOTN Ultimate narrows
it to 4/5 for the PS1's 256 pixels by dropping one column in five. Where a
better choice of columns is known, the tables in `tools/` say which Saturn
column each PS1 column shows. They hold only numbers, applied to the player's
own Saturn disc.

Most of those choices come from **Soldjermon**'s PS1-proportioned rips of
the Saturn stages (spriters-resource), credited in the staff roll. The
scripts here learned the tables by comparing his rips with the Saturn's art.
His sheets are never in the repo: give their paths with `--sheet`.

All scripts run from the repo root with the repo's `.venv/bin/python`.

## Inputs

- **His sheets**: the Underground Garden sheet (`sheet_full.png` in the old
  scratch work) and the Cursed Prison sheet (`sheet.png`).
- **Saturn room renders** (`sat_room<R>_L<layer>.png` for the Garden,
  `prs_room<R>_L<layer>.png` for the Prison): each room layer drawn from the
  user's Saturn disc at full Saturn width: `render_saturn.py STAGE_15 R
  WORK/sat_room<R>` (Garden) or `render_saturn.py STAGE_16 R WORK/prs_room<R>`
  (Prison), on `tools/saturn/tile_dumper.py`. The learners read them from
  `--work`.
- **Our built rooms** (`fin/final_room<R>_bg.png`, `_fg.png`): written by
  `render_room.py ROOM OUTDIR` after a build, with `WORKNAME=prs` for the
  Prison. The sprite learners use them as the background under his figures.

## Scripts and their tables

| Script | Writes | Table in `tools/` |
|---|---|---|
| `gdn_learned.py` | per-strip drop column (the `PH` table in the file) | `gdn_columns.txt` |
| `gdn_cells.py` (+ `gdn_percell.py`) | `gdn_cells.txt` | `gdn_cells.txt` |
| `gdn_pillar_edit.py WORK` | from the author's redrawn pillar (`pillar.png`) | `gdn_pillar_edit.txt` |
| `prs_cells.py` | `prs_cells.txt`, `prs_cells_near.txt` | the same two files |
| `prs_deco.py` | decoration columns, nudges, pixel touch-ups (images 14-19) | `prs_deco_columns.txt` |
| `prs_torch.py` | the tower's ram sconce (image 7, its touch-ups) | `prs_deco_columns.txt` |
| `prs_candles.py` | candelabra, cage, short stand (images 1, 3, 6) | `prs_deco_columns.txt` |
| `prs_door.py` | sinking block, floor plate, item holder (prints) | `prs_assets.py` (`SWITCH`), `prs_deco_columns.txt` (image 10) |

## Hand additions after the learners

The tables are the learners' output plus a few additions made by hand, so
running a learner alone does not rebuild its table byte for byte:

- `prs_deco_columns.txt`: the sections for images 7, 1, 3, 6 and 10 were
  appended to the decorations' output, each with its comment; columns
  17-21 pad image 10 to the 19 columns the frame asks for.
- `prs_assets.py`: the block and plate columns (`COLUMN_KEEP` of `SWITCH`)
  and their 1-pixel shift left (`PART_DX`) are written in the code from
  `prs_door.py`'s output; the broken stand's 1-pixel shift right
  (`STAND_IMAGE`, `STAND_DX`) is by hand.
- `prs_cells_plate.txt`: the floor plate copy cleared from the tiles is by
  hand (15 pixels), not learned.
- `gdn_pillar_edit.txt`: from the author's own pixel edit of the pillar.

Where no rip exists (the flames, the Specter), the converter picks the
columns that lose the least instead (`saturn_sprites.COLUMN_PICK`).
