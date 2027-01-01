"""The fourth set, mail and wool ("the tower guard"), as a LOOK for `player_gear_export.py` (what a look is: that file and `gear_look_iron.py`).
All of it is made before: the light nets on the five bodies of each sex with their places and weights (`player_mail_light.py`), the pictures
(`player_mail_bake.py`); here they are only handed on. `<work>` is the folder `game` in the mail's work folder.

WHAT EACH PIECE DOES WITH THE BODY'S SKIN IS IN `HIDES` AND `COVERS`: they are the figure's rows (`CataclysmPlayerFigure`, `WornRows`).

THE HELM FITS EVERY FACE: it was laid over the outermost of all faces' skulls (`player_mail_laid.headed`), for a helm has no morph target a face.
"""

from __future__ import annotations

import functools
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import player_clothes_body as pb  # noqa: E402
import player_turned_faces  # noqa: E402

NAME = "Mail"
MIDDLE, SEXES = "Middle", ("Man", "Woman")
#: The helm is seen from near in the character's own pictures, and its rings are 8 mm: it gets what the chest gets.
SIDES, SIDE = {"Chest": 2048, "Head": 2048}, 1024
PLAIN: dict = {}
#: What covered skin is drawn in where a gap can show it: under mail nearly black.
COVERS = {"Chest": ((0.030, 0.028, 0.025), 0.92)}
#: The places of the skin a piece covers whole (`player_skin_places.PLACES`); `Head`: the helm is closed, and of the head the game draws only neck and throat.
HIDES = {"Head": ("Head",), "Shoulders": (), "Chest": ("Trunk", "UpperArms"), "Hands": ("Wrists", "Hands"), "Belt": (), "Pants": ("Hips", "Thighs", "Knees"), "Boots": ("Shins", "Feet")}
#: THE FOREARMS ARE THE CHEST'S: its under-sleeve reaches the wrist. The gloves begin in the middle of the forearm; over another set's short sleeve it stays bare.
COVERED = {"Chest": ("Chest", "Forearms")}
#: How far under its mesh's surface the soft parent draws skin that is covered, cm (`generate_player_clothes.sunk`).
DEEPER = 0.8
AS_GIVEN = ("Head",)             # `player_mail_light` fits the helm over the drawn part of every face, which the exporter's one skin does not show
TOGETHER = 2.0                   # cm, see `player_both_sliders.together`
ITEMS = {"Head": "Head_Visage", "Shoulders": "Shoulders_Epaulets", "Chest": "Chest_Hauberk", "Hands": "Gloves_Vambraces", "Belt": "Belt_Girdle",
         "Pants": "Pants_Kilt", "Boots": "Boots_Sollerets"}
#: What neglect makes of each picture set at condition 0 (`tools/gear_wear.py`, `Beaten` and `Faded`; `player_mail_colour.LOOKS` says the same of each material).
RUSTED, GREYED, YELLOWED = {"Beaten": (0.27, 0.235, 0.205, 1.0)}, {"Beaten": (0.42, 0.42, 0.42, 1.0)}, {"Faded": (0.88, 0.72, 0.53, 0.75)}
NEGLECT = {("Chest", "Soft"): YELLOWED, ("Pants", "Soft"): YELLOWED, ("Shoulders", "Soft"): YELLOWED, ("Hands", "Soft"): GREYED, ("Belt", "Soft"): GREYED, ("Boots", "Soft"): GREYED,
           **{(slot, "Solid"): RUSTED for slot in ("Head", "Shoulders", "Chest", "Hands", "Belt", "Pants", "Boots")}}
#: THE RINGS FROM AFAR. The relief a smaller level of the Normal picture has lost is added to the roughness by the engine itself (a texture's `Composite Texture`),
#: with this power: mail at roughness 0.45 ends at 0.60 and keeps a soft sheen, and does not flicker.
COMPOSED = {(slot, "Gear_Solid"): 0.20 for slot in ("Head", "Chest", "Hands", "Pants")}
STIFF = ("lame", "splint", "shin1", "shin-", "instep", "mask")
#: What lies on a cloth or a plate and goes with it when that is laid over the skin for both sliders (`player_gear_export.covering`).
LAID_ON = ("bracer_strap", "shin_strap", "ankle", "buckle", "belt_tip", "band", "crown_rib", "hand_mail", "pad", "edge_")


