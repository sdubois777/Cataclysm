"""The blood of a blow as a simulated liquid: one sequence of pictures from Blender's own liquid simulation (Mantaflow).

    python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/blood_liquid.py -- kind=blunt seed=1
    python tools/effect_sheets.py liquid C:/fx1_shots/kit_blood/frames blunt_1 blunt_2      # torn, and laid down as the frames of the sheet `Blood`
    python tools/effect_sheets.py pack Blood

THE GAME WEARS THE KIND `blunt`, seeds 1 and 2, for every blow (the coordinating session, 2026-12-31): the two of `cut` read as a flat torn rag.

One run makes one sequence and writes `<root>/frames/<kind>_<seed>.npz`:
    sides   pictures x height x width x 4: lit from the picture's right, from above, from its left, from below
    body    pictures x height x width x 4: lit by the open sky, the coverage, heat (0), the THICKNESS
    seconds the time of each picture after the blow
The first three of `body` and all of `sides` are what the kit's sheets hold (`gas_kit.py`, `effect_sheet_table.py`); the lights are
already multiplied by the coverage. THE THICKNESS is 1 - exp(-centimetres of liquid on the line of sight / `thick_cm`), so 0 is none
and 0.63 is `thick_cm`; the game makes thin places brighter and clearer with it.

WHAT IS SIMULATED. Small balls of liquid stand close together where the blow opens the body, each with a speed of its own, 8 to 25 m/s,
and neighbours alike: the liquid between a fast ball and a slow one is pulled into a skin, the skin thins, tears, and what is left are
strings and drops. Nothing of that is written by hand; the hand only says where the balls stand and how fast each is.

TWO THINGS ARE NOT THE SIMULATION'S, and both are exact for a liquid that flies free:
    THE AIR'S BRAKE. A brake that takes the same share of every speed only changes WHEN each state of the flight is reached. So the
    liquid is simulated unbraked, in steps of `step_ms` thousandths of a second, and `pictures()` chooses which steps are shown: quickly at
    first and ever slower, through the lengths the game asks for (`long_early` at `at_early`, `long_mid` at `at_mid`).
    THE FALL. Gravity moves every part of a free liquid by the same way, so it is the camera that rises (`fall_m`).
    THE ROOT LETS GO. A speed that all of it shares changes no shape either, so the camera also sets where the liquid's hind end is:
    it begins `root_at_m` from the picture's left edge, at half its height (THAT IS WHERE THE BLOW HITS), and has gone `root_goes_m`
    from there in the end, most of it in the first twentieth of a second (`root_s`).
The simulation runs ten times slower than the blow (speeds a tenth, steps ten times as long), which is the same flight, and keeps
Blender's numbers in the range they are made for.

UNITS: metres. The picture's right is +X; the game's camera looks 60 degrees down, and the liquid is thrown in the picture's plane.
"""
import json
import math
import os
import shutil
import sys
import time

sys.dont_write_bytecode = True                       # the kit is read where it lies and nothing is written beside it
HERE = os.path.dirname(os.path.abspath(__file__))
KIT = HERE if os.path.exists(os.path.join(HERE, "gas_kit.py")) else os.environ.get("CATACLYSM_EFFECT_KIT", "C:/sg4k/tools/models")
sys.path[:0] = [KIT, os.path.dirname(KIT)]
import bmesh  # noqa: E402
import bpy  # noqa: E402
import gas_kit as kit  # noqa: E402
import numpy as np  # noqa: E402
from mathutils import Vector  # noqa: E402

