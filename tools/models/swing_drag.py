"""A weapon's swing as simulated matter: a blade on an arc drags smoke behind it. One run makes one sequence of pictures.

    python C:/Projects/Cataclysm/.claude/windows/blender_slot.py -b --factory-startup --python tools/models/swing_drag.py -- kind=war seed=1

It writes `<root>/frames/<kind>_<seed>.npz`: `sides` and `body` as the kit's frames are (`gas_kit.py`), `seconds` (the time of each picture after
the swing begins) and `width_m`. NOT ACCEPTED AS A BLADE'S STROKE (2026-12-31: gas noise is alike in all directions and a stroke is lines along its
path); KEPT FOR WHAT A BLADE DRAGS. Seeds 1 and 2 with these settings are the two runs of which `python tools/effect_sheets.py swing` makes the
sheet `Drag` (`tools/effect_sheet_table.py`): the ash a scythe mows off the floor. `C:/fx1_shots/kit_swing/README.md` says what each setting did. THE CAMERA LOOKS AT RIGHT ANGLES ONTO THE
PLANE OF THE CUT: the picture is for one sprite that lies in that plane. The blow goes toward the picture's top; the blade comes from the right
and leaves to the left.

WHAT IS SIMULATED. The outer part of a blade, `segments` short pieces side by side, turns about the shoulder (`PIVOT`) through `sweep` degrees in
`swing_s` seconds, slow at both ends and fast in the middle. Each piece gives off smoke that has the piece's own speed, more at the tip, in pulses
of its own, and the pieces nearer the hand begin later: so the stroke is thin where it began and thick where the blade is. The smoke then is only
air that moves: it rolls up behind the blade, runs on when the blade stops, and tears.

TIME. One frame of the simulation is `1 / frames_a_second` of the blow's time. Blender is told a tenth of that speed (`SLOW`), which is the same
flight and keeps its numbers in the range they are made for.
"""
import math
import os
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy  # noqa: E402
import gas_kit as kit  # noqa: E402
import numpy as np  # noqa: E402
from mathutils import Vector  # noqa: E402

SETTINGS = {
    "kind": "war", "seed": 1, "tag": "", "root": "C:/fx1_shots/kit_swing", "bake": True, "render": True,
    # THE PICTURES
    "pictures": 32, "first": 5, "step": 4, "frames_a_second": 400, "size": 512, "width_m": 3.0, "samples": 48, "bounces": 4, "albedo": 0.85,
    # THE SWING: the tip's radius, the degrees it turns through, the seconds it takes, where the blade's lit part begins
    "radius": 1.5, "sweep": 100.0, "swing_s": 0.08, "inner": 1.05, "segments": 10, "high": 0.12,
    # THE MATTER
    "cells": 176, "noise": 2, "noise_strength": 1.0, "vorticity": 0.1, "dissolve": 60, "thick": 26.0, "thin": 0.6, "eaten": 0.06, "carried": 0.13,
    "front_from_s": 0.025, "front_to_s": 0.3, "soft": 0.7, "cut": 0.8, "tongues": 0.25, "edge": 0.16,
    "pulse": 0.6, "stops": 0.18, "wobble": 0.09, "skin": 0.5, "heat": 0.0, "weight": 0.0,
}
S = kit.settings(SETTINGS)
SLOW = 10
NAME = f"{S['kind']}_{S['seed']}{S['tag']}"
LAST = S["first"] + (S["pictures"] - 1) * S["step"]
SWING = round(S["swing_s"] * S["frames_a_second"])          # the frames the blade moves in
CACHE, FRAMES = f"{S['root']}/cache/{NAME}", f"{S['root']}/frames/{NAME}"
PIVOT = Vector((0.0, -1.2, 1.0))
MIDDLE = Vector((-0.1, -0.15, 1.0))                          # what the camera looks at


