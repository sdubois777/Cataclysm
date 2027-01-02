"""The first set, dark iron and old gold, as a LOOK: what `player_gear_export.py` asks of a look to write it for the engine.

A LOOK IS A MODULE `gear_look_<name>.py` beside this one with these names, and nothing else of a look is known to the export
or to the import (`tools/generate_player_gear.py`): a second look is a second module and no new code.

    NAME                          as the engine's files have it: `SKM_<NAME>_<Slot>_<Sex>`
    SIDES, SIDE                   the side of a slot's picture set in points, and of every slot not named
    PLAIN                         kind -> (colour, roughness, metal, how strongly clouds darken and lighten it, the clouds' grain):
                                  what a piece without a picture is painted with
    COVERS                        slot -> (colour, roughness): the cloth or leather a slot draws the body's skin in where its
                                  row says COVERED (`CataclysmPlayerFigure::FWornMesh`); a slot not named covers nothing
    HIDES                         the places of the body's skin the game does not draw under the whole set (`player_skin_places.PLACES`; `Head`:
                                  of the head only the neck is drawn); a look without it is laid over the whole skin
    body(sex, which)              the skin under the pieces on one of the five bodies (`player_clothes_body.Body`)
    skeleton(sex)                 the body's own file, whose bones the pieces are bound to
    pieces(work, sex, which)      the pieces on one of the sliders' five bodies, each a dict:
        name, slot (Head, Shoulders, Chest, Hands, Belt, Pants, Boots), kind, material (`Gear_Solid` or `Gear_Soft`),
        corners [n, 3] cm, faces, bone and held (as `player_armour.Set.put` has them),
        picture and uv [n, 2] with round (a ring's closing), or picture and loop_uv [faces, corners of a face, 2],
        on (a relief: the number of the piece it stands on; its corners are given for the middle body alone),
        weights [n, bones] where the piece brings its own.
      THE SAME PIECES WITH THE SAME POINTS IN THE SAME ORDER ON ALL FIVE.
    picture(work, sex, name)      a picture's files: colour, and surface (red metal, green roughness) with height and its
                                  low and high in millimetres, or normal (green up) with orm; `mean`: the colour it is dyed to
    weights(sex, pieces)          (the bones' names, each piece's weights [n, bones]) for pieces that bring none

THE IRON SET (`player_armour.whole`, the hand-over page `armour_handover_3.md`): breast and back read the pictures of
`cuirass_ornament.py`, the waist's lames theirs, and the beast on the breast, on the left shoulder and on both hands is real
geometry beside the pictures (`<picture>.npz`). All of that was painted for the two middle bodies. SINCE 2027-01-01 those pictures are
only what the smith cut; what the game shows is baked of photographed steel, mail, leather and wool with them in it (`player_iron_real.py`). THE GREAVES BRING THE
LINEN TROUSERS' OWN NET, pressed under the leg plates (`player_armour_low.under_plates`) and dyed dark, and the linen's own
are not worn with them.
"""

from __future__ import annotations

import functools
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))

import player_armour as pa  # noqa: E402
import player_armour_low as low  # noqa: E402
import player_clothes_body as pb  # noqa: E402
import player_clothes_paint as paint  # noqa: E402
import player_cuirass_sheet as cuirass_sheet  # noqa: E402
import player_set_bodies as bodies  # noqa: E402
from cuirass_ornament import CREST  # noqa: E402

NAME = "Iron"
MIDDLE = "Middle"
SLOTS = {"HEAD": "Head", "SHOULDERS": "Shoulders", "CHEST": "Chest", "HANDS": "Hands", "CINCH": "Belt", "GREAVES": "Pants", "SABATONS": "Boots"}
#: The item base whose picture shows each slot (`player_iron_items.py`).
ITEMS = {"Head": "Head_Helm", "Shoulders": "Shoulders_Pauldrons", "Chest": "Chest_Cuirass", "Hands": "Gloves_Gauntlets", "Belt": "Belt_Cinch", "Pants": "Pants_Greaves",
         "Boots": "Boots_Sabatons"}
