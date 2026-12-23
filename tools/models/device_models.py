"""The iron jaw and the lantern staff in Blender: their pictures, a look at them, and one file for each part.

    blender --background --factory-startup -t 4 --python device_models.py -- pictures|look|export <folder> [<part> ...]

The shapes are in `device_shapes.py`. `pictures` writes `device_colour.png`, `device_normal.png` (Unreal's way round) and
`device_rough_shade_glow.png`; the blue of the last says where the skill's own light comes out. `export` also writes `device_parts.json`:
where each part hangs and how it is turned while the device waits and while it works, in Unreal's directions.
"""

from __future__ import annotations

import json
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import device_shapes as shapes  # noqa: E402
import numpy as np  # noqa: E402
import skill_models as shared  # noqa: E402

bpy = kit.bpy


def ember_stuff():
    n = kit.Nodes("fine_embers")
    ash = n.mix((0.012, 0.010, 0.010), (0.085, 0.075, 0.068), n.math("MULTIPLY", n.layer("rim"), n.fit(n.noise(0.7, 5), 0.35, 0.65)))
    n.set(Base_Color=n.mix((0.010, 0.006, 0.005), ash, n.layer("open")), Roughness=0.9, Emission_Color=(1, 1, 1), Emission_Strength=n.layer("throat"))
    n.set(Normal=n.bump(n.noise(0.5, 5), 0.04))
    return n.material


def wood():
    """Old dark wood, grey where it is worn."""
    n = kit.Nodes("fine_wood")
    fine, wide = n.noise(0.5, 6, 0.65, (0.15, 1, 1)), n.noise(9, 4)
    colour = n.mix((0.030, 0.019, 0.013), (0.085, 0.056, 0.037), n.fit(wide, 0.34, 0.66))
    colour = n.mix(colour, (0.150, 0.120, 0.092), n.math("MULTIPLY", n.layer("rim"), n.fit(fine, 0.35, 0.65, 0.15, 0.75)))
    n.set(Base_Color=n.mix((0.006, 0.004, 0.003), colour, n.fit(n.layer("open"), 0.1, 0.8)), Roughness=n.fit(fine, 0.3, 0.7, 0.62, 0.86), Emission_Strength=0.0, Normal=n.bump(fine, 0.06))
    return n.material


def pairs():
    for of, fine, stuff, reach in (("iron", shapes.fine_iron, shared.grip, 0.45), ("wood", shapes.fine_wood, wood, 1.3), ("leather", shapes.fine_leather, shared.grip, 0.25)):
        yield of, fine(), stuff(), shapes.straight_skin(of), reach
    import death_models

    yield "bone", shapes.fine_splinter(), death_models.old_bone(there=False), shapes.straight_skin("bone"), 0.25
    yield "embers", shapes.fine_embers(), ember_stuff(), shapes.embers_skin(), 1.6


def worn(folder, light=(1.0, 0.36, 0.07)):
    return shared.worn(folder, 5.0, 0.0, "device", light)


def put(names, material, place, turn, works):
    """A whole device out of its parts, as the game puts it together."""
    made = []
    for name in names:
        make, at, waits, busy = shapes.PARTS[name]
        thing = shared.light_thing(name, make())
        thing.data.materials.append(material)
        whole = kit.Matrix.Translation(place) @ kit.Matrix.Rotation(np.radians(turn), 4, "Z") @ kit.Matrix.Translation(at)
        for degrees, axis in zip(busy if works else waits, "XYZ", strict=True):
            whole = whole @ kit.Matrix.Rotation(np.radians(degrees), 4, axis)
        thing.matrix_world = whole
        made.append(thing)
    return made


def of(device):
    return [name for name in shapes.PARTS if name.startswith(device)]


def look(folder):
    for floor in ("dark", "light"):
        shared.stage(floor == "light")
        material = worn(folder)
        for x, works in ((-250, False), (-130, True)):
            put(of("IronJaw"), material, (x, -30, 0), -65, works)
        for x, works in ((60, False), (190, True)):
            put(of("LanternStaff"), material, (x, 0, 0), -65, works)
        kit.person(place=(-20, 80, 0))
        kit.game_camera(800, (-30, -10, 40))
        kit.picture(folder / f"devices_game_{floor}.png", (2560, 1440), (0.18, 0.18, 0.82, 0.82))
        for k, (place, at, wide) in enumerate((((-190, -230, 130), (-190, -25, 8), 52), ((125, -290, 150), (125, 0, 84), 52))):
            kit.camera(place, at, wide)
            kit.picture(folder / f"devices_near{k}_{floor}.png", (1400, 1000))


def main():
    what, folder, *names = sys.argv[sys.argv.index("--") + 1 :]
    folder = pathlib.Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    if what == "pictures":
        shared.pictures(folder, names, pairs, shapes.BOXES, "device")
    elif what == "look":
        look(folder)
    else:
        shared.export(folder, names, {name: row[0] for name, row in shapes.PARTS.items()}, lambda one, kind: [], shared.shapes.corner_colours, "devices")
        table = {}
        for name, (_, at, waits, works) in shapes.PARTS.items():
            place, still = shapes.for_unreal(at, waits)
            table[name] = {"at": place, "waits_pitch_yaw_roll": still, "works_pitch_yaw_roll": shapes.for_unreal(at, works)[1]}
        for name, place in shapes.LIGHTS.items():
            table[name]["light"] = shapes.for_unreal(place, (0, 0, 0))[0]
        (folder / "device_parts.json").write_text(json.dumps(table, indent=1) + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
