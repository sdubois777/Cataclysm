"""The embroidered robes in colour: photographed wool, linen and leather at their true size (`real_surfaces.py`), gold as single threads,
on the stage every look of gear is judged on (`gear_stage.py`).

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/player_robes_real.py --
    B <bodies' folder> <work folder> <Sex>_<which> [tag=_m] [views=front,back,...] [wide=900] [condition=0.6] [sun=40] [word=] [pose=run_1]

THE GOLD IS THREAD. `player_robes_worn` says at each point of the embroidery how much of it is gold and WHICH THREAD it is (a number that
grows by one from each thread to the next), so the material draws every thread by itself, twelve to a centimetre and a half: round, each a
little lighter or darker, some broken, with the wool showing in the gap. How many are broken goes with the condition.

Views: `front`, `side`, `back`, `half` show the whole figure; `chest`, `waist`, `hem`, `mantle` are near; `gamesun` and `gameshade` are the game's own
camera, sixty degrees down, the person 135 dots high at a third of the picture's size, once with the sun on what is seen and once with
the game's own sun, which shines towards the camera. Lengths are centimetres, front -Y, left +X.
"""

from __future__ import annotations

import math
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import blender_kit as kit  # noqa: E402
import dungeon_light  # noqa: E402
import gear_stage  # noqa: E402
import player_clothes_body as pb  # noqa: E402
import player_robes_folds as folds  # noqa: E402
import player_robes_laid as laid  # noqa: E402
import player_robes_worn as worn  # noqa: E402
import real_surfaces as rs  # noqa: E402

TURNS = {"front": 0.0, "half": 32.0, "side": 90.0, "back": 180.0, "gamesun": 25.0, "gameshade": 25.0, "chest": 12.0, "waist": -22.0, "hem": -28.0, "mantle": 192.0}
#: near views: (height looked at, how wide in degrees from 640 cm away, how far across from the middle, the camera's height over it)
NEAR = {"chest": (136.0, 4.2, -2.0, 14.0), "waist": (92.0, 4.4, 4.0, 20.0), "hem": (44.0, 4.4, 10.0, 60.0), "mantle": (140.0, 4.6, 0.0, 40.0)}
NIGHT = (0.0284, 0.0341, 0.0555)                   # the coat's wool, linear
FADED = (0.078, 0.088, 0.108)                      # what old wool of it goes to: a pale grey-blue, never black
WOOL = rs.Look("caban", "cloth", tone=NIGHT, keep=0.06, depth=0.06, turn=False, bare=(0.074, 0.077, 0.086), rough=(0.05, 1.0))
LOOKS = {
    "coat": WOOL,
    "mantle": rs.Look("caban", "cloth", tone=tuple(0.72 * c for c in NIGHT), keep=0.06, depth=0.06, turn=False, bare=(0.066, 0.069, 0.077), rough=(0.05, 1.0)),
    "lining": rs.Look("Fabric030", "cloth", tone=(0.010, 0.011, 0.014), keep=0.1, depth=0.02, turn=False, bare=(0.02, 0.02, 0.02), rough=(0.1, 1.0)),
    "trousers": rs.Look("Fabric030", "cloth", tone=(0.040, 0.035, 0.031), keep=0.1, depth=0.03, turn=False, bare=(0.10, 0.09, 0.08)),
    "linen": rs.Look("Fabric001", "cloth", tone=(0.140, 0.112, 0.074), keep=0.3, depth=0.09, turn=False, bare=(0.27, 0.24, 0.19)),
    "sacking": rs.Look("hessian_230", "cloth", tone=(0.105, 0.083, 0.056), keep=0.25, depth=0.06, turn=False, bare=(0.22, 0.19, 0.14)),
    "slipper": rs.Look("scuba_suede", "leather", tone=(0.0105, 0.0072, 0.0052), keep=0.15, depth=0.02, rough=(0.12, 1.0), bare=(0.10, 0.07, 0.05)),
    "leather": rs.Look("Leather039", "leather", tone=(0.026, 0.017, 0.011), keep=0.2, depth=0.015, bare=(0.13, 0.085, 0.05), size=0.7),
    "gold": rs.Look("Metal048C", "leather", tone=(0.235, 0.150, 0.066), keep=0.25, depth=0.012, rough=(0.16, 0.9), bare=(0.40, 0.29, 0.15), size=0.5),
}
GOLD = (0.150, 0.098, 0.044)                    # old gold thread: silk wound with a metal strip that has gone brown
SKIN = ((0.42, 0.27, 0.20), 0.55)
THIN = {"coat": 0.32, "trousers": 0.20, "strip": 0.26}        # how thick a cloth is that was made as a sheet, cm
DUST = {"slipper": 10.0, "leather": 14.0, "linen": 30.0}      # up to this height dust lies on it, cm; 55 on all else
RUBBED = {"linen": 0.25, "sacking": 0.2, "slipper": 0.45, "leather": 0.5, "gold": 0.45}


