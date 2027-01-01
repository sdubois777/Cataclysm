"""The robes' handwraps for bare forearms, as a look of one slot: worn in place of `SKM_Robes_Hands_<Sex>` while the chest does not show the
robes' coat, whose cuffs hide where the short ones end. The rest is `gear_look_robes.py`."""

from __future__ import annotations

import gear_look_robes as robes

NAME = "RobesBare"
SIDES, SIDE, PLAIN, COVERS = {}, 1024, {}, {}
HIDES, COVERED = {"Hands": ()}, {}
ITEMS = {"Hands": "Gloves_Handwraps"}
TAKEN = {"Hands": "HandsLong"}
body, fitted_on, skeleton, picture, weights = robes.body, robes.fitted_on, robes.skeleton, robes.picture, robes.weights


def pieces(work, sex: str, which: str) -> list:
    return robes.pieces_from(work, sex, which, TAKEN)
