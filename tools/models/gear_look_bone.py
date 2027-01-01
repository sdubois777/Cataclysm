"""The sixth set, bone and grave linen, as a LOOK for `player_gear_export.py` (what a look is: that file and `gear_look_iron.py` of the first set). All of it is made
before: the light nets on the five bodies of each sex, their places and weights (`player_bone_light.py`) and the pictures (`player_bone_bake.py`); here they are only
handed on. `<work>` is the folder those two wrote into.

WHAT EACH PIECE DOES WITH THE BODY'S SKIN IS IN `HIDES` AND `COVERED`: they are the figure's rows (`CataclysmPlayerFigure`, `WornRows`). THE BINDINGS LEAVE THE FINGERS'
ENDS BARE, so the hands are drawn. THE DIADEM TAKES NOTHING AWAY: hair, brows and beard stay.
"""

from __future__ import annotations

import functools
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import gear_look_shell as shell  # noqa: E402
import player_turned_faces  # noqa: E402
import player_worn_on_heads as on_heads  # noqa: E402

NAME = "Bone"
MIDDLE, SEXES = "Middle", ("Man", "Woman")
SIDES, SIDE = {"Chest": 2048, "Shoulders": 2048}, 1024
PLAIN: dict = {}
#: What covered skin is drawn in: the coat's leather and the trousers' hide, a little darker.
COVERS = {"Chest": ((0.0125, 0.0082, 0.0056), 0.85), "Pants": ((0.0150, 0.0110, 0.0080), 0.88), "Boots": ((0.0150, 0.0110, 0.0080), 0.88)}
#: cm the covered skin is drawn deeper than it is, so that it does not come through where an arm bends.
DEEPER = 0.8
#: The places of the skin a piece covers whole, on all ten bodies (`player_skin_places.PLACES`): they are not drawn.
HIDES = {"Head": (), "Shoulders": (), "Chest": ("Trunk", "UpperArms", "Forearms"), "Hands": ("Wrists",), "Belt": (), "Pants": ("Hips", "Thighs", "Knees"), "Boots": ("Feet",)}
#: The places that are drawn in the piece's own plain colour.
COVERED = {"Chest": ("Chest",), "Pants": ("Shins",), "Boots": ("Shins",)}
ITEMS = {"Head": "Head_Diadem", "Shoulders": "Shoulders_Shawl", "Chest": "Chest_Bonecoat", "Hands": "Gloves_Bindings", "Belt": "Belt_Cord", "Pants": "Pants_Wrappings",
         "Boots": "Boots_Footwraps"}
#: The faces whose forehead stands further out than the one the diadem is fitted on: it goes over them too.
BROADER = {"Man": ("ManK", "ManL"), "Woman": ("WomanE", "WomanF", "WomanG", "WomanK", "WomanL", "WomanM")}
#: cm the diadem sits higher than it was made, beside the ears, and how much more for each cm further back: its band lay on the tops of the ears.
LIFT, LEVEL = 2.3, 0.09
#: The diadem is fitted here to every head the game has: the export moves nothing of it.
AS_GIVEN = ("Head",)
#: A triangle whose points look another way than it does gets corners of its own (`player_gear_export.joined`): folds of the linen.
OWN_CORNERS = True
#: The belt's height on the middle bodies, cm.
BELT = {"Man": 98.5, "Woman": 103.0}
#: What is cloth: laid over the skin by itself. Every bone and every cord goes with the nearest of it in its slot.
CLOTHS = ("coat", "trousers", "glove", "forearm", "palm", "thumb", "index", "middle", "ring", "pinky", "shaft", "foot", "yoke", "band", "cord")
HARD = ("Head", "Shoulders", "Chest", "Hands", "Belt", "Boots")
#: What shows where bone is rubbed (`tools/gear_wear.py`, `Bare`): paler bone, not the steel of every other look's hard parts.
BARE = {(slot, "Solid"): (0.375, 0.292, 0.196, 0.0) for slot in HARD}
#: What neglect makes of each picture set at condition 0 (`Beaten`, `Faded`): bone goes grey-brown, linen yellow but never as dark as the leather.
NEGLECT = {**{(slot, "Solid"): {"Beaten": (0.72, 0.64, 0.56, 1.0)} for slot in HARD}, **{(slot, "Soft"): {"Faded": (0.80, 0.68, 0.52, 0.60)} for slot in ("Shoulders", "Hands")}}
#: The slots whose cloth is asked for dark spots when its pictures are written (`player_mended_pictures`).
MENDED = ("Chest", "Pants")