def at_last(pieces: list, shapes: dict, faces: dict, room: float = 0.2, reach: float = 5.0) -> None:
    """THE BELT LIES OVER THE KILT'S PANELS at both ends of both sliders and where they stand together (on the heavy woman a panel, laid over her belly, hid the
    buckle): all of the belt at one place of its round goes out by the same, so that strap, plates and buckle stay one piece. `player_gear_export.covering` calls it."""
    from mathutils.bvhtree import BVHTree

    belt, under = ([n for n in shapes if pieces[n]["slot"] == slot] for slot in ("Belt", "Pants"))
    if not belt or not under:
        return
    start = np.cumsum([0] + [len(shapes[n]["Middle"]) for n in under])
    corners = np.vstack([faces[n] + first for n, first in zip(under, start, strict=False)]).tolist()
    own_start = np.cumsum([0] + [len(shapes[n]["Middle"]) for n in belt])
    own_corners = np.vstack([faces[n] + first for n, first in zip(belt, own_start, strict=False)]).tolist()
    said = []
    for ends in (("Weight_Low",), ("Weight_High",), ("Muscle_Low",), ("Muscle_High",), *((a, b) for a in ("Weight_Low", "Weight_High") for b in ("Muscle_Low", "Muscle_High"))):
        def there(n, ends=ends):
            return shapes[n]["Middle"] + sum(shapes[n][end] - shapes[n]["Middle"] for end in ends)
        tree, p = BVHTree.FromPolygons(np.vstack([there(n) for n in under]).tolist(), corners), np.vstack([there(n) for n in belt])
        from_middle = p[:, :2] - np.array((0.0, p[:, 1].mean()))
        out = np.column_stack([from_middle / np.linalg.norm(from_middle, axis=1, keepdims=True), np.zeros(len(p))])
        hits = [tree.ray_cast((q + reach * o).tolist(), (-o).tolist(), reach + room)[3] for q, o in zip(p, out, strict=True)]
        strap = BVHTree.FromPolygons(p.tolist(), own_corners)               # asked of its outer side alone
        outer = [(h := strap.ray_cast((q + reach * o).tolist(), (-o).tolist(), 2 * reach)[3]) is not None and h > reach - 0.15 for q, o in zip(p, out, strict=True)]
        lacks = np.array([0.0 if h is None or not on else max(0.0, reach + room - h) for h, on in zip(hits, outer, strict=True)])
        if lacks.max() <= 0:
            continue
        turn = np.arctan2(out[:, 0], out[:, 1])
        apart = np.abs((turn[:, None] - turn[None] + np.pi) % (2 * np.pi) - np.pi)
        step = (lacks[None] * np.exp(-np.maximum(apart - 0.06, 0) ** 2 / (2 * 0.16 ** 2))).max(1)          # the most that is asked near it, fading over a hand
        said.append(("+".join(ends), round(float(lacks.max()), 2)))
        for n, own in zip(belt, np.split(step[:, None] * out, np.cumsum([len(shapes[n]["Middle"]) for n in belt])[:-1]), strict=True):
            for end in ends:
                shapes[n][end] = shapes[n][end] + own / len(ends)
    print(f"##   the belt laid over the kilt, cm: {said}", flush=True)


def body(sex: str, which: str):
    """The body as the game has it today."""
    return pb.body_now(LINEN, sex, which)


def skeleton(sex: str) -> pathlib.Path:
    return pb.BODIES / sex / f"{sex}_L0.fbx"


def picture(work: pathlib.Path, sex: str, name: str) -> dict:
    return {kind: pathlib.Path(work) / f"{name}_{kind}.png" for kind in ("colour", "normal", "orm", "wear")}


@functools.lru_cache(maxsize=4)
def _kept(work: str, sex: str) -> dict:
    with np.load(pathlib.Path(work) / f"light_{sex}.npz") as kept:
        return {k: kept[k] for k in kept.files}


def pieces(work, sex: str, which: str) -> list:
    kept, out = _kept(str(work), sex), []
    points, middle = (np.load(pathlib.Path(work) / f"light_{sex}_{one}.npz") for one in (which, MIDDLE))
    for name in (str(n) for n in kept["names"]):
        slot, material = (str(v) for v in kept[f"{name}/slot"])
        corners, uv, _ = player_turned_faces.flipped(middle[name], kept[f"{name}/corners"], kept[f"{name}/uv"])
        if name.endswith("_wool"):           # the last one in a deep fold of a lining, which is seen from below alone, is left out: nothing is seen through, the mail lies over it
            stays = np.setdiff1d(np.arange(len(corners)), player_turned_faces.turned(middle[name], corners))
            corners, uv = corners[stays], uv[stays]
        out.append({"name": name, "slot": slot, "kind": "rim" if name.startswith(LAID_ON) else "plate" if name.startswith(STIFF) else "hose", "material": material, "bone": None, "held": None, "corners": points[name].astype(float),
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