SETTINGS = {
    "kind": "cut", "seed": 1, "tag": "", "root": "C:/fx1_shots/kit_blood", "step": "all",        # step: all, bake, render
    # THE PICTURES
    "pictures": 32, "first_s": 0.02, "last_s": 0.6, "size": 512, "width_m": 3.2, "samples": 32, "bounces": 3, "rough": 0.15, "thick_cm": 4.0,
    "long_early": 1.0, "at_early": 0.03, "long_mid": 1.75, "at_mid": 0.12, "brake": 0.045, "late_brake": 0.03, "flies_on": 56.0, "fall_m": 0.3, "root_at_m": 0.12, "root_goes_m": 0.45, "root_s": 0.045, "blur": 0.0,
    # THE SIMULATION
    "cells": 272, "step_ms": 0.5, "steps": 232, "tension": 0.0, "viscosity": 0.0, "flip": 0.97, "band": 3.0, "sampling": 2, "cfl": 2.0,
    "mesh": 2, "mesh_radius": 2.0, "smooth": (1, 1), "concave": (0.4, 3.5), "soften": 2, "deep_m": 0.5, "high_m": 1.5,
    # THE THROW
    "balls": 90, "ball_cm": (2.2, 3.1), "drops": 22, "drop_cm": (1.2, 2.0), "slow": 3.0, "fast": 25.0, "fan": 10.0, "mouth_m": 0.4, "thick_m": 0.07, "behind": 0.12, "edges": 0.3, "press": 0.3, "sideways": 8.0, "shake": 0.1,
}
#: What a kind has of its own. THE BLUNT HIT'S THROW IS THE ONE THE COORDINATOR ACCEPTED (2026-12-30, `versions/try4_blunt.jpg`).
OWN = {"cut": {}, "blunt": {"sideways": 6.0, "drops": 14, "drop_cm": (1.3, 2.3)}}
KIND = next((w.split("=", 1)[1] for w in sys.argv if w.startswith("kind=")), SETTINGS["kind"])
S = kit.settings(SETTINGS | OWN[KIND])
NAME = f"{S['kind']}_{S['seed']}{S['tag']}"
CACHE, FRAMES, VERSIONS = f"{S['root']}/cache/{NAME}", f"{S['root']}/frames/{NAME}", f"{S['root']}/versions"
SLOWER = 0.1                                         # the simulation's own clock: it runs ten times slower than the blow,
STEPS_A_SECOND = round(1000 * SLOWER / S["step_ms"])  # and one of its steps is `step_ms` thousandths of a second of the blow
MIDDLE = Vector((0.0, 0.0, 1.0))
RIGHT, UP = Vector((1.0, 0.0, 0.0)), Vector((0.0, math.cos(kit.CAMERA_LEAN), math.sin(kit.CAMERA_LEAN)))
NEAR = RIGHT.cross(UP)                               # toward the camera


def in_the_picture(right: float, up: float, near: float = 0.0) -> Vector:
    return MIDDLE + RIGHT * right + UP * up + NEAR * near


def wave(dice, low: float, high: float, turns=(1.3, 3.1, 6.7), shares=(0.55, 0.3, 0.15)):
    """A number that near places share: smooth along `a`, between `low` and `high`, and no two seeds alike."""
    starts = dice.uniform(0, 2 * math.pi, len(turns))

    def at(a):
        swing = sum(share * np.sin(turn * a + start) for turn, start, share in zip(turns, starts, shares, strict=True))
        return low + (high - low) * np.clip(0.5 + 0.62 * swing, 0.0, 1.0)
    return at


# WHERE THE BALLS STAND AND HOW FAST EACH IS ----------------------------------------------------------------------------------------


def thrown(right, up, near, fast, turn, squeeze):
    """Places and speeds of the balls. ONE BODY CANNOT GROW: liquid keeps its volume, and a lump whose parts fly apart in the picture's
    plane stays a lump (the solver takes those differences away) unless it is pressed flat at the same rate. So each ball also flies
    toward the middle of the lump's depth, at `squeeze` a second times its distance from it: that is the blow that presses the liquid
    out into a sheet."""
    where = [in_the_picture(r, u, n) for r, u, n in zip(right, up, near, strict=True)]
    speeds = [(RIGHT * math.cos(t) + UP * math.sin(t)) * f - NEAR * (s * n) for t, f, s, n in zip(turn, fast, squeeze, near, strict=True)]
    return where, speeds