SPAN = LAST - S["first"]
#: (frame, value): the floor that is taken away from the matter, and how much of the rest is left.
EATEN = [(1, 0.004), (SWING, 0.01), (SWING + int(SPAN * 0.25), S["eaten"] * 0.3), (SWING + int(SPAN * 0.65), S["eaten"]), (LAST, S["eaten"] * 1.6)]
#: THICK WHILE THE BLADE MOVES, one bright mass; thinner after it, so that its strands come apart; nothing at the end.
FADE = [(1, 1.0), (SWING - 4, 1.0), (SWING + int(SPAN * 0.2), S["thin"]), (S["first"] + int(SPAN * 0.72), S["thin"]), (LAST + S["step"], 0.0)]
#: IT IS EATEN FROM ITS TAIL: a front runs along the arc after the blade, 0 where the swing began and 1 where it ended. Behind the front the floor that
#: is taken away rises by `cut` over `soft` of the arc, so a strong strand reaches further back than a weak one: tongues of unequal length.
#: THE FRONT IS NO STRAIGHT LINE ACROSS THE STROKE: it is further on in some places than in others, by up to `tongues` of the arc, in three waves
#: across the blade (3, 5 and 8 to its width) that slant as they go along the arc. What it leaves standing is tongues of unequal length, and no
#: tongue runs beside another for long.
FRONT = [(1, -0.25), (round(S["front_from_s"] * S["frames_a_second"]) + 1, -0.25),
         (round(S["front_to_s"] * S["frames_a_second"]) + 1, 1.0 + S["soft"] + S["tongues"])]
BEGAN = math.radians(90 - S["sweep"] / 2)
_dice = kit.rng(2000 + S["seed"])
#: (waves across a metre of the blade, how far the wave slants over the whole arc, where it begins, its share)
WAVES = [(2 * math.pi * n / (S["radius"] - S["inner"]) * _dice.uniform(0.85, 1.15), _dice.uniform(1.5, 4.0) * _dice.choice((-1, 1)), _dice.uniform(0, 6.28), part)
         for n, part in ((3, 0.55), (5, 0.3), (8, 0.15))]


def turned(frame: float) -> float:
    """The blade's angle at a frame, in radians from the picture's right: slow, fast, slow."""
    u = min(max((frame - 1) / SWING, 0.0), 1.0)
    return math.radians(90 - S["sweep"] / 2 + S["sweep"] * u * u * (3 - 2 * u))


