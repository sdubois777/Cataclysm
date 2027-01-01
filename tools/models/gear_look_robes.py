"""The third set, the embroidered robes, as a LOOK for `player_gear_export.py` (what a look is: that file and `gear_look_iron.py` of the
first set). All of it is made by `player_robes_bake.py` before: the light nets of the ten bodies, their places in one picture a slot and
material, the pictures, the weights; here they are only handed on. `<work>` is the folder that script wrote into.

WHAT EACH PIECE DOES WITH THE BODY'S SKIN IS IN `HIDES` AND `COVERS`: they are the figure's rows (`CataclysmPlayerFigure`, `WornRows`).

THE HANDWRAPS ARE TWO MESHES. Under the coat they end inside its cuffs; without the coat, over the linen shirt or bare arms, they reach to
below the elbow: `gear_look_robesbare.py`, a look of the one slot Hands, worn in place of this one's while the chest shows another piece.
"""

from __future__ import annotations

import functools
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import player_clothes_body as pb  # noqa: E402
import player_turned_faces  # noqa: E402
import player_worn_on_heads as on_heads  # noqa: E402

NAME = "Robes"
MIDDLE, SEXES = "Middle", ("Man", "Woman")
SIDES, SIDE = {"Chest": 2048}, 1024
PLAIN: dict = {}
#: What the covered skin is drawn in: the coat's own blue wool, a little darker, so that skin that comes through in a pose reads as the coat (it was the shirt's
#: linen, and stood as pale patches on a heavy man's chest in the game on 2026-12-31). The shirt seen in the collar's gap is a piece of its own, `undercollar`.
COVERS = {"Chest": ((0.030, 0.030, 0.048), 0.92)}
#: cm the covered skin is drawn deeper than it is, so that it does not come through the coat where an arm bends.
DEEPER = 0.8
#: The places of the skin a piece covers whole, on all ten bodies (`player_skin_places.PLACES`); the hands keep theirs, the wraps leave the fingers bare.
HIDES = {"Head": (), "Shoulders": (), "Chest": ("Trunk", "UpperArms", "Forearms"), "Hands": (), "Belt": (), "Pants": ("Hips", "Thighs", "Knees"), "Boots": ("Shins", "Feet")}
TOGETHER = 2.0                   # cm, see `player_both_sliders.together`
COVERED = {"Chest": ("Chest",)}
ITEMS = {"Head": "Head_Circlet", "Shoulders": "Shoulders_Amice", "Chest": "Chest_Vestment", "Hands": "Gloves_Handwraps", "Belt": "Belt_Sash",
         "Pants": "Pants_Trousers", "Boots": "Boots_Slippers"}
#: The slots whose cloth is asked for dark spots when its pictures are written (`player_mended_pictures`).
MENDED = ("Chest", "Pants")
#: What is worn round the head and is fitted to the game's heads here; a small thing on it goes as one.
RING, ON_RING = "circlet", ("setting", "stone")
#: A LITTLE ROOM AT THE THROAT, alike on all five bodies: {sex: (where, how far round it, how far it goes)} in cm. The men's undercollar lay 0.1 cm in the
#: skin there on the middle body, which `covering` leaves as it is; the women's lies before it on all 13 faces.
ROOM = {"Man": ((0.3, -5.1, 153.9), 3.5, (0.0, -0.25, 0.0))}
AT_THE_THROAT = ("undercollar", "collar")
#: The slot of the light nets' file each slot of the look is taken from.
TAKEN = {slot: slot for slot in ITEMS}
#: WHAT LIES ON A CLOTH AND GOES WITH IT when that is laid over the skin for both sliders (`player_gear_export.covering`): by how their names begin.
LAID_ON = ("cuff", "end", "knot", "clasp", "wrap_cross", "wrap_leather", "shaft_ankle", "shaft_cross", "setting", "stone", "long_wrap_cross", "long_wrap_leather")


