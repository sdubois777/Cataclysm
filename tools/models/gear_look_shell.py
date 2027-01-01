"""The fifth set, shell and thorns, as a LOOK for `player_gear_export.py` (what a look is: that file and `gear_look_iron.py` of the first set). All of it is
made by `player_shell_bake.py` before: the light nets of the ten bodies, their places in one picture a slot and material, the pictures, the weights; here they are
only handed on. `<work>` is the folder that script wrote into.

WHAT EACH PIECE DOES WITH THE BODY'S SKIN IS IN `HIDES` AND `COVERED`: they are the figure's rows (`CataclysmPlayerFigure`, `WornRows`).
THE ARMHOLE IS THE ONE PLACE WHERE ONE CAN LOOK BETWEEN TWO PIECES OF CLOTH, jerkin and sleeve: the skin of chest and upper arms is drawn there in the sleeve's own
dark linen, never as skin, and never left out.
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

NAME = "Shell"
MIDDLE, SEXES = "Middle", ("Man", "Woman")
SIDES, SIDE = {"Chest": 2048}, 1024
PLAIN: dict = {}
#: What covered skin is drawn in: the sleeve's linen, a little darker; the gloves are of the same.
COVERS = {"Chest": ((0.030, 0.026, 0.021), 0.92), "Hands": ((0.026, 0.022, 0.018), 0.92), "Pants": ((0.011, 0.007, 0.005), 0.85), "Boots": ((0.011, 0.007, 0.005), 0.85)}
#: cm the covered skin is drawn deeper than it is, so that it does not come through where an arm bends.
DEEPER = 0.8
#: The places of the skin a piece covers whole, on all ten bodies (`player_skin_places.PLACES`): they are not drawn.
HIDES = {"Head": (), "Shoulders": (), "Chest": ("Trunk", "Forearms"), "Hands": ("Wrists",), "Belt": (), "Pants": ("Hips", "Thighs", "Knees"), "Boots": ("Feet",)}
#: The places that are drawn in the piece's own plain colour.
COVERED = {"Chest": ("Chest", "UpperArms"), "Hands": ("Hands",), "Pants": ("Shins",), "Boots": ("Shins",)}
ITEMS = {"Head": "Head_Casque", "Shoulders": "Shoulders_Spaulders", "Chest": "Chest_Carapace", "Hands": "Gloves_Cerements", "Belt": "Belt_Baldric",
         "Pants": "Pants_Faulds", "Boots": "Boots_Treads"}
#: The slots whose cloth is asked for dark spots when its pictures are written (`player_mended_pictures`).
MENDED = ("Chest", "Hands")
#: How the names of the stiff shells begin: each is moved as one piece; what is no shell and no cloth rides on what it stands on.
SHELLS = ("wing", "breast", "band", "armband", "shoulder", "forearm", "hip", "knee", "shin_", "toe", "shield", "nape")
#: What stands on a shell goes wherever that shell is moved for both sliders: {how the name of the one begins: the other's name up to its side}.
GOES_WITH = {"shoulder0_spike": "shoulder0", "shoulder1_spike": "shoulder1"}
#: Cloth that gives way under what covers it, where both sliders stand at an end; and the shells that are not pushed off
#: cloth: the neck cloth lies OVER the shoulders' edge, and the cloth under the wings gives way.
PRESSED = {"jerkin": ("wing", "breast", "band"), "sleeve1": ("shoulder", "armband"), "sleeve-1": ("shoulder", "armband"), "trousers": ("wing", "hip", "plate"), "neckcloth": ("wing", "breast")}
STAYS = ("shoulder0", "wing")
#: A triangle whose points look another way than it does gets corners of its own (`player_gear_export.joined`).
OWN_CORNERS = True
#: Cloth that is asked for nothing and moved by nothing: it lies on the skin, point for point (`player_shell_light.shirt_of`).
UNDER = ("shirt",)
CLOTHS = ("jerkin", "neckcloth", "sleeve", "shirt", "lining", "glove", "thumb", "index", "middle", "ring", "pinky", "wrap", "trousers", "shoe", "shaft", "belt")


def body(sex: str, which: str):
    """The body as the game has it today, with the head nearly every face has: the set was fitted on both from the beginning."""
    found = pb.body_now(LINEN, sex, which)
    found.corners = with_head(found, on_heads.WHOSE[sex])
    return found


@functools.lru_cache(maxsize=2)
def _same_places(sex: str) -> tuple:
    """(the points of the middle body that are its head above the neck, which point of the head's file each is): they lie at the same place."""
    middle, own = pb.body_now(LINEN, sex, MIDDLE), on_heads.head(f"{sex}A")
    mine = np.arange(middle.of_body, len(middle.corners))
    mine = mine[middle.corners[mine, 2] > middle.at["neck_01"][2] + 4.0]
    order = np.argsort(own[:, 2])
    at = np.searchsorted(own[order, 2], middle.corners[mine, 2])
    near = order[np.clip(at[:, None] + np.arange(-24, 24), 0, len(own) - 1)]
    far = np.linalg.norm(own[near] - middle.corners[mine, None], axis=2)
    if far.min(1).max() > 0.02:
        raise ValueError(f"{sex}'s head and its file do not match: {far.min(1).max():.3f} cm apart")
    share = np.clip((middle.corners[mine, 2] - middle.at["neck_01"][2] - 4.0) / 3.0, 0, 1)[:, None]
    return mine, near[np.arange(len(mine)), far.argmin(1)], share


def with_head(body, face: str) -> np.ndarray:
    """The body's points with the head of `face` in place of its own; shoulder tops and neck stay the body's, and what the sliders do to the head stays too."""
    mine, found, share = _same_places(body.sex)
    own, new, corners = on_heads.head(f"{body.sex}A"), on_heads.head(face), body.corners.copy()
    corners[mine] += (new[found] - own[found]) * share
    return corners


#: The faces whose ears or chin stand otherwise than the one the set was fitted on, or whose ends do: their skin is asked as well.
ASKED_TOO = {"Man": "ABC", "Woman": "ABCFIKM"}


@functools.lru_cache(maxsize=4)
def faces(sex: str) -> list:
    """[{body: the skin with the head of one of `ASKED_TOO`, its own ends included}]"""
    bodies, its = {which: pb.body_now(LINEN, sex, which) for which in (MIDDLE, *pb.ENDS)}, []
    middle, own = bodies[MIDDLE], on_heads.head(f"{sex}A")
    mine = middle.corners[middle.of_body:]
    order = np.argsort(own[:, 2])
    near = order[np.clip(np.searchsorted(own[order, 2], mine[:, 2])[:, None] + np.arange(-40, 40), 0, len(own) - 1)]
    at = near[np.arange(len(mine)), np.linalg.norm(own[near] - mine[:, None], axis=2).argmin(1)]
    for letter in ASKED_TOO[sex]:
        head = on_heads.ends(f"{sex}{letter}")
        its.append({which: np.vstack([body.corners[:middle.of_body], head[which][at]]) for which, body in bodies.items()})
    return its


def skeleton(sex: str) -> pathlib.Path:
    return pb.BODIES / sex / f"{sex}_L0.fbx"


def picture(work: pathlib.Path, sex: str, name: str) -> dict:
    return {kind: pathlib.Path(work) / f"{name}_{kind}.png" for kind in ("colour", "normal", "orm", "wear")}


@functools.lru_cache(maxsize=4)
def _kept(work: str, sex: str) -> dict:
    with np.load(pathlib.Path(work) / f"light_{sex}.npz") as kept:
        return {k: kept[k] for k in kept.files}


def pieces(work: pathlib.Path, sex: str, which: str) -> list:
    kept, out = _kept(str(work), sex), []
    with np.load(pathlib.Path(work) / f"light_{sex}_{which}.npz") as told, np.load(pathlib.Path(work) / f"light_{sex}_{MIDDLE}.npz") as first:
        points, middle = ({k: some[k] for k in some.files} for some in (told, first))
    for name in (str(n) for n in kept["names"]):
        slot, material = (str(v) for v in kept[f"{name}/slot"])
        corners, uv, _ = player_turned_faces.flipped(middle[name], kept[f"{name}/corners"], kept[f"{name}/uv"])
        kind = "rim" if "spike" in name else "hose" if name.startswith(CLOTHS) or slot == "Head" else "plate" if name.startswith(SHELLS) else "rim"
        out.append({"name": name, "slot": slot, "kind": kind, "material": material, "bone": "head" if slot == "Head" else None, "held": None, "corners": points[name].astype(float),
                    "faces": [tuple(face) for face in corners.tolist()], "picture": f"bake_{sex}_{slot}_{material.split('_')[1]}", "uv": None, "round": None,
                    "loop_uv": uv, "weights": kept[f"{name}/weights"]})
    return out


def weights(sex: str, some: list):
    """The bones' names; every piece brings its own weights."""
    if some:
        raise ValueError(f"{[piece['name'] for piece in some]} have no weights of their own")
    return pb.Body(LINEN, sex, MIDDLE).bones, []


#: The folder with the player's bodies as `player_clothes_body` reads them.
LINEN = pathlib.Path("C:/pc1_shots/work/linen")
