"""The robes in plain grey on a body: whole figure from the front, the side, the back, and from the game's camera.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/player_robes_look.py --
    B <bodies' folder> <work folder> <Sex>_<which> [tag=_a] [views=front,side,back,game] [wide=700]

Writes <work folder>/look_<name><tag>_<view>.png. The lamps turn with the camera, so a fold reads the same from every side. `game` looks
down by 60 degrees and is drawn so that the person is 135 dots high at a third of the picture's size. The body is a grey figure;
neither it nor a picture of it goes into git.
"""

from __future__ import annotations

import math
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import player_clothes_body as pb  # noqa: E402
import player_robes_laid as laid  # noqa: E402
import player_robes_worn as worn  # noqa: E402

TURNS = {"front": 0.0, "half": 32.0, "side": 90.0, "back": 180.0, "halfback": 212.0, "game": 25.0, "gameback": 205.0, "upper": 20.0, "upperback": 200.0, "feet": 30.0}
NEAR = {"upper": (142.0, 7.6), "upperback": (142.0, 7.6), "feet": (22.0, 5.0)}       # heights looked at, and how wide
#: what a piece looks like in grey: (brightness, roughness, thickness in cm, weave's size)
KIND = {"trousers": (0.045, 0.95, 0.20, 0.10), "coat": (0.066, 0.92, 0.32, 0.12), "border": (0.15, 0.85, 0.0, 0.16),
        "linen": (0.15, 0.93, 0.0, 0.09), "strip": (0.15, 0.93, 0.28, 0.09), "leather": (0.035, 0.66, 0.0, 0.30), "gold": (0.24, 0.45, 0.0, 0.5), "stone": (0.02, 0.12, 0.0, 5.0)}
GOLD = (0.23, 0.55)                             # the thread: brightness and roughness
SKIN = (0.33, 0.33, 0.33)


def turned(place, degrees):
    a = math.radians(degrees)
    x, y, z = place
    return (x * math.cos(a) - y * math.sin(a), x * math.sin(a) + y * math.cos(a), z)


def wool(name, bright, rough, weave):
    """Fulled wool: dull, a little fuzz where it is seen aslant, a weave of `weave` cm and soft unevenness."""
    n = kit.Nodes(name)
    uneven = n.noise(5.0, 4)
    cloth = rough > 0.8
    ground = n.mix((bright * 0.92,) * 3, (bright * 1.08,) * 3, n.fit(uneven, 0.3, 0.7))
    gold = n.layer("gold")
    n.set(Base_Color=n.mix(ground, (GOLD[0],) * 3, gold), Roughness=n.math("ADD", rough, n.math("MULTIPLY", gold, GOLD[1] - rough)), Specular_IOR_Level=0.2 if cloth else 0.5, Sheen_Weight=0.35 if cloth else 0.0, Sheen_Roughness=0.55)
    bump = n.tree.nodes.new("ShaderNodeBump")
    n.put(bump.inputs["Strength"], 0.35)
    n.put(bump.inputs["Distance"], 0.05)
    n.put(bump.inputs["Height"], n.noise(weave, 2))
    n.put(n.skin.inputs["Normal"], bump.outputs[0])
    return n.material