def body(sex: str, which: str):
    """The body as the game has it today."""
    return pb.body_now(LINEN, sex, which)


def fitted_on(sex: str, which: str):
    """The skin the robes were made on: the men's older shoulder tops."""
    return pb.Body(LINEN, sex, which)


def skeleton(sex: str) -> pathlib.Path:
    return pb.BODIES / sex / f"{sex}_L0.fbx"


def picture(work: pathlib.Path, sex: str, name: str) -> dict:
    return {kind: pathlib.Path(work) / f"{name}_{kind}.png" for kind in ("colour", "normal", "orm", "wear")}


@functools.lru_cache(maxsize=4)
def _kept(work: str, sex: str) -> dict:
    with np.load(pathlib.Path(work) / f"light_{sex}.npz") as kept:
        return {k: kept[k] for k in kept.files}


@functools.lru_cache(maxsize=4)
def _round_the_head(work: str, sex: str):
    with np.load(pathlib.Path(work) / f"light_{sex}_{MIDDLE}.npz") as points:
        return on_heads.moves(points[RING].astype(float), on_heads.head(on_heads.WHOSE[sex]), [on_heads.head(one) for one in on_heads.OTHERS[sex]])


def with_room(points: np.ndarray, middle: np.ndarray, where, wide: float, way) -> np.ndarray:
    """`points` of one body moved by `way` at `where` and by less round it: by where each point lies on the MIDDLE body, so that all five move alike."""
    share = np.clip(1.0 - (np.linalg.norm(middle - where, axis=1) / wide) ** 2, 0.0, 1.0) ** 2
    return points + share[:, None] * way


def placed(work, sex: str, name: str, points: np.ndarray) -> np.ndarray:
    """A piece's points as the game gets them: the circlet and its stone on the heads the game has, room at the throat, all others as they are."""
    if name in AT_THE_THROAT and sex in ROOM:
        with np.load(pathlib.Path(work) / f"light_{sex}_{MIDDLE}.npz") as middle:
            return with_room(points, middle[name].astype(float), *ROOM[sex])
    if name != RING and name not in ON_RING:
        return points
    return on_heads.fitted(points, *_round_the_head(str(work), sex), whole=name in ON_RING)


def pieces_from(work, sex: str, which: str, taken: dict) -> list:
    """`taken`: {the look's slot: the slot of the light nets' file}."""
    kept, out = _kept(str(work), sex), []
    points, middle = (np.load(pathlib.Path(work) / f"light_{sex}_{one}.npz") for one in (which, MIDDLE))
    back = {value: key for key, value in taken.items()}
    for name in (str(n) for n in kept["names"]):
        slot, material = (str(v) for v in kept[f"{name}/slot"])
        if slot not in back:
            continue
        corners, uv, _ = player_turned_faces.flipped(middle[name], kept[f"{name}/corners"], kept[f"{name}/uv"])
        out.append({"name": name, "slot": back[slot], "kind": "rim" if name.startswith(LAID_ON) else "hose", "material": material, "bone": None, "held": None, "corners": placed(work, sex, name, points[name].astype(float)),
                    "faces": [tuple(face) for face in corners.tolist()], "picture": f"bake_{sex}_{slot}_{material.split('_')[1]}", "uv": None, "round": None,
                    "loop_uv": uv, "weights": kept[f"{name}/weights"]})
    return out


def pieces(work: pathlib.Path, sex: str, which: str) -> list:
    return pieces_from(work, sex, which, TAKEN)


def weights(sex: str, some: list):
    """The bones' names; every piece brings its own weights."""
    if some:
        raise ValueError(f"{[piece['name'] for piece in some]} have no weights of their own")
    return pb.Body(LINEN, sex, MIDDLE).bones, []


#: The folder with the player's bodies as `player_clothes_body` reads them.
LINEN = pathlib.Path("C:/pc1_shots/work/linen")