body, with_head, faces, skeleton, picture, weights, LINEN = shell.body, shell.with_head, shell.faces, shell.skeleton, shell.picture, shell.weights, shell.LINEN


@functools.lru_cache(maxsize=4)
def _kept(work: str, sex: str) -> dict:
    with np.load(pathlib.Path(work) / f"light_{sex}.npz") as kept:
        return {k: kept[k] for k in kept.files}


def lifted(points: np.ndarray) -> np.ndarray:
    return points + np.outer(LIFT + LEVEL * points[:, 1], (0, 0, 1))


@functools.lru_cache(maxsize=4)
def _round_the_head(work: str, sex: str):
    """What lays the diadem round the heads the game has: its band is the ring."""
    with np.load(pathlib.Path(work) / f"light_{sex}_{MIDDLE}.npz") as told:
        return on_heads.moves(lifted(told["band"].astype(float)), on_heads.head(on_heads.WHOSE[sex]), [on_heads.head(one) for one in (*on_heads.OTHERS[sex], *BROADER[sex])])


def pieces(work: pathlib.Path, sex: str, which: str) -> list:
    kept, out = _kept(str(work), sex), []
    with np.load(pathlib.Path(work) / f"light_{sex}_{which}.npz") as told, np.load(pathlib.Path(work) / f"light_{sex}_{MIDDLE}.npz") as first:
        points, middle = ({k: some[k] for k in some.files} for some in (told, first))
    for name in (str(n) for n in kept["names"]):
        slot, material = (str(v) for v in kept[f"{name}/slot"])
        corners, uv, _ = player_turned_faces.flipped(middle[name], kept[f"{name}/corners"], kept[f"{name}/uv"])
        its = points[name].astype(float)
        if slot == "Head":                                   # a point goes as one thing
            its = on_heads.fitted(lifted(its), *_round_the_head(str(work), sex), whole=name != "band")
        out.append({"name": name, "slot": slot, "kind": "hose" if name.startswith(CLOTHS) else "rim", "material": material, "bone": "head" if slot == "Head" else None, "held": None,
                    "corners": its, "faces": [tuple(face) for face in corners.tolist()], "picture": f"bake_{sex}_{slot}_{material.split('_')[1]}", "uv": None,
                    "round": None, "loop_uv": uv, "weights": kept[f"{name}/weights"], "sections": kept.get(f"{name}/sections")})
    return out


def at_last(pieces: list, new: dict, nets: dict) -> None:
    """Once the coat is laid over the skin for both sliders: every rib and vertebra again as far over the leather as it was made."""
    import types

    import player_bone_light as light

    chest = [n for n, piece in enumerate(pieces) if piece["slot"] == "Chest" and n in new]
    some = [types.SimpleNamespace(name=pieces[n]["name"], corners=np.asarray(nets[n]), sections=pieces[n]["sections"]) for n in chest]
    base = light.gaps_over_coat(some, {pieces[n]["name"]: new[n][MIDDLE] for n in chest})
    for which in (k for k in new[chest[0]] if k != MIDDLE):
        shapes = {pieces[n]["name"]: new[n][which] for n in chest}
        most = light.over_the_coat(some, shapes, base)
        for n in chest:
            new[n][which] = shapes[pieces[n]["name"]]
        print(f"##   {which}: ribs and vertebrae laid back over the coat by at most {most:.2f} cm", flush=True)