def look_of(name, kind):
    """Which material a piece is: by its name, else by its kind."""
    if name == "amice":
        return "mantle"
    if name.startswith("shaft") and kind == "linen":
        return "sacking"
    if name.startswith("slipper"):
        return "slipper"
    return {"strip": "linen", "border": "coat"}.get(kind, kind)


def threads(material):
    """Gold thread laid over a surface of `real_surfaces`, before its wear: colour, roughness, metal and relief of every single thread."""
    n = rs.Nodes(material)
    nodes = n.tree.nodes
    gold = n.new("Attribute", attribute_name="gold").outputs["Fac"]
    run = n.new("Attribute", attribute_name="thread").outputs["Fac"]
    state = nodes["Condition"].outputs[0]

    def chance(value, seed):
        node = n.new("TexWhiteNoise", noise_dimensions="1D")
        n.put(node.inputs["W"], n.math("ADD", value, seed))
        return n.parts(node.outputs["Color"])
    single = n.math("FLOOR", run)
    each, bundle = chance(single, 0.37), chance(n.math("FLOOR", n.math("DIVIDE", run, 7.0)), 9.1)
    round_ = n.math("SINE", n.math("MULTIPLY", n.math("FRACT", run), math.pi))         # 0 between two threads, 1 on top of one
    place = n.new("TexCoord").outputs["Object"]
    cloud = n.new("TexNoise", noise_dimensions="3D")
    n.put(cloud.inputs["Vector"], place)
    n.put(cloud.inputs["Scale"], 0.55)
    n.put(cloud.inputs["Detail"], 5.0)
    # broken: single threads and small bundles, more of them in some places, more the worse the condition; none on a pristine piece
    share = n.math("MULTIPLY", n.math("SUBTRACT", 1.08, state), n.step(cloud.outputs[0], 0.40, 0.66))
    gone = n.math("MAXIMUM", n.math("LESS_THAN", each[0], n.math("MULTIPLY", share, 0.75)), n.math("LESS_THAN", bundle[0], n.math("MULTIPLY", share, 0.55)))
    here = n.math("MULTIPLY", n.step(gold, 0.35, 0.65), n.math("SUBTRACT", 1.0, gone))
    old = {label: nodes[label] for label in ("clean colour", "clean rough", "clean metal", "height")}
    light = n.math("MULTIPLY", n.math("ADD", 0.45, n.math("MULTIPLY", round_, 0.65)), n.math("ADD", 0.62, n.math("MULTIPLY", each[1], 0.76)))
    light = n.math("MULTIPLY", light, n.math("ADD", 0.70, n.math("MULTIPLY", cloud.outputs[0], 0.60)))
    tone = n.mix(n.math("MULTIPLY", each[2], 0.5), GOLD, tuple(c * k for c, k in zip(GOLD, (0.72, 0.66, 0.62), strict=True)))
    new = {"clean colour": n.vector("SCALE", tone, scale=light), "clean rough": n.math("ADD", 0.50, n.math("MULTIPLY", each[2], 0.22)), "clean metal": 0.45,
           "height": n.math("ADD", 0.9, n.math("MULTIPLY", round_, 0.9))}
    for label, node in old.items():
        socket = node.inputs[6 if label == "clean colour" else 2]
        came = socket.links[0].from_socket if socket.links else (tuple(socket.default_value)[:3] if label == "clean colour" else socket.default_value)
        n.put(socket, n.mix(here, came, new[label]) if label == "clean colour" else n.blend(here, came, new[label]))
    kept = n.kept("gilding", here)
    dead = n.new("Math", operation="MULTIPLY", label="gilding user")           # keeps the value in the tree for the bake
    n.put(dead.inputs[0], kept)
    return material


