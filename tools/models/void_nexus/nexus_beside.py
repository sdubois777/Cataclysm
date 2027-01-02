"""The Nexus's light body and the approved fine one in the dungeon's light, from the same places, for the sheets that lay them beside each other.

    -- <folder of the light body> <picture prefix> fine <step>                    the approved body
    -- <folder of the light body> <picture prefix> light                          the light one as it stands
    -- <folder of the light body> <picture prefix> <movement>:<seconds> ...       the light one in postures

`NEXUS_ONLY=back_left,behind,12m` draws the first two from those places only. The places: `near`, `back` and `mouth` as the owner saw the body on
2026-12-23, two more from behind, the game's camera at 12 m and at 8 m, and three from 6 m, as near
as the player comes in the fight: the teeth, the great eye and the face in the arm. A posture is also drawn from the side and from the game's camera,
and says how many edges grew longer than three times their length at rest: a skin that tears open shows there before anybody sees it.
"""
import os
import pathlib
import sys

sys.path[:0] = [str(pathlib.Path(__file__).resolve().parent), str(pathlib.Path(__file__).resolve().parents[1])]
import blender_kit as kit  # noqa: E402
import nexus_b as nb  # noqa: E402
import nexus_b_rig as nr  # noqa: E402
import nexus_moves as nm  # noqa: E402
import nexus_new as nx  # noqa: E402
import numpy as np  # noqa: E402
import room  # noqa: E402
import voidling_game as vg  # noqa: E402

folder, T, what, *more = sys.argv[sys.argv.index("--") + 1:]
folder = pathlib.Path(folder)
bpy, G = kit.bpy, nr.G
#: From where, looking at what (the body's centimetres in the game), and how wide in degrees.
SAME = dict(near=((-420, -1180, 620), (0, -60, 290), 56), back=((620, 1000, 700), (0, 0, 270), 52), mouth=((0, -760, 470), (0, -140, 250), 62))
#: From behind, twice more: over its other shoulder and straight at its back.
BEHIND = dict(back_left=((-620, 1000, 700), (0, 0, 270), 52), behind=((0, 1250, 520), (0, 0, 300), 52))
#: From 6 m: the teeth, the great eye, the face between the left upper arm and its forearm.
SIX = dict(teeth6=((150, -660, 520), (0, -150, 250), 34), eye6=((30, -560, 720), (95, -40, 440), 22), face6=((-210, -555, 655), (-304, -44, 369), 18))


def game_look(folder, sheet):
    """The set's material as the game draws it, with the sheen `void_nexus_import.py` gives it there."""
    made = vg.game_material(folder, f"nexus_{sheet}")
    next(n for n in made.node_tree.nodes if n.type == "BSDF_PRINCIPLED").inputs["Specular IOR Level"].default_value = nm.SHINES[str(sheet)]
    return made


def lamp(at):
    data = bpy.data.lights.new("throat", "POINT")
    data.energy, data.color, data.shadow_soft_size = 16, (0.36, 0.10, 1.0), 0.26
    o = bpy.data.objects.new("throat", data)
    o.location = at
    bpy.context.scene.collection.objects.link(o)


def clean():
    for o in list(bpy.data.objects):
        if o not in room.enter.own:
            bpy.data.objects.remove(o)


def same(name):
    kit.person(height=186, place=(60, -520, 0), colour=(0.45, 0.43, 0.42))
    only = [k for k in os.environ.get("NEXUS_ONLY", "").split(",") if k]
    for k, (a, b, w) in {**SAME, **BEHIND, **SIX}.items():
        if only and k not in only:
            continue
        room.stand(30 if k == "back" or k in BEHIND else 190)
        room.shot(f"{T}{name}_{k}.png", (1200, 900) if k in SIX else (1600, 1000), a, b, w)
    for m, high in ((12, 1.5), (8, 1.0)):
        if only and f"{m}m" not in only:
            continue
        room.stand(0, (0, 130, 0))
        room.shot(f"{T}{name}_{m}m.png", (1920, 810), high=high)


room.enter(96, wall=False)
if what == "fine":
    was = {o: o.matrix_world.copy() for o in room.enter.own}
    s = nb.build(float(more[0]))
    nb.assemble(s)
    for o, m in was.items():
        o.matrix_world = m
    for o in [o for o in bpy.data.objects if o.type == "LIGHT" and o not in room.enter.own]:
        bpy.data.objects.remove(o)
    lamp(tuple((nx.MOUTH - nx.OUT * 98) * G))
    same("fine")
else:
    q = np.load(folder / "nexus.npz")
    names = [str(b) for b in q["bones"]]
    looks = [game_look(folder, sheet) for sheet in q["sheets"]]
    r = nr.Rig(nr.built(5.0))
    r.place = {n: q["at"][k] / G for k, n in enumerate(names)}
    P0, W, faces = q["corners"] / G, q["weights"].astype(float), q["faces"]
    rest = np.maximum(np.linalg.norm(np.diff(q["corners"][faces][:, [0, 1, 2, 0]], axis=1), axis=2), 1.5)

    def put(pose, called):
        bones = r.solve(pose)
        x = r.moved(P0, names, W, bones) * G
        e = np.linalg.norm(np.diff(x[faces][:, [0, 1, 2, 0]], axis=1), axis=2) / rest
        print(f"VN1 {called}: edges longer than three times {int((e > 3).sum())}, longest {e.max():.1f} times, lowest point {x[:, 2].min():.0f} cm", flush=True)
        t = kit.new_mesh("light", x, faces.tolist())
        assert len(t.data.polygons) == len(faces)
        t.data.uv_layers.new(name="UVMap").uv.foreach_set("vector", q["uv"].astype(np.float32).ravel())
        for look in looks:
            t.data.materials.append(look)
        t.data.polygons.foreach_set("material_index", q["sheet_of"].astype(np.int32))
        turn, at = bones["chest"]
        lamp(tuple((at + turn @ (nx.MOUTH - nx.OUT * 98 - r.place["chest"])) * G))
        return t

    if what == "light":
        put(nr.Pose(), "as it stands")
        same("light")
    else:
        for w in (what, *more):
            clip, t = w.split(":")
            clean()
            put(nr.pose_at(clip, float(t)), w)
            kit.person(height=186, place=(60, -560, 0), colour=(0.45, 0.43, 0.42))
            room.stand(190)
            room.shot(f"{T}{clip}_{t}.png", (1400, 900), (-520, -1250, 760), (0, -40, 260), 56)
            room.shot(f"{T}{clip}_{t}_mouth.png", (1200, 900), (150, -660, 520), (0, -150, 250), 40)
            room.stand(0, (0, 130, 0))
            room.shot(f"{T}{clip}_{t}_12m.png", (1920, 810), high=1.5)
