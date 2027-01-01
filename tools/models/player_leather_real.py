"""The worn leather outfit in colour: photographed leather, cloth and iron at their true size (`real_surfaces.py`), on the stage
every look of gear is judged on (`gear_stage.py`).

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/player_leather_real.py --
    B <bodies' folder> <work folder> <Sex>_<which> [tag=_s2] [views=front,back] [wide=900] [condition=0.6] [sun=40] [word=] [part=l,b,r,t] [upper=1: head to belt, and the view "game"]

Draws the FINE model, as `player_leather_laid.py` wrote it: this is what a bake copies into the game's pictures. `LOOKS` says which
material each kind of surface of each slot is, and under which tone. `condition` is the wear, 0 beaten to 1 pristine. `sun` is where
the stage's sun goes, seen from the camera (0 away from it, 90 to its right): the game's own is 150, towards the camera, which
leaves the side that is seen in shade; a look is judged with the sun on it.

Lengths are centimetres, front -Y, left +X. Pictures go into the work folder (`real_<name><tag>_<view><word>.png`), outside git.
"""

from __future__ import annotations

import math
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import blender_kit as kit  # noqa: E402
import gear_stage  # noqa: E402
import player_clothes_body as pb  # noqa: E402
import player_leather as pl  # noqa: E402
import real_surfaces as rs  # noqa: E402

TURNS = {"front": 0.0, "half": 35.0, "side": 90.0, "back": 180.0, "halfback": 215.0, "game": 0.0}
#: DARK LEATHER, LIGHTER STRAPS: what is seen from the game's camera is seen by large light and dark areas, so the pieces differ in
#: tone and in gloss, not in ornament. Tones are linear albedo; worn leather in Path of Exile 2 and Diablo IV lies between 0.02 and 0.06.
JACKET = rs.Look("Leather014", "leather", tone=(0.047, 0.027, 0.017), keep=0.3, depth=0.02, bare=(0.24, 0.15, 0.09))
#: The hood is stiff hide, the brown of the shoulder plates (the owner would not have the close grey one, 2026-12-31).
HOOD = rs.Look("Leather014", "leather", tone=(0.034, 0.020, 0.013), keep=0.3, depth=0.02, rough=(0.04, 1.0), bare=(0.22, 0.14, 0.08))
SOFT = rs.Look("fabric_leather_01", "leather", tone=(0.034, 0.023, 0.017), keep=0.2, depth=0.025, rough=(0.08, 1.0), bare=(0.20, 0.14, 0.09))
STRAP = rs.Look("brown_leather", "leather", tone=(0.053, 0.029, 0.014), keep=0.25, depth=0.02, rough=(-0.03, 1.0), bare=(0.27, 0.17, 0.10), size=0.4)
PLATE = rs.Look("brown_leather", "leather", tone=(0.030, 0.018, 0.012), keep=0.2, depth=0.02, rough=(0.08, 1.0), bare=(0.22, 0.14, 0.08), size=0.4)
#: The cloth of the trousers' seat and inner legs: A LITTLE DARKER THAN THE LEATHER BESIDE IT AND OF ITS HUE, so that the legs are one pair of trousers.
#: (Moss green read as green tights under chaps, from behind most of all: coordinator, 2026-12-31.)
CLOTH = rs.Look("Fabric030", "cloth", tone=(0.034, 0.027, 0.021), keep=0.1, depth=0.03, turn=False, bare=(0.11, 0.095, 0.08))
#: (slot or "" for every slot, kind of surface): the material it is. The first that fits counts.
LOOKS = {("", "jacket"): JACKET, ("", "trousers"): CLOTH,
         ("HEAD", "leather"): HOOD, ("HANDS", "leather"): SOFT, ("BOOTS", "leather"): SOFT,
         ("PANTS", "leather"): rs.Look("Leather014", "leather", tone=(0.036, 0.023, 0.016), keep=0.3, depth=0.02, bare=(0.22, 0.14, 0.09)),
         ("SHOULDERS", "strap"): PLATE, ("BELT", "leather"): STRAP, ("BOOTS", "strap"): SOFT, ("HANDS", "strap"): PLATE,
         ("PANTS", "strap"): rs.Look("brown_leather", "leather", tone=(0.040, 0.023, 0.012), keep=0.25, depth=0.02, rough=(0.03, 1.0), bare=(0.24, 0.155, 0.09), size=0.4),
         ("", "leather"): JACKET, ("", "strap"): STRAP, ("", "sole"): rs.Look("brown_leather", "leather", tone=(0.018, 0.012, 0.009), keep=0.2, depth=0.03, rough=(0.1, 1.0)),
         ("", "lace"): rs.Look("Leather037", "leather", tone=(0.060, 0.036, 0.020), keep=0.2, depth=0.01),
         ("", "cloth"): CLOTH, ("", "linen"): rs.Look("Fabric001", "cloth", tone=(0.33, 0.29, 0.22), keep=0.4, depth=0.03, turn=False, bare=(0.45, 0.42, 0.35)),
         ("", "steel"): rs.Look("Metal046B", "steel", depth=0.01)}
THREAD, SKIN = ((0.19, 0.14, 0.085), 0.9), ((0.42, 0.27, 0.20), 0.55)       # a thread is 1 mm: under what a photo of cloth can carry
TOUCH = {"strap": 0.55, "sole": 0.6, "lace": 0.3, "steel": 0.4}


def look_of(slot, kind):
    return LOOKS.get((slot, kind)) or LOOKS[("", kind)]