def main(words):
    import bpy

    options = dict(w.split("=", 1) for w in words if "=" in w)
    bodies, work, name = (w for w in words if "=" not in w)
    bodies, work = pathlib.Path(bodies), pathlib.Path(work)
    tag, wide = options.get("tag", ""), int(options.get("wide", 700))
    sex, which = name.split("_", 1)
    kit.fresh_scene()
    kit.use_graphics_card(int(options.get("samples", 64)))
    body = pb.Body(bodies, sex, which)
    told = np.load(work / f"robe_{name}{tag}.npz")
    faces = body.faces
    if options.get("worn") == "all" or "feet" in options.get("worn", ""):       # skin that a piece covers is not drawn, in the game neither
        faces = faces[~(body.corners[faces][:, :, 2] < 30).all(1)]
    pieces = {piece: (told[piece], told[f"{piece}_faces"], piece) for piece in (options["pieces"].split(",") if "pieces" in options else KIND) if piece in told}
    if "coat" in pieces and "bare" not in options:
        told = {k: told[k] for k in told.files}
        pieces |= laid.dressing(told, body, int(told["fine"]), "worn" in options)
        if "worn" in options:                   # worn=all, or some of amice, star, sash, hands, feet, head
            pieces |= worn.pieces(told, body, int(told["fine"]), () if options["worn"] == "all" else options["worn"].split(","))
    corners = body.corners
    if "pose" in options:                       # pose=run_1 and the like: the body and all it wears, turned as the game's bones turn it
        import player_clothes_worn as pw

        c = body.corners                        # skin wholly under cloth is not drawn, as in the game
        coat = np.asarray(told["coat"])
        under = (np.linalg.norm(worn.KD(coat, coat, 1)(c) - c, axis=1) < 2.2) & (c[:, 2] < 149) | body.trunk & (c[:, 2] < 125)
        faces = faces[~under[faces].all(1)]
        q, own, kind = pieces["trousers"]
        pieces["trousers"] = (q, own[~(np.asarray(q)[own][:, :, 2] > 97).all(1)], kind)        # the band under the coat
        frames = pw.frames_of(body, options["pose"].replace("_", " "))
        weights = worn.held_by(body, told if isinstance(told, dict) else {k: told[k] for k in told.files}, {k: v for k, v in pieces.items() if k not in ("coat", "trousers")})
        pieces = {k: (pw.posed(np.asarray(v[0]), pw.fewest(weights[k]), frames), *v[1:]) for k, v in pieces.items()}
        corners = pw.posed(corners, body.weights, frames)
        low = corners[:, 2].min()
        corners = corners - (0, 0, low)
        pieces = {k: (v[0] - (0, 0, low), *v[1:]) for k, v in pieces.items()}
        tag += "_" + options["pose"]
    kit.new_mesh("skin", corners, faces).data.materials.append(kit.plain("skin", SKIN, 0.65))
    looks = {kind: wool(kind, bright, rough, weave) for kind, (bright, rough, _, weave) in KIND.items()}
    for piece, (points, faces, kind, *gold) in pieces.items():
        thing = kit.new_mesh(piece, points, faces)
        if gold and gold[0] is not None:
            kit.paint(thing, "gold", gold[0] if gold[0].ndim == 1 else gold[0][:, 0])
        thing.data.materials.append(looks[kind])
        thick = KIND[kind][2] if piece in KIND or kind == "strip" else 0.0
        if not thick:
            continue
        solid = thing.modifiers.new("thick", "SOLIDIFY")
        solid.thickness, solid.offset, solid.use_even_offset = thick, 1.0, False
        more = thing.modifiers.new("round", "SUBSURF")
        more.levels = more.render_levels = 1
    floor = kit.new_mesh("floor", [(-3000, -3000, 0), (3000, -3000, 0), (3000, 3000, 0), (-3000, 3000, 0)], [(0, 1, 2, 3)], False)
    floor.data.materials.append(kit.plain("floor", (0.05, 0.05, 0.05), 0.9))
    kit.background((0.5, 0.5, 0.5), 0.22)
    for view in options.get("views", "front,side,back,game").split(","):
        turn = TURNS[view]
        for thing in [t for t in bpy.data.objects if t.type in ("LIGHT", "CAMERA")]:
            bpy.data.objects.remove(thing)
        kit.lamp(turned((-260, -230, 280), turn), (0, 0, 95), 110, 420, (1.0, 0.97, 0.93))     # the key: from the upper left, raking
        kit.lamp(turned((300, -120, 120), turn), (0, 0, 80), 220, 60, (0.9, 0.93, 1.0))        # the fill, low from the right
        kit.lamp(turned((120, 320, 260), turn), (0, 0, 110), 160, 170)                         # the rim behind
        if view.startswith("game"):
            far, down = 800.0, math.radians(60)
            kit.camera(turned((0, -far * math.cos(down), 90 + far * math.sin(down)), turn), (0, 0, 90), 15.4)
            kit.picture(work / f"look_{name}{tag}_{view}.png", (600, 600))
        elif view in NEAR:
            high, broad = NEAR[view]
            kit.camera(turned((0, -640, high + (12 if view != "feet" else 160)), turn), (0, 0, high), broad)
            kit.picture(work / f"look_{name}{tag}_{view}.png", (1100, 1000))
        else:
            kit.camera(turned((0, -640, 96), turn), (0, 0, 91), 10.0)
            kit.picture(work / f"look_{name}{tag}_{view}.png", (wide, int(wide * 1.9)))


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--") + 1:])