def single_drops(dice, right, up, fast, turn):
    """A FEW DROPS OF THEIR OWN, small balls that touch nothing: each keeps its speed and its shape and flies beside the body or ahead of it."""
    near = dice.normal(0, 0.03, len(right))
    return thrown(right, up, near, fast * dice.uniform(0.65, 1.05, len(right)), turn + dice.normal(0, 0.07, len(right)), np.zeros(len(right)))


def cut(dice):
    """A CUT: the balls stand along the blade's path, a bent line across the throw, the fastest in front and slower ones behind them."""
    count, left, deep, half = S["balls"], -S["width_m"] / 2 + 0.3, 0.22, S["mouth_m"] / 2
    along, behind, near = dice.uniform(-1, 1, count), dice.uniform(0, 1, count) ** 1.3, dice.uniform(-1, 1, count) * S["thick_m"] / 2
    speed, lean = wave(dice, S["fast"] * 0.5, S["fast"]), wave(dice, -0.25, 0.25, (2.1, 5.3), (0.7, 0.3))
    skew = dice.uniform(-0.2, 0.2)
    # THE ONES BEHIND ARE SLOWER, down to `behind` of the front's speed and never under `slow`: that difference is the sheet's length.
    front = speed(along) * (1 - S["edges"] * along ** 2)          # the path's two ends throw less far than its middle
    fast = np.maximum(front * (1 - (1 - S["behind"]) * behind) * (1 + dice.normal(0, S["shake"], count)), S["slow"])
    turn = np.radians(S["fan"]) * (along + lean(along) + skew) + dice.normal(0, 0.02, count)
    squeeze = S["press"] * front * ((1 - S["behind"]) / deep + math.radians(S["fan"]) / half)
    body = thrown(left - 0.07 * along ** 2 - deep * behind, along * half + 0.05 * skew, near, fast, turn, squeeze)
    a = dice.uniform(-1, 1, S["drops"])
    drops = single_drops(dice, left - 0.07 * a ** 2 + dice.uniform(0.08, 0.2, len(a)), a * half * 1.5, speed(a) * (1 - S["edges"] * a ** 2),
                         np.radians(S["fan"]) * 1.6 * (a + skew))
    return body[0] + drops[0], body[1] + drops[1]


def blunt(dice):
    """A BLUNT HIT: a lump that bursts to all sides of the picture, far to the picture's right and little to the others, with a gap or two
    where nothing goes. How far a side throws is a smooth, uneven line round the middle, and no crown of even points."""
    count, middle, lump = S["balls"], -S["width_m"] / 2 + 0.75, 0.13
    reach, gaps = wave(dice, 0.55, 1.0, (2.0, 3.0, 5.0), (0.45, 0.35, 0.2)), dice.uniform(0.6, 2 * math.pi - 0.6, 2)
    round_it, from_middle = [], []
    while len(round_it) < count:
        turn = dice.uniform(-math.pi, math.pi)
        if min(abs((turn - gap + math.pi) % (2 * math.pi) - math.pi) for gap in gaps) < 0.3:
            continue                                                                    # a gap: nothing is thrown there
        # MORE TO THE RIGHT: a side is the likelier the nearer it is to the throw.
        if dice.uniform() < 0.2 + 0.8 * math.cos(turn / 2) ** 6:
            round_it.append(turn)
            from_middle.append(math.sqrt(dice.uniform(0.03, 1.0)))
    round_it, from_middle = np.array(round_it), np.array(from_middle)
    ahead = np.cos(round_it / 2) ** 2                                                  # 1 along the throw, 0 against it
    side = np.maximum((0.08 + 0.92 * ahead ** S["sideways"]) * S["fast"] * reach(round_it), S["slow"] * 0.5)
    fast = side * (0.3 + 0.7 * from_middle) * (1 + dice.normal(0, S["shake"], count))
    near = dice.uniform(-1, 1, count) * S["thick_m"] / 2
    squeeze = side * (0.7 + (0.3 + 0.7 * from_middle) / from_middle) / lump
    body = thrown(middle + lump * from_middle * np.cos(round_it), lump * from_middle * np.sin(round_it), near, fast, round_it, squeeze)
    a, far = dice.choice(round_it, S["drops"]) + dice.normal(0, 0.15, S["drops"]), lump * dice.uniform(1.6, 2.4, S["drops"])
    drops = single_drops(dice, middle + far * np.cos(a), far * np.sin(a), np.maximum((0.08 + 0.92 * np.cos(a / 2) ** (2 * S["sideways"])) * S["fast"] * reach(a), S["slow"]), a)
    return body[0] + drops[0], body[1] + drops[1]


