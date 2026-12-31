"""Simulate and render one sequence of our effect pictures: a puff of dust, a blunt burst, a wave of dust along the floor, broken stones.

    python C:/Projects/Cataclysm/.claude/windows/blender_slot.py -b --factory-startup --python tools/models/effect_sequences.py -- what=Puff variant=0

One run makes one variant (the stones: all sixteen) and writes `<root>/frames/<what>_<variant>.npz` with two arrays, `sides` and
`body`, of frames x height x width x 4 half floats as `tools/models/gas_kit.py` describes them. `tools/effect_sheets.py` lays the
variants out as the two pictures of a sheet. The numbers of a sheet are in `tools/effect_sheet_table.py`; what is simulated is here.
`root` is outside the repository (`C:/fx1_shots/kit`): the caches and frames are large and go away when a sheet is accepted.

THE BLOOD is a liquid and has a script of its own, `tools/models/blood_liquid.py`.

EVERYTHING IS SEEN FROM THE GAME'S CAMERA, 60 degrees down, and lit from the four sides of the picture and by the sky.
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
import bmesh  # noqa: E402
import bpy  # noqa: E402
import effect_sheet_table as table  # noqa: E402
import gas_kit as kit  # noqa: E402
import numpy as np  # noqa: E402
from mathutils import Vector  # noqa: E402

#: What may be changed on the command line, and its value for each sequence.
COMMON = {"what": "Puff", "variant": 0, "root": "C:/fx1_shots/kit", "bake": True, "size": 0, "samples": 64, "bounces": 4, "albedo": 0.85}
OWN = {
    "Puff": {"fps": 24, "cells": 96, "noise": 2, "noise_strength": 2.0, "vorticity": 0.35, "dissolve": 90, "thick": 26.0, "blobs": 46, "ball": 0.21,
             "drift": 0.2, "eaten": 0.2, "blob_radius": 0.062},
    "Burst": {"fps": 48, "cells": 144, "noise": 2, "noise_strength": 2.2, "vorticity": 0.25, "weight": -0.6, "dissolve": 45, "thick": 24.0,
              "streaks": 90, "reach": 1.15, "blob_radius": 0.042, "throw_frames": 7},
    # THE WAVE. `reach` is how far its longest tongue runs from the blow and `begins` where it starts; `run_frames` is how long it runs (0.6 s).
    # `open` is the share of the way round that is almost open, and `open_much` how much of the dust is left there.
    # `reach` is less than the 3 m the front comes to: the gas runs on after the balls have stopped (measured: nearly twice as far where a tongue is).
    "Wave": {"fps": 48, "cells": 176, "noise": 2, "noise_strength": 2.4, "vorticity": 0.3, "weight": -0.5, "dissolve": 60, "thick": 26.0,
             "rows": 520, "reach": 1.6, "begins": 0.5, "blob_radius": 0.04, "run_frames": 30, "open": 0.33, "open_much": 0.1, "veil": 0.3, "slows": 2.0},
    "Stones": {"samples": 160},
}


def read_settings():
    words = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    what = next((w.split("=", 1)[1] for w in words if w.startswith("what=")), COMMON["what"])
    return kit.settings(COMMON | OWN[what])


S = read_settings()
SHEET = table.SHEETS[S["what"]]
SEED = SHEET["seeds"][S["variant"]]
NAME = f"{S['what']}_{S['variant']}"
SIZE = S["size"] or SHEET["cell"]
#: The frames a variant's pictures are taken from.
FIRST, STEP = SHEET["first"], SHEET["step"]
LAST = FIRST + (SHEET["frames"] - 1) * STEP if SHEET["frames"] > 1 else FIRST + SHEET["variants"] - 1
CACHE, FRAMES = f"{S['root']}/cache/{NAME}", f"{S['root']}/frames/{NAME}"


def both_passes(box, material, sun: float, floor: bool, look_at, blur=0.0) -> float:
    """Camera, lights, and the two renders of every frame. Answers the seconds."""
    kit.camera(SHEET["width_m"], look_at, above=SHEET.get("from_above", False))
    kit.lights(sun=sun, floor=floor, lies=SHEET.get("lies", False))
    seconds = 0.0
    for which in kit.PASSES:
        kit.light_pass(which)
        seconds += kit.render(box, material, f"{FRAMES}/{which}", SIZE, S["samples"], S["bounces"], STEP, first=FIRST, last=LAST, blur=blur)
    return seconds


def dust_look(dense):
    """Stone dust: it throws most light on, and the rest is swallowed. The more it swallows, the darker its shaded side."""
    look = kit.Volume("Dust")
    d = dense(look)
    scatter, absorb = look.math("MULTIPLY", d, S["albedo"]), look.math("MULTIPLY", d, 1.0 - S["albedo"])
    look.set(scatter=look.vector(scatter, scatter, scatter), absorb=look.vector(absorb, absorb, absorb))
    return look.material


# A PUFF ---------------------------------------------------------------------------------------------------------------


def puff():
    """A ball of dust in the air. It is thrown together in three frames, and the pictures begin when it already rolls."""
    kit.fresh_scene(LAST, S["fps"])
    dice, middle = kit.rng(SEED), Vector((0, 0, 1.1))
    # SEVEN LUMPS, and the balls gather round them: one even ball would be the round spot again. They stand to all sides of the
    # middle, each as far out as it likes; left to chance they made a tower.
    turn, lumps = dice.uniform(0, 6.28), []
    for k in range(7):
        high, round_it = 1 - 2 * (k + 0.5) / 7, turn + k * 2.4
        flat = math.sqrt(1 - high * high)
        lumps.append(Vector((flat * math.cos(round_it), flat * math.sin(round_it), high)) * S["ball"] * dice.uniform(0.35, 1.0))
    off = Vector()
    for number, (share, amount, size) in enumerate(((0.4, 1.0, 1.0), (0.35, 0.5, 1.25), (0.25, 0.22, 1.7))):
        blobs = []
        for _ in range(int(S["blobs"] * share)):
            lump = dice.choice(lumps)
            at = lump + Vector((dice.gauss(0, 1), dice.gauss(0, 1), dice.gauss(0, 1))) * S["ball"] * 0.42
            out = at.normalized() if at.length > 0.01 else Vector((0, 0, 1))
            # IT ROLLS: each ball goes outward and also round the middle, about an axis of its lump.
            round_it = out.cross(lump.normalized() + Vector((0, 0, 0.3))).normalized()
            to = at + (out * dice.uniform(0.35, 1.0) + round_it * dice.uniform(-0.8, 0.8)) * S["drift"]
            r = S["blob_radius"] * size * dice.uniform(0.6, 1.4)
            blobs.append((at, to, r, r * 0.4))
        # ITS MIDDLE IS THE CELL'S MIDDLE, wherever the lumps fell.
        off = middle - sum((a for a, _, _, _ in blobs), Vector()) / len(blobs) if number == 0 else off
        blobs = [(tuple(a + off), tuple(b + off), r, q) for a, b, r, q in blobs]
        source = kit.thrown_blobs(f"Puff{number}", blobs, 6, [(1, 0.0), (2, 0.3), (3, 0.55), (4, 0.74), (6, 1.0)])
        kit.gas_from(source, "SMOKE", 3, density=amount, temperature=0.0, velocity_factor=1.0, surface_distance=0.6, subframes=3)
    box, gas = kit.gas_box((2.2, 2.2, 2.2), CACHE, LAST, S["cells"], S["noise"], floor=False, vorticity=S["vorticity"], alpha=0.0, beta=0.0,
                           use_dissolve_smoke=True, dissolve_speed=S["dissolve"], use_dissolve_smoke_log=True,
                           noise_strength=S["noise_strength"], noise_pos_scale=2.0, cfl_condition=4.0, timesteps_max=4)
    return box, gas, kit.bake(box), middle


def puff_dense(v):
    """IT TEARS OPEN FROM OUTSIDE INWARD: a floor that rises is taken away from the dust, so the thin veil goes first, then holes
    open where the ball is thin, and the lumps are the last. In the last fifth all of it thins to nothing."""
    span = LAST - FIRST
    eaten = v.number(0.0, [(1, 0.004), (FIRST + int(span * 0.3), 0.012), (FIRST + int(span * 0.55), S["eaten"] * 0.3), (FIRST + int(span * 0.8), S["eaten"] * 0.7),
                           (LAST, S["eaten"])])
    fade = v.number(1.0, [(1, 1.0), (FIRST + int(span * 0.85), 1.0), (LAST + STEP, 0.0)])
    return v.math("MULTIPLY", v.math("MAXIMUM", 0, v.math("SUBTRACT", v.grid("density"), eaten)), v.math("MULTIPLY", fade, S["thick"]))


# A BLUNT BURST ----------------------------------------------------------------------------------------------------------


def burst():
    """The blow of the Blender trial's best sheet (`dust_v4`, 2026-12-30): rows of small balls start under the hammer's head and
    are thrown outward close to the floor, the first of each row small and fast, the last thick and slow, so that each row
    draws a streak and not a puff. Three sources of unlike amounts of dust: one amount everywhere looked like popcorn.
    UNEVEN ROUND THE MIDDLE: how far a row goes also depends on where it points, so two or three sides reach clearly
    further than the rest. Left to the golden angle alone the burst was a star of equal arms."""
    kit.fresh_scene(LAST, S["fps"])
    dice, last = kit.rng(SEED), S["throw_frames"]
    lobes = [(k, dice.uniform(0, 2 * math.pi), much) for k, much in ((1, 0.16), (2, 0.14), (3, 0.12))]

    def reaches(turn: float) -> float:
        """Between about 0.55 and 1 of the reach, and smooth round the middle."""
        return 0.78 + sum(much * math.cos(k * turn + where) for k, where, much in lobes) * 0.55
    for number, (share, amount, size) in enumerate(((0.35, 1.0, 1.0), (0.35, 0.45, 1.2), (0.30, 0.2, 1.6))):
        blobs = []
        for i in range(int(S["streaks"] * share)):
            turn = 2 * math.pi * (i * 0.381966 % 1.0) + number + dice.uniform(-0.25, 0.25)   # golden angle: spread evenly, then shaken
            far = S["reach"] * reaches(turn) * (0.3 + 0.7 * dice.random())
            high = dice.uniform(0.0, 0.08) + 0.45 * max(0.0, 1 - far / S["reach"]) * dice.random()
            near = 0.22 * math.sqrt(dice.random())              # anywhere under the head, so no hole is left in the middle
            thick = S["blob_radius"] * size * dice.uniform(0.5, 1.5)
            for part in range(3):
                along, aside = 1.0 - 0.25 * part, turn + dice.uniform(-0.12, 0.12)
                way, r = (math.cos(aside), math.sin(aside)), thick * (0.6 + 0.3 * part)
                blobs.append(((near * way[0], near * way[1], 0.05), (far * along * way[0], far * along * way[1], 0.05 + high * along), r, r * 0.3))
        source = kit.thrown_blobs(f"Blow{number}", blobs, last, [(1, 0.0), (2, 0.34), (3, 0.58), (4, 0.74), (last, 1.0)])
        kit.gas_from(source, "SMOKE", last - 1, density=amount, temperature=0.0, velocity_factor=1.0, surface_distance=0.5, subframes=3)
    box, gas = kit.gas_box((4.6, 4.6, 1.3), CACHE, LAST, S["cells"], S["noise"], vorticity=S["vorticity"], alpha=S["weight"], beta=0.0,
                           use_dissolve_smoke=True, dissolve_speed=S["dissolve"], use_dissolve_smoke_log=True,
                           noise_strength=S["noise_strength"], noise_pos_scale=2.0, cfl_condition=4.0, timesteps_max=4)
    return box, gas, kit.bake(box), Vector((0, 0, 0.15))


def burst_dense(v):
    # IT STAYS FOR MOST OF ITS SEQUENCE: with the trial's own fade the last fifth of the pictures was empty, and matter is what carries a blow of War's.
    eaten = v.number(0.0, [(1, 0.01), (int(LAST * 0.25), 0.012), (int(LAST * 0.7), 0.02), (LAST, 0.03)])
    fade = v.number(1.0, [(1, 1.0), (int(LAST * 0.65), 1.0), (LAST + 6 * STEP, 0.0)])
    return v.math("MULTIPLY", v.math("MAXIMUM", 0, v.math("SUBTRACT", v.grid("density"), eaten)), v.math("MULTIPLY", fade, S["thick"]))


# A WAVE ALONG THE FLOOR -------------------------------------------------------------------------------------------------


def wave_shape(dice, arc: bool):
    """How far the wave runs and how much dust it carries, by the way it points: (reach 0..1, amount 0..1) of an angle in radians.

    NEVER AN EVEN RING: two or three tongues reach furthest, between them it stays behind, and a third of the way round is almost open. The wave of
    120 degrees points up the picture (+Y); one of its sides is the weaker."""
    if arc:
        middle, half = math.pi / 2, math.radians(60.0)
        tongues = [(middle + dice.uniform(-0.12, 0.12) + side * dice.uniform(0.38, 0.55), dice.uniform(0.2, 0.3), much)
                   for side, much in zip((-1, 0.15, 1), dice.sample((1.0, 0.86, 0.7), 3), strict=True)]
        gap = None
    else:
        gap = dice.uniform(0, 2 * math.pi)
        open_half = math.pi * S["open"]
        # THE TONGUES stand in what is not open, unevenly apart, and are unlike in width and in reach.
        free = 2 * math.pi - 2 * open_half
        places = sorted(dice.uniform(0.08, 0.92) for _ in range(3))
        while min(b - a for a, b in zip(places, places[1:], strict=False)) < 0.2:
            places = sorted(dice.uniform(0.08, 0.92) for _ in range(3))
        tongues = [(gap + open_half + free * where, dice.uniform(0.2, 0.36), much) for where, much in zip(places, dice.sample((1.0, 0.88, 0.74), 3), strict=True)]

    def apart(a: float, b: float) -> float:
        return abs((a - b + math.pi) % (2 * math.pi) - math.pi)

    def shape(turn: float) -> tuple[float, float]:
        tongue = max(much * math.exp(-0.5 * (apart(turn, at) / wide) ** 2) for at, wide, much in tongues)
        reach, amount = 0.5 + 0.5 * tongue, 0.35 + 0.65 * tongue
        if arc:
            # ITS TWO ENDS THIN OUT over the last 15 degrees and nothing is thrown beyond them.
            edge = (half - apart(turn, middle)) / math.radians(15.0)
            amount *= min(max(edge, 0.0), 1.0)
        else:
            inside = 1.0 - min(max((apart(turn, gap) - open_half * 0.6) / (open_half * 0.4), 0.0), 1.0)
            amount *= 1.0 - (1.0 - S["open_much"]) * inside
            reach *= 1.0 - 0.35 * inside
        return reach, amount
    return shape


def wave():
    """Dust that a blow drives out along the floor. Rows of small balls start half a metre from the blow and run outward close to the floor for 0.6 s,
    fast at first and braked at once; the gas takes their speed over, so the front rolls over itself, and what the balls leave on their way is the
    thin veil behind it. How far a row runs and how much it carries is `wave_shape`."""
    kit.fresh_scene(LAST, S["fps"])
    dice, runs = kit.rng(SEED), S["run_frames"]
    arc = S["variant"] in SHEET.get("arc", ())
    shape = wave_shape(dice, arc)
    # WHERE THE FRONT IS, frame by frame: 0.5 m to 3 m in 0.6 s, half of the way within the first 0.15 s.
    curve = [(1, 0.0)] + [(1 + round(runs * part), 1.0 - (1.0 - part) ** S["slows"]) for part in (0.1, 0.2, 0.32, 0.46, 0.62, 0.8, 1.0)]
    # THREE SOURCES: the front, many thin rows close together so that it is one rolling edge and no row of fingers; the body behind it; and the veil,
    # few thick balls of little dust that stop between the blow and the front, so that the wave is no ring with an empty middle.
    for number, (share, amount, size, lags) in enumerate(((0.56, 1.0, 1.0, (0.0, 0.1)), (0.28, 0.3, 1.5, (0.12, 0.5)), (0.16, 0.12, 2.4, (0.35, 0.9)))):
        blobs = []
        for i in range(int(S["rows"] * share * (0.4 if arc else 1.0))):
            turn = 2 * math.pi * (i * 0.381966 % 1.0) + number * 1.3 + dice.uniform(-0.2, 0.2)
            if arc:
                turn = math.pi / 2 + ((turn / (2 * math.pi)) % 1.0 - 0.5) * math.radians(124.0)
            reach, much = shape(turn)
            if dice.random() > much:
                continue                                        # FEWER ROWS where it carries less: the open third has one in ten
            # THE FIRST SOURCE IS THE FRONT, the last one the veil that stays behind it.
            far = S["begins"] + (S["reach"] - S["begins"]) * reach * (1.0 - dice.uniform(*lags))
            # THE VEIL BEGINS NEARER THE BLOW than the front does: or the wave has a hole in its middle and is a doughnut.
            near = S["begins"] * (dice.uniform(0.35, 0.9) if number == 2 else dice.uniform(0.7, 1.1))
            thick = S["blob_radius"] * size * dice.uniform(0.6, 1.5) * (0.7 + 0.5 * much)
            high = dice.uniform(0.04, 0.1)
            for part in range(2):
                along, aside = 1.0 - 0.12 * part, turn + dice.uniform(-0.05, 0.05)
                way, r = (math.cos(aside), math.sin(aside)), thick * (0.7 + 0.5 * part)
                blobs.append(((near * way[0], near * way[1], 0.05), (near * way[0] + (far - near) * along * way[0], near * way[1] + (far - near) * along * way[1], high), r, r * 0.45))
        source = kit.thrown_blobs(f"Wave{number}", blobs, runs + 1, curve)
        kit.gas_from(source, "SMOKE", runs - 2, density=amount, temperature=0.0, velocity_factor=1.0, surface_distance=0.5, subframes=3)
    box, gas = kit.gas_box((SHEET["width_m"], SHEET["width_m"], 1.1), CACHE, LAST, S["cells"], S["noise"], vorticity=S["vorticity"], alpha=S["weight"], beta=0.0,
                           use_dissolve_smoke=True, dissolve_speed=S["dissolve"], use_dissolve_smoke_log=True,
                           noise_strength=S["noise_strength"], noise_pos_scale=2.0, cfl_condition=4.0, timesteps_max=4)
    return box, gas, kit.bake(box), Vector((0, 0, 0.15))


def wave_dense(v):
    """WHAT LIES BEHIND THE FRONT THINS FIRST, by itself (the gas dissolves as it ages); here only the thinnest of it is taken away, a little more
    with time, and after the run all of it thins to nothing by the last picture."""
    eaten = v.number(0.0, [(1, 0.006), (S["run_frames"], 0.012), (LAST, S["veil"] * 0.1)])
    fade = v.number(1.0, [(1, 1.0), (S["run_frames"] - 2, 1.0), (LAST + STEP, 0.0)])
    return v.math("MULTIPLY", v.math("MAXIMUM", 0, v.math("SUBTRACT", v.grid("density"), eaten)), v.math("MULTIPLY", fade, S["thick"]))


def gas(simulate, dense, floor: bool):
    if S["bake"]:
        box, grid, simulated, look_at = simulate()
    else:
        (box, grid), simulated, look_at = kit.reopen(CACHE), 0.0, Vector((0, 0, 0.15 if floor else 1.1))
    seconds = both_passes(box, dust_look(dense), 10.0, floor, look_at)
    # THE COVERAGE, in a render of its own that the denoiser cleans: the alpha of the two above is left as noisy as it was drawn.
    kit.lights_off()
    seconds += kit.render(box, kit.coverage_material(dense), f"{FRAMES}/cover", SIZE, S["samples"], 0, STEP, first=FIRST, last=LAST)
    return {"simulate": simulated, "render": seconds, "cells": list(grid.domain_resolution)}


# STONES ---------------------------------------------------------------------------------------------------------------


def stone(seed: int, frame: int):
    """One broken stone: a ball cut by flat faces that lean any way. Three kinds, so that no two are alike: a lump, a slab, a shard."""
    dice = kit.rng(seed)
    kind = ("lump", "slab", "shard", "lump")[seed % 4]
    stretch = {"lump": (1.0, dice.uniform(0.7, 0.95), dice.uniform(0.6, 0.85)), "slab": (1.0, dice.uniform(0.6, 0.9), dice.uniform(0.25, 0.4)),
               "shard": (1.0, dice.uniform(0.3, 0.5), dice.uniform(0.22, 0.4))}[kind]
    body = bmesh.new()
    bmesh.ops.create_icosphere(body, subdivisions=2, radius=1.0)
    for corner in body.verts:
        corner.co = Vector(a * b for a, b in zip(corner.co, stretch, strict=True))
    # SO MANY CUTS THAT LITTLE OF THE BALL'S ROUND SKIN IS LEFT: with ten it looked like cut cheese.
    for _ in range(dice.randint(15, 22)):
        way = Vector((dice.gauss(0, 1), dice.gauss(0, 1), dice.gauss(0, 1))).normalized()
        far = Vector(a * b for a, b in zip(way, stretch, strict=True)).length * dice.uniform(0.45, 0.9)
        cut = bmesh.ops.bisect_plane(body, geom=body.verts[:] + body.edges[:] + body.faces[:], plane_co=way * far, plane_no=way, clear_outer=True)
        rim = [e for e in cut["geom_cut"] if isinstance(e, bmesh.types.BMEdge)]
        if rim:
            bmesh.ops.triangle_fill(body, use_beauty=True, use_dissolve=True, edges=rim)
    bmesh.ops.recalc_face_normals(body, faces=body.faces[:])
    mesh = bpy.data.meshes.new(f"stone{seed}")
    body.to_mesh(mesh)
    body.free()
    thing = bpy.data.objects.new(f"stone{seed}", mesh)
    bpy.context.scene.collection.objects.link(thing)
    # ITS EDGES ARE KNOCKED OFF, and a broken face is not flat: both catch the light.
    bevel = thing.modifiers.new("Chipped", "BEVEL")
    bevel.width, bevel.segments, bevel.limit_method, bevel.angle_limit = 0.035, 1, "ANGLE", math.radians(25)
    thing.rotation_euler = (dice.uniform(0, 6.28), dice.uniform(0, 6.28), dice.uniform(0, 6.28))
    bpy.context.view_layer.update()
    # AS LARGE AS THE CELL ALLOWS, whatever its shape: measured in the camera's own picture.
    eye = bpy.context.scene.camera.matrix_world.inverted()
    seen = [eye @ (thing.matrix_world @ v.co) for v in mesh.vertices]
    wide = max(max(p.x for p in seen) - min(p.x for p in seen), max(p.y for p in seen) - min(p.y for p in seen))
    middle = Vector((sum(p.x for p in seen) / len(seen), sum(p.y for p in seen) / len(seen), 0))
    scale = SHEET["width_m"] * 0.80 / wide
    thing.scale = (scale,) * 3
    thing.location = -(bpy.context.scene.camera.matrix_world.to_3x3() @ middle) * scale
    thing.data.materials.append(bpy.data.materials["Stone"])
    for at, hidden in ((frame - 1, True), (frame, False), (frame + 1, True)):
        thing.hide_render = hidden
        thing.keyframe_insert("hide_render", frame=at)


def stones():
    kit.fresh_scene(LAST, 24)
    kit.camera(SHEET["width_m"], (0, 0, 0))
    grey = bpy.data.materials.new("Stone")
    tree = grey.node_tree
    skin = tree.nodes["Principled BSDF"]
    skin.inputs["Roughness"].default_value = 0.9
    # GRAIN AND CLOUDS OF ITS OWN SHADE: a stone of one grey is a cut-out.
    grain, cloud, mix, bump = (tree.nodes.new(k) for k in ("ShaderNodeTexNoise", "ShaderNodeTexNoise", "ShaderNodeMixRGB", "ShaderNodeBump"))
    grain.inputs["Scale"].default_value, grain.inputs["Detail"].default_value = 26.0, 6.0
    cloud.inputs["Scale"].default_value, cloud.inputs["Detail"].default_value = 3.5, 3.0
    mix.inputs[1].default_value, mix.inputs[2].default_value = (0.52, 0.52, 0.52, 1), (0.92, 0.92, 0.92, 1)
    tree.links.new(cloud.outputs["Fac"], mix.inputs[0])
    tree.links.new(mix.outputs[0], skin.inputs["Base Color"])
    bump.inputs["Strength"].default_value, bump.inputs["Distance"].default_value = 0.6, 0.01
    tree.links.new(grain.outputs["Fac"], bump.inputs["Height"])
    tree.links.new(bump.outputs["Normal"], skin.inputs["Normal"])
    for number, seed in enumerate(SHEET["seeds"]):
        stone(seed, FIRST + number)
    kit.lights(sun=3.3, floor=False)
    seconds = 0.0
    for which in kit.PASSES:
        kit.light_pass(which)
        seconds += kit.render(None, None, f"{FRAMES}/{which}", SIZE, S["samples"], S["bounces"], 1, first=FIRST, last=LAST)
    return {"render": seconds}


for which in (*kit.PASSES, "cover"):      # an earlier run's pictures may not be read as this one's
    for old in (os.listdir(f"{FRAMES}/{which}") if os.path.isdir(f"{FRAMES}/{which}") else []):
        os.remove(f"{FRAMES}/{which}/{old}")
MAKERS = {"Puff": lambda: gas(puff, puff_dense, False), "Burst": lambda: gas(burst, burst_dense, True), "Wave": lambda: gas(wave, wave_dense, True), "Stones": stones}
measured = MAKERS[S["what"]]()
sides, rest = (kit.frames_of(f"{FRAMES}/{which}") for which in kit.PASSES)
if len(sides) != (SHEET["frames"] if SHEET["frames"] > 1 else SHEET["variants"]):
    raise SystemExit(f"{len(sides)} pictures were rendered, the table says otherwise")
# THE TWO PICTURES OF THE SHEET: right, up, left, down; and sky, coverage, heat.
if S["what"] in ("Puff", "Burst", "Wave"):
    cover = np.clip(kit.frames_of(f"{FRAMES}/cover")[..., 2], 0, 1)
    if len(cover) != len(sides):
        raise SystemExit(f"{NAME}: {len(cover)} pictures of the coverage for {len(sides)} of the lights")
else:
    # A surface's alpha is no noise: it is how much of the point the surface fills.
    cover = np.clip((sides[..., 3] + rest[..., 3]) / 2, 0, 1)
body = np.stack([rest[..., 1], cover, rest[..., 2], np.ones_like(cover)], -1)
sides = np.concatenate([sides[..., :3], rest[..., :1]], -1)
np.savez_compressed(f"{S['root']}/frames/{NAME}.npz", sides=sides.astype(np.float16), body=body.astype(np.float16))
os.makedirs(f"{S['root']}/versions", exist_ok=True)
kit.report(f"{S['root']}/versions", NAME, S, frames=int(len(sides)), largest=[round(float(sides[..., k].max()), 3) for k in range(4)] + [round(float(body[..., 0].max()), 3)],
           **{k: (round(v, 1) if isinstance(v, float) else v) for k, v in measured.items()})