SIDES, SIDE = {"Chest": 2048}, 1024
EVEN = True          # its pictures have as many points a centimetre both ways (`player_iron_real.places`)
#: As the accepted sheet draws what has no picture (`player_cuirass_sheet.LOOKS`, `dress`); the lining behind the helm's slit is black.
PLAIN = {kind: (*cuirass_sheet.LOOKS[kind], 0.9 if kind in ("cloth", "hose", "mail") else 0.35) for kind in ("plate", "rim", "rivet", "strap", "cloth", "mail", "hose")}
PLAIN.update(gilt=(cuirass_sheet.GOLD, 0.52, 1.0, 0.22, 0.6), shadow=((0.002, 0.002, 0.002), 1.0, 0.0, 0.0, 0.35))
#: The chest draws the skin under its mail in a cloth as dark as the mail's shade (not the sleeves' red: it shows between rings
#: and at the armpits), the gauntlets draw the hands in the gloves' leather.
COVERS = {"Chest": (tuple(0.5 * value for value in cuirass_sheet.LOOKS["mail"][0]), 0.92), "Hands": ((0.026, 0.0165, 0.0105), 0.62)}
#: A cover of a real material: its name under the materials' folder and how often it comes again over the body's own picture places. The gloves' palms are leather.
COVER_OF = {"Hands": ("brown_leather", 8)}
#: What the two parents are told of this set (`tools/gear_wear.py`).
BARE = {(slot, "Solid"): (0.25, 0.238, 0.222, 0.0) for slot in SLOTS.values()} | {(slot, "Soft"): (0.125, 0.070, 0.048, 0.04) for slot in SLOTS.values()}
NEGLECT = {(slot, "Solid"): {"Beaten": (0.66, 0.585, 0.52, 1.0), "Under": (0.075, 0.068, 0.060, 1.0), "Polished": (0.115, 0.109, 0.101, 0.68)} for slot in SLOTS.values()}
NEGLECT |= {(slot, "Soft"): {"Beaten": (0.72, 0.66, 0.60, 1.0)} for slot in SLOTS.values()}
#: The skin the game does not draw under the whole set (`CataclysmPlayerFigure::WornRows`, each row's `Hides`; the helm hides the head but its neck).
HIDES = ("Head", "Trunk", "Wrists", "Hips", "Thighs", "Knees", "Shins", "Feet")
RELIEF = (-3.0, 21.0)       # what a height picture's black and white are, mm (`player_cuirass_sheet.dress`)
TROUSERS = "linen trousers"


def skeleton(sex: str) -> pathlib.Path:
    return pb.BODIES / sex / f"{sex}_L0.fbx"


def body(sex: str, which: str):
    """The skin the pieces are laid over where both sliders stand (`player_gear_export.covering`)."""
    return pb.body_now(bodies.LINEN, sex, which)


#: What gives way where two layers cross, and how the names begin of what lies over it: the skirt and the trousers lie on skin that is never drawn,
#: and the mail goes under the collar, for a collar pushed off the mail stood 2 cm off the neck, a second collar. In this order.
PRESSED = {"skirt": ("fauld lame", "breastplate", "backplate"), "linen trousers": ("skirt", "fauld lame", "breastplate", "backplate", "cuisse", "knee", "sabaton"),
           "mail mantle": ("collar plate",)}


def fitted_on(sex: str, which: str):
    """The skin the pieces were made on, where that is not `body`: the men's older shoulder tops. A look made on `body` has no such function."""
    return pb.Body(bodies.LINEN, sex, which)


def picture(work: pathlib.Path, sex: str, name: str) -> dict:
    if name.startswith("bake_"):
        return {kind: pathlib.Path(work) / "game" / f"{name}_{kind}.png" for kind in ("colour", "normal", "orm", "wear")}
    if name == TROUSERS:
        return {**{kind: bodies.LINEN / f"soft_{sex}_{kind}.png" for kind in ("colour", "normal", "orm")}, "mean": cuirass_sheet.LOOKS["hose"][0]}
    folder = work / f"{sex}_{MIDDLE}"
    told = {kind: folder / f"{name}_{kind}.png" for kind in ("colour", "surface", "height")}
    kept = folder / f"{name}.npz"
    span = np.load(kept) if kept.exists() else {}
    return {**told, "low": float(span["low"]) if "low" in span else RELIEF[0], "high": float(span["high"]) if "high" in span else RELIEF[1]}