KINDS = {"cut": cut, "blunt": blunt}


def ball(number: int, at: Vector, radius: float, speed: Vector):
    """One ball of liquid that is there at the first step and flies with `speed` (metres a second of the blow)."""
    shape = bmesh.new()
    bmesh.ops.create_icosphere(shape, subdivisions=2, radius=radius)
    mesh = bpy.data.meshes.new(f"ball{number}")
    shape.to_mesh(mesh)
    shape.free()
    thing = bpy.data.objects.new(f"ball{number}", mesh)
    thing.location = at
    bpy.context.scene.collection.objects.link(thing)
    thing.hide_render = True
    flow = thing.modifiers.new("Fluid", "FLUID")
    flow.fluid_type = "FLOW"
    flow = flow.flow_settings
    flow.flow_type, flow.flow_behavior = "LIQUID", "GEOMETRY"
    flow.use_initial_velocity, flow.velocity_factor, flow.velocity_normal = True, 0.0, 0.0
    flow.velocity_coord = speed * SLOWER
    flow.surface_distance = 0.5


def liquid_box():
    """The box the liquid flies in: open on every side, without gravity, as wide as the picture and as deep as the throw needs."""
    lean = kit.CAMERA_LEAN
    size = (S["width_m"], S["high_m"] * math.cos(lean) + S["deep_m"] * math.sin(lean), S["high_m"] * math.sin(lean) + S["deep_m"] * math.cos(lean))
    bpy.ops.mesh.primitive_cube_add(size=1, location=MIDDLE)
    box = bpy.context.object
    box.name, box.scale = "LiquidBox", size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    fluid = box.modifiers.new("Fluid", "FLUID")
    fluid.fluid_type = "DOMAIN"
    liquid = fluid.domain_settings
    liquid.domain_type, liquid.resolution_max = "LIQUID", S["cells"]
    for side in ("top", "bottom", "front", "back", "left", "right"):
        setattr(liquid, f"use_collision_border_{side}", False)
    bpy.context.scene.use_gravity = False
    liquid.gravity = (0.0, 0.0, 0.0)
    liquid.cache_directory, liquid.cache_type = CACHE, "ALL"
    liquid.cache_frame_start, liquid.cache_frame_end = 1, S["steps"]
    liquid.simulation_method, liquid.flip_ratio = "FLIP", S["flip"]
    liquid.particle_band_width, liquid.particle_number = S["band"], S["sampling"]
    liquid.use_adaptive_timesteps, liquid.cfl_condition, liquid.timesteps_max = True, S["cfl"], 16
    liquid.use_diffusion = S["tension"] > 0 or S["viscosity"] > 0
    if S["tension"] > 0:
        liquid.surface_tension = S["tension"]
    if S["viscosity"] > 0:
        liquid.use_viscosity, liquid.viscosity_value = True, S["viscosity"]
    # THE SKIN, finer than the simulation.
    liquid.use_mesh, liquid.mesh_scale, liquid.mesh_generator = True, S["mesh"], "IMPROVED"
    liquid.mesh_particle_radius = S["mesh_radius"]
    liquid.mesh_smoothen_pos, liquid.mesh_smoothen_neg = S["smooth"]
    liquid.mesh_concave_upper, liquid.mesh_concave_lower = S["concave"][1], S["concave"][0]
    liquid.use_speed_vectors = S["blur"] > 0
    return box, liquid