def simulate():
    kit.fresh_scene(LAST, S["frames_a_second"] // SLOW)
    dice = kit.rng(1000 + S["seed"])
    arm = bpy.data.objects.new("Arm", None)
    bpy.context.scene.collection.objects.link(arm)
    arm.location = PIVOT
    kit.key(arm, "rotation_euler", [(f, (0.0, 0.0, turned(f))) for f in range(1, SWING + 2)])
    # THE PIECES OF THE BLADE: unequal, with gaps between them, so that each leaves a strand of its own and no two strands are alike.
    edges = sorted(dice.uniform(0.0, 1.0) for _ in range(S["segments"] - 1))
    edges = [0.0, *edges, 1.0]
    for k in range(S["segments"]):
        low, top = (S["inner"] + (S["radius"] - S["inner"]) * e for e in edges[k:k + 2])
        long = max((top - low) * dice.uniform(0.45, 0.85), 0.02)
        bpy.ops.mesh.primitive_cube_add(size=1)
        piece = bpy.context.object
        piece.name, piece.scale = f"Piece{k}", (long, 0.02, S["high"] * dice.uniform(0.5, 1.0))
        bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
        piece.parent = arm
        at = (low + top) / 2
        # IT SHAKES ALONG THE BLADE, so that what it leaves is no ring drawn with a compass: a strand wanders in and out by `wobble`.
        kit.key(piece, "location", [(f, (at + dice.uniform(-1, 1) * S["wobble"], 0.0, dice.uniform(-1, 1) * S["high"] * 0.2)) for f in range(1, SWING + 2, 3)])
        piece.hide_render = True
        flow = kit.gas_from(piece, "SMOKE", SWING + 1, density=1.0, temperature=S["heat"], velocity_factor=S["carried"] * dice.uniform(0.4, 1.8), surface_distance=S["skin"], subframes=6)
        # EACH STRAND IS DRAGGED ALONG BY ITS OWN SHARE of the blade's speed, so they run on unequally far when the blade has stopped: tongues.
        # MORE AT THE TIP; the pieces nearer the hand begin later; each in pulses of its own that also stop; all of it less at the very beginning and end.
        share = (at - S["inner"]) / (S["radius"] - S["inner"])
        begins = 1 + SWING * 0.6 * dice.random() ** 1.5 * (1.0 - 0.5 * share)
        most = (0.5 + 0.5 * share) * dice.uniform(0.4, 1.0)
        ends = SWING + 1 - SWING * 0.3 * dice.random() ** 2
        pairs = []
        for f in range(1, SWING + 2, 2):
            ramp = min(max((f - begins) / (SWING * 0.15), 0.0), 1.0) * min(max((ends - f) / (SWING * 0.1), 0.0), 1.0)
            beat = 1.0 + dice.uniform(-1, 1) * S["pulse"]
            pairs.append((f, most * ramp * (0.0 if dice.random() < S["stops"] else max(beat, 0.05))))
        kit.key(flow, "density", pairs)
    box, gas = kit.gas_box((3.4, 2.0, 0.7), CACHE, LAST, S["cells"], S["noise"], floor=False, vorticity=S["vorticity"], alpha=S["weight"], beta=0.0,
                           use_dissolve_smoke=True, dissolve_speed=S["dissolve"], use_dissolve_smoke_log=True,
                           noise_strength=S["noise_strength"], noise_pos_scale=2.0, cfl_condition=4.0, timesteps_max=6)
    box.location = (MIDDLE.x, MIDDLE.y, 1.0)
    return box, gas, kit.bake(box)


def dense(v):
    """IT TEARS FROM ITS TAIL: a floor that rises is taken away, so what is thin goes first, and in the last quarter all of it thins to nothing."""
    eaten, fade = v.number(0.0, EATEN), v.number(1.0, FADE)
    place = v.tree.nodes.new("ShaderNodeNewGeometry")
    apart = v.tree.nodes.new("ShaderNodeSeparateXYZ")
    v.tree.links.new(place.outputs["Position"], apart.inputs[0])
    turn = v.math("ARCTAN2", v.math("SUBTRACT", apart.outputs["Y"], PIVOT.y), v.math("SUBTRACT", apart.outputs["X"], PIVOT.x))
    share = v.math("DIVIDE", v.math("SUBTRACT", turn, BEGAN), math.radians(S["sweep"]))
    x, y = v.math("SUBTRACT", apart.outputs["X"], PIVOT.x), v.math("SUBTRACT", apart.outputs["Y"], PIVOT.y)
    far = v.math("SQRT", v.math("ADD", v.math("MULTIPLY", x, x), v.math("MULTIPLY", y, y)))
    ahead = 0.0
    for across, slants, begins, part in WAVES:
        wave = v.math("SINE", v.math("ADD", v.math("MULTIPLY_ADD", far, across, begins), v.math("MULTIPLY", share, slants)))
        ahead = v.math("MULTIPLY_ADD", wave, part * S["tongues"], ahead)
    behind = v.math("MINIMUM", 1.0, v.math("MAXIMUM", 0.0, v.math("DIVIDE", v.math("SUBTRACT", v.math("ADD", v.number(0.0, FRONT), ahead), share), S["soft"])))
    eaten = v.math("ADD", eaten, v.math("MULTIPLY", v.math("MULTIPLY", behind, behind), S["cut"]))
    return v.math("MULTIPLY", v.math("MAXIMUM", 0, v.math("SUBTRACT", v.grid("density"), eaten)), v.math("MULTIPLY", fade, S["thick"]))


#: THE BRIGHT LEADING EDGE: (frame, how far the blade has come, 0 to 1) and (frame, how strong the edge is). What lies within `edge` of the arc
#: behind the blade is fresh, and gone two to three pictures after the blade has stopped.
BLADE = [(f, min(max((f - 1) / SWING, 0.0), 1.0) ** 2 * (3 - 2 * min(max((f - 1) / SWING, 0.0), 1.0))) for f in range(1, SWING + 2)]
EDGE = [(1, 1.0), (SWING, 1.0), (SWING + round(0.025 * S["frames_a_second"]), 0.0)]


def look(glows: bool):
    """The matter, and in the third number of the second picture (`gas_kit`: heat) how FRESH it is: the bright edge right behind the blade."""
    v = kit.Volume("Matter")
    d = dense(v)
    place = v.tree.nodes.new("ShaderNodeNewGeometry")
    apart = v.tree.nodes.new("ShaderNodeSeparateXYZ")
    v.tree.links.new(place.outputs["Position"], apart.inputs[0])
    turn = v.math("ARCTAN2", v.math("SUBTRACT", apart.outputs["Y"], PIVOT.y), v.math("SUBTRACT", apart.outputs["X"], PIVOT.x))
    share = v.math("DIVIDE", v.math("SUBTRACT", turn, BEGAN), math.radians(S["sweep"]))
    behind = v.math("DIVIDE", v.math("SUBTRACT", v.number(0.0, BLADE), share), S["edge"])
    fresh = v.math("MULTIPLY", v.math("MAXIMUM", 0.0, v.math("SUBTRACT", 1.0, v.math("MAXIMUM", 0.0, behind))), v.number(1.0, EDGE))
    scatter, absorb = v.math("MULTIPLY", d, S["albedo"]), v.math("MULTIPLY", d, 1.0 - S["albedo"])
    # ONLY IN THE SECOND PICTURE: in the first, blue is the light from the left, and a glow would be taken for it.
    glow = v.vector(0.0, 0.0, v.math("MULTIPLY", d, v.math("MULTIPLY", fresh, fresh))) if glows else None
    v.set(scatter=v.vector(scatter, scatter, scatter), absorb=v.vector(absorb, absorb, absorb), glow=glow)
    return v.material


def camera():
    """Straight onto the plane of the cut, without perspective."""
    scene = bpy.context.scene
    eye = bpy.data.objects.new("Camera", bpy.data.cameras.new("Camera"))
    scene.collection.objects.link(eye)
    eye.data.type, eye.data.ortho_scale = "ORTHO", S["width_m"]
    eye.rotation_euler = (0, 0, 0)
    eye.location = MIDDLE + Vector((0, 0, 10))
    eye.data.clip_end = 30
    scene.camera = eye


if S["bake"]:
    box, grid, simulated = simulate()
else:
    (box, grid), simulated = kit.reopen(CACHE), 0.0
if not S["render"]:
    # WITHOUT THE GRAPHICS CARD (a run of `blender_slot.py --geometry`, which does not pause while a game runs): how much matter lies behind each
    # point of the picture, read out of the simulation's own files. `swing_look.py` draws it evenly lit; it is a look at the SHAPE and no picture.
    import openvdb
    folder = "noise" if S["noise"] > 1 else "data"
    grid_name = "density_noise" if S["noise"] > 1 else "density"
    columns, size, seen = [], 0, {}
    for number in range(S["first"], LAST + 1, S["step"]):
        file = f"{CACHE}/{folder}/fluid_{folder}_{number:04d}.vdb"
        names = [g.name for g in openvdb.readAllGridMetadata(file)]
        vdb = openvdb.read(file, grid_name if grid_name in names else "density")
        step = vdb.transform.voxelSize()[0]
        size = size or int(S["width_m"] / step)                 # one point of the picture is about one cell of the simulation
        picture, hits = np.zeros((size, size), np.float32), np.zeros((size, size), np.float32)
        if vdb.activeVoxelCount():
            low, top = vdb.evalActiveVoxelBoundingBox()
            shape = [top[k] - low[k] + 1 for k in range(3)]
            cells = np.zeros(shape, np.float32)
            vdb.copyToArray(cells, ijk=low)
            # AS THE MATERIAL DOES: the floor is taken away from each cell, the rest is thinned, and what lies behind a point adds up.
            corner = [a + b - c / 2 for a, b, c in zip(vdb.transform.indexToWorld(low), box.location, box.dimensions, strict=True)]   # the file counts from the box's corner
            share = (np.arctan2((corner[1] + step * np.arange(shape[1]))[None, :] - PIVOT.y, (corner[0] + step * np.arange(shape[0]))[:, None] - PIVOT.x) - BEGAN) / math.radians(S["sweep"])
            far = np.hypot((corner[1] + step * np.arange(shape[1]))[None, :] - PIVOT.y, (corner[0] + step * np.arange(shape[0]))[:, None] - PIVOT.x)
            ahead = sum(np.sin(far * across + begins + share * slants) * part * S["tongues"] for across, slants, begins, part in WAVES)
            behind = np.clip((np.interp(number, *zip(*FRONT, strict=True)) + ahead - share) / S["soft"], 0.0, 1.0)
            floor = np.interp(number, *zip(*EATEN, strict=True)) + behind * behind * S["cut"]
            cells = np.maximum(cells - floor[:, :, None], 0.0) * np.interp(number, *zip(*FADE, strict=True)) * S["thick"]
            flat = cells.sum(2) * vdb.transform.voxelSize()[2]
            seen = {"names": names, "step": step, "corner": list(corner), "far": list(vdb.transform.indexToWorld(top))}
            # A cell's place, and from there its point in the camera's picture (x to the right, y up, looked at from +z).
            xs = ((corner[0] + step * np.arange(shape[0]) - (MIDDLE.x - S["width_m"] / 2)) / S["width_m"] * size).astype(int)
            ys = ((MIDDLE.y + S["width_m"] / 2 - (corner[1] + step * np.arange(shape[1]))) / S["width_m"] * size).astype(int)
            ok_x, ok_y = (xs >= 0) & (xs < size), (ys >= 0) & (ys < size)
            where = (ys[ok_y][None, :], xs[ok_x][:, None])
            np.add.at(picture, where, flat[ok_x][:, ok_y])
            np.add.at(hits, where, 1.0)
        columns.append(picture / np.maximum(hits, 1.0))
    times = np.array([(S["first"] + k * S["step"] - 1) / S["frames_a_second"] for k in range(S["pictures"])])
    np.savez_compressed(f"{S['root']}/frames/{NAME}_columns.npz", depth=np.stack(columns), seconds=times, width_m=S["width_m"])
    kit.report(f"{S['root']}/versions", NAME + "_columns", S, simulate=round(simulated, 1), cells=list(grid.domain_resolution), seen=seen,
               most=[round(float(c.max()), 3) for c in columns])
    sys.exit(0)
for which in (*kit.PASSES, "cover"):
    for old in (os.listdir(f"{FRAMES}/{which}") if os.path.isdir(f"{FRAMES}/{which}") else []):
        os.remove(f"{FRAMES}/{which}/{old}")
camera()
kit.lights(sun=10.0, floor=False, lies=True)   # the sheet lies level in the plane of the cut: its suns stand round the upright
seconds = 0.0
for which in kit.PASSES:
    kit.light_pass(which)
    seconds += kit.render(box, look(which == "rest"), f"{FRAMES}/{which}", S["size"], S["samples"], S["bounces"], S["step"], first=S["first"], last=LAST)
kit.lights_off()
seconds += kit.render(box, kit.coverage_material(dense), f"{FRAMES}/cover", S["size"], S["samples"], 0, S["step"], first=S["first"], last=LAST)
sides, rest = (kit.frames_of(f"{FRAMES}/{which}") for which in kit.PASSES)
cover = np.clip(kit.frames_of(f"{FRAMES}/cover")[..., 2], 0, 1)
body = np.stack([rest[..., 1], cover, rest[..., 2], np.ones_like(cover)], -1)
sides = np.concatenate([sides[..., :3], rest[..., :1]], -1)
times = np.array([(S["first"] + k * S["step"] - 1) / S["frames_a_second"] for k in range(S["pictures"])])
np.savez_compressed(f"{S['root']}/frames/{NAME}.npz", sides=sides.astype(np.float16), body=body.astype(np.float16), seconds=times, width_m=S["width_m"],
                    blade=np.array([turned(S["first"] + k * S["step"]) for k in range(S["pictures"])]))
kit.report(f"{S['root']}/versions", NAME, S, frames=int(len(sides)), simulate=round(simulated, 1), render=round(seconds, 1), cells=list(grid.domain_resolution),
           largest=[round(float(sides[..., k].max()), 3) for k in range(4)], covers=[round(float(cover[k].mean()), 4) for k in range(len(cover))])
