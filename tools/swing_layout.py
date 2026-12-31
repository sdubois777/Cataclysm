"""THE SHEET OF A WEAPON'S SWING, AS NUMBERS: where its pictures lie, how its sixteen moments are laid out, and which sheets there are (2026-12-31).

NOTHING BUT THE STANDARD LIBRARY IS NAMED HERE, AND IT MUST STAY SO. The editor's own Python has neither numpy nor Pillow. The script that runs in
the editor (`tools/generate_swing_bands.py`) reads these numbers, and the tool that draws the pictures outside it (`tools/swing_sheet.py`, numpy
and Pillow) reads the same ones. The first machine turn of the swing stopped because the editor's script took them from the drawing tool.
"""
from __future__ import annotations

import pathlib

REPO = pathlib.Path(__file__).resolve().parent.parent
#: Where the drawn pictures wait for the editor, beside the library's other sheets, and the strips' corners (`tools/swing_bands.py write`).
FOLDER = REPO / "game" / "SourceArt" / "Effects"
BANDS = FOLDER / "swing_bands.json"

#: A cell of the sheet (points along the way, points across), how the sixteen lie in it, and how far the picture reaches in u and in v.
CELL, COLUMNS, ROWS, REACH = (512, 128), 2, 8, 1.2
MOMENTS = COLUMNS * ROWS
#: The time of the last moment, in which nothing is left: the game hides the strip then. The first is one step after the fast part begins.
LASTS = 0.30
STEP = LASTS / MOMENTS
#: WHERE THE FRONT STANDS IN EVERY MOMENT'S PICTURE (u): the picture is drawn round the front, and the game's material lays it on the strip
#: so that this place is where the weapon's tip is seen in that picture of the game (`UCataclysmSwingBandComponent`, its third number).
FRONT_AT = 1.0
#: THE STRIP'S BEGINNING IS A POINT: the hand's side begins this much of the way later than the tip's side, and it comes in over this much.
BEGINS = (0.10, 0.05)
#: THE PICTURE'S THREE COLOURS ARE NUMBERS: red the white light (as a square root, up to MOST_LIGHT), green how light the matter is that
#: covers (0 the kind's `Dark`, 1 its `Pale`), blue how much it covers. The hard edge's light counts EDGE_WEIGHT times a sliver's.
MOST_LIGHT, EDGE_WEIGHT = 16.0, 6.0
#: What each kind's matter and light are, as the material takes them (linear light): the darkest and the palest of what covers, and the light.
COLOURS = {
    "War": {"Dark": (0.194, 0.20, 0.21), "Pale": (0.504, 0.52, 0.546), "Light": (0.86 * 0.55, 0.90 * 0.55, 1.0 * 0.55)},
}

#: The sheets: which kind's matter on which band, and which of the kind's drawings it is (another one has other slivers and tears).
SHEETS = {
    "War_Sword_CutRight": ("War", "Sword_CutRight", 0),
    "War_Sword_CutLeft": ("War", "Sword_CutLeft", 1),
}