def simulate() -> dict:
    kit.fresh_scene(S["steps"], STEPS_A_SECOND)
    dice = np.random.default_rng(S["seed"])
    where, speeds = KINDS[S["kind"]](dice)
    radii = np.concatenate([dice.uniform(*S["ball_cm"], S["balls"]), dice.uniform(*S["drop_cm"], S["drops"])]) / 100
    for number, (at, radius, speed) in enumerate(zip(where, radii, speeds, strict=True)):
        ball(number, at, radius, speed)
    box, liquid = liquid_box()
    if os.path.isdir(CACHE):
        shutil.rmtree(CACHE)
    seconds = kit.bake(box)
    return {"simulate": round(seconds, 1), "cells": list(liquid.domain_resolution), "litres": round(float((4 / 3 * math.pi * radii ** 3).sum() * 1000), 1),
            "cache_mb": round(kit.folder_size_mb(CACHE))}


# WHICH STEPS ARE SHOWN ---------------------------------------------------------------------------------------------------------------


def spans(box) -> list:
    """How long (along the throw) and how wide (across it) the liquid is at each step, in metres: the span of 98% of its skin's corners."""
    found = []
    for step in range(1, S["steps"] + 1):
        bpy.context.scene.frame_set(step)
        skin = box.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
        corners = np.empty(len(skin.vertices) * 3, np.float32)
        skin.vertices.foreach_get("co", corners)
        corners = corners.reshape(-1, 3) - np.array(MIDDLE)
        if len(corners) < 50:
            found.append((0.0, 0.0, 0, 0.0))
            continue
        long, wide = (np.subtract(*np.percentile(corners @ np.array(way), (99, 1))) for way in (RIGHT, UP))
        found.append((round(float(long), 3), round(float(wide), 3), len(corners), round(float(np.percentile(corners @ np.array(RIGHT), 99)), 3)))
    return found


def pictures(found: list) -> tuple[list, list]:
    """The step of each picture and its time. Until `at_mid` the steps run s(t) = a (1 - exp(-t / brake)) + c t, with `a` and `c` set so
    that the liquid is `long_early` long at `at_early` and `long_mid` at `at_mid`. After that the speed it then has falls, with
    `late_brake`, to the rest that is kept: `flies_on` steps a second, so that it flies on and no two pictures show one step."""
    long = [f[0] for f in found]
    reached = [next((step for step, is_long in enumerate(long, 1) if is_long >= goal), len(long)) for goal in (S["long_early"], S["long_mid"])]
    e1, e2 = (1 - math.exp(-t / S["brake"]) for t in (S["at_early"], S["at_mid"]))
    c = max((reached[1] * e1 - reached[0] * e2) / (S["at_mid"] * e1 - S["at_early"] * e2), S["flies_on"])
    a = (reached[1] - c * S["at_mid"]) / e2
    more = a / S["brake"] * math.exp(-S["at_mid"] / S["brake"]) + c - S["flies_on"]       # the speed above the rest, at `at_mid`

    def step_at(t: float) -> float:
        if t <= S["at_mid"]:
            return a * (1 - math.exp(-t / S["brake"])) + c * t
        late = t - S["at_mid"]
        return reached[1] + S["flies_on"] * late + more * S["late_brake"] * (1 - math.exp(-late / S["late_brake"]))
    times = [S["first_s"] + k * (S["last_s"] - S["first_s"]) / (S["pictures"] - 1) for k in range(S["pictures"])]
    steps = []
    for t in times:
        steps.append(min(max(round(step_at(t)), steps[-1] + 1 if steps else 2), S["steps"] - (len(times) - 1 - len(steps))))
    return steps, times


# THE PICTURES ------------------------------------------------------------------------------------------------------------------------


def wet_look():
    wet = bpy.data.materials.new("Blood")
    skin = wet.node_tree.nodes["Principled BSDF"]
    skin.inputs["Base Color"].default_value, skin.inputs["Roughness"].default_value = (1, 1, 1, 1), S["rough"]
    return wet