def pieces(work: pathlib.Path, sex: str, which: str) -> list:
    """The set as the game gets it: the pieces of `as_made`, every triangle at its own place in the one picture of its slot and material that was baked of
    photographed materials (`player_iron_real.py`: `places` lays them out, `bake` bakes them)."""
    import player_iron_real as real

    out = []
    with np.load(pathlib.Path(work) / "game" / f"atlas_{sex}.npz") as atlas:
        made = as_made(pathlib.Path(work), sex, which)
        if [str(name) for name in atlas["names"]] != [piece["name"] for piece in made]:
            raise ValueError(f"atlas_{sex}.npz was laid out for other pieces: run player_iron_real.py places and bake again")
        for n, piece in enumerate(made):
            corners = real.told(piece if piece["corners"] is not None else dict(piece, corners=_relief_of(work, sex, n)))[0]
            if len(corners) != len(atlas[str(n)]):
                raise ValueError(f"{piece['name']}: {len(corners)} triangles, and {len(atlas[str(n)])} in atlas_{sex}.npz")
            out.append(dict(piece, faces=[tuple(int(i) for i in face) for face in corners], uv=None, round=None, loop_uv=atlas[str(n)].astype(float),
                            picture=f"bake_{sex}_{piece['slot']}_{piece['material'].split('_')[1]}"))
    return out


@functools.lru_cache(maxsize=2)
def _middle(work: str, sex: str) -> list:
    return as_made(pathlib.Path(work), sex, MIDDLE)


def _relief_of(work, sex: str, n: int):
    return _middle(str(work), sex)[n]["corners"]


def as_made(work: pathlib.Path, sex: str, which: str) -> list:
    """The pieces as `player_armour.whole` makes them, each with its place in the smith's own picture, and the trousers."""
    folder = work / f"{sex}_{MIDDLE}"
    m = bodies.read_places(work / f"{sex}_{which}")
    made, out = pa.whole(m).pieces, []
    breast, back = np.load(folder / f"breast_{CREST}.npz"), np.load(folder / "back.npz")
    for piece in made:
        piece = dict(piece, slot=SLOTS[piece["slot"]])
        if piece["name"] == "breastplate":
            piece.update(picture=f"breast_{CREST}", uv=breast["uv"].reshape(-1, 2))
        elif piece["name"] == "backplate":
            piece.update(picture="back", uv=back["uv"].reshape(-1, 2))
        elif piece["kind"] == "plate" and piece["name"].startswith("fauld lame "):      # a ring: 3 points up, the rest round
            count = len(piece["corners"]) // 3
            piece.update(picture=f"lame_{piece['name'][-1]}", uv=np.array([(i / count, j / 2) for i in range(count) for j in range(3)]), round=np.ones(3 * count))
        out.append(piece)
        kept = folder / f"{piece['picture']}.npz" if piece["picture"] else None
        if kept is not None and kept.exists() and "crest" in (relief := np.load(kept)).files:
            # WHAT STANDS HIGH OUT OF A PLATE IS REAL GEOMETRY beside its picture; a piece laid over to the right bears it mirrored
            right = "right" in piece["name"]
            out.append({"name": f"{piece['name']} relief", "slot": piece["slot"], "kind": "plate", "material": piece["material"], "bone": piece["bone"], "held": None,
                        "corners": relief["crest"] * ((-1.0, 1.0, 1.0) if right else (1.0, 1.0, 1.0)) if which == MIDDLE else None,
                        "faces": [tuple(int(i) for i in (face[::-1] if right else face)) for face in relief["faces"]],
                        "picture": piece["picture"], "uv": relief["crest_uv"], "round": None, "on": len(out) - 1})
    # THE GREAVES' OWN TROUSERS: the linen's net of this body, pressed under the leg plates; its places in the linen's picture
    game, middle = np.load(bodies.LINEN / f"game_{sex}_{which}.npz"), np.load(bodies.LINEN / f"game_{sex}_{MIDDLE}.npz")
    out.append({"name": TROUSERS, "slot": SLOTS["GREAVES"], "kind": "hose", "material": pa.SOFT, "bone": None, "held": None,
                "corners": low.under_plates(m, game["trousers"], made)[0], "faces": [tuple(int(i) for i in face) for face in middle["trousers_faces"]],
                "picture": TROUSERS, "uv": None, "round": None,
                "loop_uv": paint.in_picture(np.load(bodies.LINEN / f"places_{sex}.npz"), middle["trousers_flat"]),
                "weights": np.load(bodies.LINEN / f"held_{sex}.npz")["trousers"][middle["trousers_source"]]})
    return out


def weights(sex: str, some: list):
    """(the bones, each piece's weights): a plate on its one bone, mail and cloth by the skin under them (inside Blender)."""
    import player_armour_worn as worn

    body = pb.Body(bodies.LINEN, sex, MIDDLE)
    return body.bones, worn.weights_of(body.bones, some, skin=(body.corners, body.weights))