def aged(material, fades=False):
    """The look's own wear, joined to that of `real_surfaces`: `soil` (points, 0 to 1) is how early mud, sweat and the dirt of deep folds show; and
    with `fades` a neglected cloth goes pale instead of black, all of it at condition 0 and nothing from 0.6 on."""
    n = rs.Nodes(material)
    tree = n.tree
    wear, state = tree.nodes["wear"], tree.nodes["Condition"].outputs[0]
    came = wear.inputs[1].links[0].from_socket
    readers = [link.to_socket for link in came.links]
    place = n.new("TexCoord").outputs["Object"]
    cloud = n.new("TexNoise", noise_dimensions="3D")
    n.put(cloud.inputs["Vector"], place)
    n.put(cloud.inputs["Scale"], 0.30)
    n.put(cloud.inputs["Detail"], 8.0)
    n.put(cloud.inputs["Roughness"], 0.62)
    soil = n.new("Attribute", attribute_name="soil").outputs["Fac"]
    uneven = n.math("ADD", 0.35, n.math("MULTIPLY", cloud.outputs[0], 1.3))                      # mud has splashed: it is no even band
    both = n.math("MAXIMUM", came, n.math("MULTIPLY", soil, uneven), clamp=True)
    for socket in readers:
        tree.links.new(both, socket)
    if fades:
        skin = next(node for node in tree.nodes if node.type == "BSDF_PRINCIPLED")
        gild = tree.nodes.get("gilding")
        old = n.math("SUBTRACT", 1.0, n.step(state, 0.0, 0.6))
        share = n.math("MULTIPLY", old, n.math("SUBTRACT", 0.80, n.math("MULTIPLY", gild.outputs[0], 0.6)) if gild else 0.80)
        height = tree.nodes["height"].outputs[0]
        pale = n.vector("SCALE", FADED, scale=n.math("MULTIPLY", n.math("ADD", 0.55, n.math("MULTIPLY", cloud.outputs[0], 0.7)), n.math("ADD", 0.7, n.math("MULTIPLY", height, 0.3))))
        n.put(skin.inputs["Base Color"], n.mix(share, skin.inputs["Base Color"].links[0].from_socket, pale))
    return material


def turned(place, degrees):
    a = math.radians(degrees)
    x, y, z = place
    return (x * math.cos(a) - y * math.sin(a), x * math.sin(a) + y * math.cos(a), z)