def thickness_look():
    """Liquid that glows as much as it swallows, with every light off: the picture is then 1 - exp(-way through the liquid / `thick_cm`)."""
    look = kit.Volume("Thickness")
    much = 100.0 / S["thick_cm"]
    look.set(absorb=look.vector(much, much, much), glow=look.vector(much, much, much))
    return look.material


def render(box, steps: list, times: list, found: list) -> float:
    for which in (*kit.PASSES, "thick"):          # an earlier run's pictures may not be read as this one's
        if os.path.isdir(f"{FRAMES}/{which}"):
            shutil.rmtree(f"{FRAMES}/{which}")
    eye = kit.camera(S["width_m"], MIDDLE)
    kit.lights(sun=3.3, floor=False)
    if S["soften"]:
        soft = box.modifiers.new("Soften", "SMOOTH")
        soft.factor, soft.iterations = 0.5, S["soften"]
    home, seconds = eye.location.copy(), 0.0
    looks = {"sides": wet_look(), "rest": None, "thick": thickness_look()}
    looks["rest"] = looks["sides"]
    for which, look in looks.items():
        if which == "thick":
            kit.lights_off()
        else:
            kit.light_pass(which)
        for step, t in zip(steps, times, strict=True):
            # THE FALL: all of it falls alike, so the camera rises instead; the way grows with the square of the time.
            # THE ROOT: the liquid's hind end is where the order wants it, whatever the simulation's own place for it.
            hind = found[step - 1][3] - found[step - 1][0]
            root = S["root_at_m"] + S["root_goes_m"] * (1 - math.exp(-t / S["root_s"]))
            eye.location = home + UP * (S["fall_m"] * (t / S["last_s"]) ** 2) + RIGHT * (hind + S["width_m"] / 2 - root)
            samples, bounces = (16, 0) if which == "thick" else (S["samples"], S["bounces"])
            seconds += kit.render(box, look, f"{FRAMES}/{which}", S["size"], samples, bounces, 1, first=step, last=step, blur=S["blur"])
    return seconds


def main():
    measured = {}
    if S["step"] in ("all", "bake"):
        measured = simulate()
    else:
        bpy.ops.wm.open_mainfile(filepath=os.path.join(CACHE, "baked.blend"))
    box = bpy.data.objects["LiquidBox"]
    began = time.monotonic()
    found = spans(box)
    steps, times = pictures(found)
    measured |= {"measure": round(time.monotonic() - began, 1), "steps": steps, "long": [found[s - 1][0] for s in steps], "wide": [found[s - 1][1] for s in steps]}
    os.makedirs(VERSIONS, exist_ok=True)
    with open(f"{VERSIONS}/{NAME}_spans.json", "w", encoding="utf-8") as out:
        json.dump(found, out)
    if S["step"] in ("all", "render"):
        measured["render"] = round(render(box, steps, times, found), 1)
        sides, rest, thick = (kit.frames_of(f"{FRAMES}/{which}") for which in (*kit.PASSES, "thick"))
        # A surface's alpha is no noise: it is how much of the point the surface fills.
        cover = np.clip((sides[..., 3] + rest[..., 3]) / 2, 0, 1)
        body = np.stack([rest[..., 1], cover, np.zeros_like(cover), np.clip(thick[..., 0], 0, 1) * (cover > 0)], -1)
        sides = np.concatenate([sides[..., :3], rest[..., :1]], -1)
        np.savez_compressed(f"{S['root']}/frames/{NAME}.npz", sides=sides.astype(np.float16), body=body.astype(np.float16), seconds=np.array(times, np.float32),
                            width_m=np.float32(S["width_m"]))
        measured["largest"] = [round(float(v), 3) for v in (*sides.max((0, 1, 2)), body[..., 0].max(), body[..., 3].max())]
    kit.report(VERSIONS, NAME, S, **measured)


main()
