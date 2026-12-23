"""Pictures of one rough Voidling: `blender ... --python voidling_sheet.py -- <joints.json> <shape> <seed> <folder>`."""

import math
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import voidling  # noqa: E402
import voidling_mesh  # noqa: E402

joints, shape, seed, folder = sys.argv[sys.argv.index("--") + 1 :][:4]
IN_GAME = 0.7

kit.fresh_scene()
kit.use_graphics_card(48)
body = voidling.describe(voidling.joints_from(joints), shape, int(seed))
parts = voidling_mesh.detailed(body)
print("OM1", shape, {p.name: len(p.data.vertices) for p in parts})


def stand(things, place, turn):
    for thing in things:
        copy = thing.copy()
        kit.bpy.context.scene.collection.objects.link(copy)
        copy.scale = (IN_GAME,) * 3
        copy.location = place
        copy.rotation_euler = (0, 0, math.radians(turn))


for thing in parts:
    thing.hide_render = True
stand(parts, (-95, 0, 0), 20)
stand(parts, (95, 0, 0), 205)
for copy in kit.bpy.context.scene.objects:
    if copy.name.count("."):
        copy.hide_render = False
kit.person(place=(0, 30, 0))
floor = kit.new_mesh("floor", [(-3000, -3000, 0), (3000, -3000, 0), (3000, 3000, 0), (-3000, 3000, 0)], [(0, 1, 2, 3)], False)
n = kit.Nodes("floor")
n.set(Base_Color=n.mix((0.055, 0.052, 0.055), (0.12, 0.115, 0.11), n.fit(n.noise(38, 7), 0.35, 0.7)), Roughness=0.75)
n.set(Normal=n.bump(n.noise(22, 8), 3.0))
floor.data.materials.append(n.material)
kit.lamp((-330, -260, 520), (0, 0, 40), 180, 260, (1.0, 0.93, 0.84))
kit.lamp((360, 330, 330), (0, 0, 60), 160, 210, (0.62, 0.66, 1.0))
kit.background((0.35, 0.38, 0.5), 0.22)
out = pathlib.Path(folder)
out.mkdir(parents=True, exist_ok=True)
for metres in (5, 8):
    kit.game_camera(metres * 100, (0, 0, 60))
    half = 215 / (metres * 100)
    kit.picture(out / f"{shape}_game{metres}m.png", (2560, 1440), (0.5 - half / 2, 0.5 - half * 0.72, 0.5 + half / 2, 0.5 + half * 0.72))
kit.camera((-95 - 330, -60, 80), (-95, 0, 55), 30)
kit.picture(out / f"{shape}_side.png", (760, 760))
kit.camera((-95 - 40, -300, 150), (-95, 0, 58), 30)
kit.picture(out / f"{shape}_front.png", (760, 760))
kit.camera((95 + 60, -260, 190), (95, 0, 58), 32)
kit.picture(out / f"{shape}_back.png", (760, 760))