def worn_places(piece, points, faces, pieces, told, body):
    """(touch, soil) of a piece's points: where it is rubbed, and how early mud, sweat and the dirt of deep folds show on it.

    Rubbed: under the sash, on the shoulders' tops, at the elbows' outsides, and whatever turned edge stands out of the cloth round it.
    Mud: up all four tails, 18 cm behind and 13 in front, uneven; on the lowest turns of the shin wraps; on the tips of the sash's ends."""
    p, name = np.asarray(points, float), piece
    touch, soil = np.full(len(p), RUBBED.get(look_of(piece, pieces[piece][2]), 0.1)), np.zeros(len(p))
    if name in ("coat", "amice", "collar") or name.startswith("cuff"):
        wide = folds.calm(p, np.asarray(faces), 30)
        out = ((p - wide) * pb.normals_of(wide, np.asarray(faces))).sum(1)
        touch = np.maximum(0.05, laid.eased(out, 0.10, 0.30) * (0.65 if name == "coat" else 0.95))
        soil = 0.80 * laid.eased(-out, 0.05, 0.28)
    if name == "coat":
        rest = np.asarray(told["coat"])
        top, waist = laid.eased(rest[:, 2], 143.0, 150.0), np.exp(-((rest[:, 2] - worn.SASH_AT[body.sex]) / 5.0) ** 2) * (np.abs(rest[:, 0]) < 24)
        touch = np.maximum.reduce([touch, 0.55 * top, 0.45 * waist])
        for side in (1, -1):
            arm, elbow, hand = (body.at[k] * (side, 1, 1) for k in ("upperarm_l", "lowerarm_l", "hand_l"))
            away = laid.unit(elbow - 0.5 * (arm + hand)) + (0, 0.8, 0)
            touch = np.maximum(touch, 0.95 * np.exp(-((rest - elbow - 4.5 * laid.unit(away)) ** 2).sum(1) / 5.0 ** 2))
        for tail in laid.TAILS:
            grid = told[f"coat_{tail}"]
            q = rest[grid]
            down = np.concatenate([np.cumsum(np.linalg.norm(np.diff(q[::-1], axis=0), axis=2), axis=0)[::-1], np.zeros((1, q.shape[1]))])
            reach = (18.0 if "back" in tail else 13.0) * (0.95 + 0.30 * worn.quiet(31 + laid.TAILS.index(tail), np.arange(q.shape[1]) * 0.35, 0 * np.arange(q.shape[1]), 5.0))
            soil[grid] = np.maximum(soil[grid], 1.05 * (1 - laid.eased(down, 0.15 * reach, reach)))
    elif name.startswith(("hem_", "edge_")):
        near = np.unique(np.concatenate([told[f"coat_{tail}"].ravel() for tail in laid.TAILS]))
        coat = worn_places("coat", *pieces["coat"][:2], pieces, told, body)[1]
        soil = worn.KD(np.asarray(pieces["coat"][0])[near], coat[near, None], 3)(p)[:, 0]
    elif name.startswith("shaft"):
        soil = 0.95 * (1 - laid.eased(p[:, 2], 13.0, 21.0))
    elif name.startswith("end"):
        soil = 0.90 * (1 - laid.eased(p[:, 2] - p[:, 2].min(), 1.0, 7.0))
    elif name == "undercollar":
        soil = np.full(len(p), 0.75)
    if name == "collar":                                    # sweat: on its inside, and strongest along the upper edge
        middle = p.mean(0)
        inner = (pb.normals_of(p, np.asarray(faces)) * (middle - p) * (1, 1, 0)).sum(1) > 0
        soil = np.maximum(soil, inner * 0.95)
    return touch, soil


def pieces_of(told, body, options):
    """All the look's pieces on the middle of the stage: {name: (points, faces, kind, gold)}, posed when a pose is asked for; and the skin."""
    f = int(told["fine"])
    pieces = {k: (told[k], told[f"{k}_faces"], k, None) for k in ("trousers", "coat")}
    pieces |= laid.dressing(told, body, f, True) | worn.pieces(told, body, f)
    corners, faces = body.corners, body.faces
    faces = faces[~(corners[faces][:, :, 2] < 30).all(1)]
    if "pose" not in options:
        return pieces, corners, faces
    import player_clothes_worn as pw

    coat = np.asarray(told["coat"])
    under = (np.linalg.norm(worn.KD(coat, coat, 1)(corners) - corners, axis=1) < 2.2) & (corners[:, 2] < 149) | body.trunk & (corners[:, 2] < 125)
    faces = faces[~under[faces].all(1)]
    q, own, kind, _ = pieces["trousers"]
    pieces["trousers"] = (q, own[~(q[own][:, :, 2] > 94).all(1)], kind, None)
    frames = pw.frames_of(body, options["pose"].replace("_", " "))
    weights = worn.held_by(body, told, {k: v for k, v in pieces.items() if k not in ("coat", "trousers")})
    pieces = {k: (pw.posed(np.asarray(v[0]), pw.fewest(weights[k]), frames), *v[1:]) for k, v in pieces.items()}
    corners = pw.posed(corners, body.weights, frames)
    low = (0, 0, corners[:, 2].min())
    return {k: (v[0] - low, *v[1:]) for k, v in pieces.items()}, corners - low, faces