def turned(place, degrees):
    a = math.radians(degrees)
    x, y, z = place
    return (x * math.cos(a) - y * math.sin(a), x * math.sin(a) + y * math.cos(a), z)


def jacket_touch(p):
    """Where the jacket is rubbed: under the two belts."""
    return 0.8 * pl.window(p[:, 2], pl.BELT_AT - 7.0, pl.BELT_AT + 3.0, 2.0)


def trousers_touch(p, crotch):
    """Where trousers are rubbed: the knees in front, the seat, the inner thighs."""
    middle = p[:, 1].mean()
    knee = pl.window(p[:, 2], 44.0, 60.0, 3.0) * (p[:, 1] < middle)
    seat = pl.window(p[:, 2], crotch, crotch + 16.0, 3.0) * (p[:, 1] > middle)
    inner = pl.window(p[:, 2], crotch - 26.0, crotch + 2.0, 3.0) * (np.abs(p[:, 0]) < 8.0)
    return 0.6 * np.maximum(np.maximum(knee, seat), inner)


def fine_model(body, told, parts, state=0.6):
    """The fine model in the scene, in its photographed surfaces at the condition `state`: [(slot, kind, the thing)], the body first
    (slot ""). The jacket belongs to the chest and the trousers to the legs."""
    made, things = {}, []

    def dressed(thing, look, panels, touch):
        key = id(look)
        if key not in made:
            made[key] = rs.surface(f"{look.name} {len(made)}", look, state)
        thing.data.materials.append(made[key])
        rs.painted(thing, "panel", panels, on_faces=True)
        rs.painted(thing, "touch", touch)

    things.append(("", "skin", kit.new_mesh("skin", body.corners, body.faces)))
    things[-1][2].data.materials.append(kit.plain("skin", *SKIN))
    jacket, faces = parts["jacket"], parts["jacket_faces"]
    things.append(("CHEST", "jacket", kit.new_mesh("jacket", jacket, faces)))
    dressed(things[-1][2], look_of("", "jacket"), parts["jacket_panel"][faces[:, 0]], jacket_touch(jacket))
    trousers, faces = parts["trousers"], parts["trousers_faces"]
    crotch = float(told["trousers_zs"].min()) if "trousers_zs" in told else 84.0
    things.append(("PANTS", "trousers", kit.new_mesh("trousers", trousers, faces)))
    dressed(things[-1][2], look_of("", "trousers"), 20.0 + (trousers[faces[:, 0], 0] > 0), trousers_touch(trousers, crotch))
    thread, hole = kit.plain("thread", *THREAD), rs.nothing()
    for i in range(int(parts["count"])):
        slot, kind, points = str(parts[f"slot_{i}"]), str(parts[f"kind_{i}"]), parts[f"points_{i}"]
        faces = [tuple(int(v) for v in q if v >= 0) for q in parts[f"faces_{i}"]]
        thing = kit.new_mesh(f"part{i}", points, faces, smooth=kind != "thread")
        things.append((slot, kind, thing))
        if kind in ("strap", "steel", "sole", "lace"):
            thing.data.set_sharp_from_angle(angle=math.radians(38.0))       # a strap's and a plate's cut edge is an edge, not a roll
        if kind in ("thread", "hole"):
            thing.data.materials.append(thread if kind == "thread" else hole)       # a hole is an opening: near black, no material
        else:
            touch = np.full(len(points), TOUCH.get(kind, 0.5 if slot == "HANDS" else 0.1))
            if slot == "CHEST" and kind == "leather":
                touch = np.maximum(touch, jacket_touch(points))
            dressed(thing, look_of(slot, kind), np.full(len(faces), 29.0 if slot == "HEAD" else 30.0 + i), touch)       # a hood's seam strips are cut from the hood's own hide
    return things


def main(words):
    import bpy

    options = dict(w.split("=", 1) for w in words if "=" in w)
    bodies, work, name = (w for w in words if "=" not in w)
    bodies, work = pathlib.Path(bodies), pathlib.Path(work)
    tag, wide, word = options.get("tag", ""), int(options.get("wide", 900)), options.get("word", "")
    state, sun = float(options.get("condition", 0.6)), float(options.get("sun", 40.0))
    sex, which = name.split("_", 1)
    kit.fresh_scene()
    kit.use_graphics_card(int(options.get("samples", 96)))
    fine_model(pb.Body(bodies, sex, which), np.load(work / f"leather_{name}{tag}.npz"), np.load(work / f"laid_{name}{tag}.npz"), state)
    aim = gear_stage.light()
    for view in options.get("views", "front,back").split(","):
        turn = TURNS[view]
        for thing in [t for t in bpy.data.objects if t.type == "CAMERA"]:
            bpy.data.objects.remove(thing)
        aim(sun - turn)
        if "upper" in options:                      # head to belt; "game" looks down from the game's camera, 60 degrees over the ground
            lift = math.radians(60.0 if view == "game" else 0.0)
            kit.camera(turned((0, -640 * math.cos(lift), 142 + 640 * math.sin(lift)), turn), (0, 0, 142), 8.6)
            kit.picture(work / f"real_{name}{tag}_{view}_upper.png", (wide, wide), look=gear_stage.LOOK)
            continue
        kit.camera(turned((0, -640, 96), turn), (0, 0, 91), 10.0)
        part = tuple(float(v) for v in options["part"].split(",")) if "part" in options else None       # left, bottom, right, top of the picture, 0 to 1
        kit.picture(work / f"real_{name}{tag}_{view}{word}.png", (wide, int(wide * 1.9)), part=part, look=gear_stage.LOOK)
        print(f"## made {view}{word}", flush=True)


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--") + 1:])