def dressed(pieces, told, body, state):
    """{piece: its object in the scene}: every piece with its material, its attributes and, for a cloth made as a sheet, its other side."""
    made = {}

    def surface(key):
        """(clean surface, the same with gold thread)"""
        if key not in made:
            own = {"dust": DUST.get(key, 55.0)}
            fades = key in ("coat", "mantle")
            made[key] = (aged(rs.surface(key, LOOKS[key], state, **own), fades), aged(threads(rs.surface(f"{key} gold", LOOKS[key], state, **own)), fades) if key in ("coat", "mantle", "slipper") else None)
        return made[key]

    stone, inside, out = kit.plain("stone", (0.012, 0.016, 0.030), 0.12), rs.nothing(), {}
    tails = np.unique(np.concatenate([told[f"coat_{k}"][2:].ravel() for k in laid.TAILS]))
    for i, (piece, (points, own, kind, gold)) in enumerate(pieces.items()):
        thing = out[piece] = kit.new_mesh(piece, points, own)
        if kind == "stone":
            thing.data.materials.append(stone)
            for q in thing.data.polygons:
                q.use_smooth = False
            continue
        key = look_of(piece, kind)
        plain_, threaded = surface(key)
        thing.data.materials.append(threaded if gold is not None and threaded is not None else plain_)
        panel = np.full(len(own), 3.0 if key == "coat" else 20.0 + i)
        touch, soil = worn_places(piece, points, own, pieces, told, body)
        rs.painted(thing, "touch", touch)
        rs.painted(thing, "soil", soil)
        if gold is not None:
            gold = np.asarray(gold).reshape(len(points), -1)
            rs.painted(thing, "gold", gold[:, 0])
            rs.painted(thing, "thread", gold[:, 1] if gold.shape[1] > 1 else 0 * gold[:, 0])
        thick = THIN.get(piece, THIN["strip"] if kind == "strip" else 0.0)
        if thick:                                           # a sheet gets its other side: near black where one looks into a sleeve, dark lining in the tails
            lined = np.isin(own, tails).all(1) if piece == "coat" else np.zeros(len(own), bool)
            for material in (plain_, inside if piece in ("coat", "trousers") else plain_, surface("lining")[0]):
                thing.data.materials.append(material)
            thing.data.polygons.foreach_set("material_index", lined.astype(int))
            solid = thing.modifiers.new("thick", "SOLIDIFY")
            solid.thickness, solid.offset, solid.use_even_offset = thick, 1.0, False
            solid.material_offset, solid.material_offset_rim = 2, 0
            more = thing.modifiers.new("round", "SUBSURF")
            more.levels = more.render_levels = 1
        rs.painted(thing, "panel", panel, on_faces=True)
    return out


def seen_from(aim, view, sun, path, wide):
    """One picture of what stands in the middle of the stage; `aim` as `gear_stage.light` answers it."""
    turn = TURNS[view]
    aim((dungeon_light.SUN_YAW if view == "gameshade" else sun) - turn)
    if view.startswith("game"):
        far, down = 800.0, math.radians(60)
        kit.camera(turned((0, -far * math.cos(down), 90 + far * math.sin(down)), turn), (0, 0, 90), 15.4)
        kit.picture(path, (600, 600), look=gear_stage.LOOK)
    elif view in NEAR:
        high, broad, across, over = NEAR[view]
        kit.camera(turned((across, -640, high + over), turn), turned((across, 0, high), turn), broad)
        kit.picture(path, (1000, 1000), look=gear_stage.LOOK)
    else:
        kit.camera(turned((0, -640, 96), turn), (0, 0, 91), 10.0)
        kit.picture(path, (wide, int(wide * 1.9)), look=gear_stage.LOOK)
    print(f"## made {path.name}", flush=True)


def main(words):
    import bpy

    options = dict(w.split("=", 1) for w in words if "=" in w)
    bodies, work, name = (w for w in words if "=" not in w)
    work = pathlib.Path(work)
    tag, wide, word = options.get("tag", "_m"), int(options.get("wide", 900)), options.get("word", "")
    sex, which = name.split("_", 1)
    kit.fresh_scene()
    kit.use_graphics_card(int(options.get("samples", 96)))
    body = pb.Body(pathlib.Path(bodies), sex, which)
    told = np.load(work / f"robe_{name}{tag}.npz")
    told = {k: told[k] for k in told.files}
    pieces, corners, faces = pieces_of(told, body, options)
    kit.new_mesh("skin", corners, faces).data.materials.append(kit.plain("skin", *SKIN))
    dressed(pieces, told, body, float(options.get("condition", 0.6)))
    aim = gear_stage.light()
    for view in options.get("views", "front,back").split(","):
        for thing in [t for t in bpy.data.objects if t.type == "CAMERA"]:
            bpy.data.objects.remove(thing)
        path = work / f"real_{name}{tag}_{options['pose'] + '_' if 'pose' in options else ''}{view}{word}.png"
        seen_from(aim, view, float(options.get("sun", 40.0)), path, wide)


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--") + 1:])
