"""The Void Nexus's own room, as the game has it: the floor's colour, its rings and seals from `CataclysmDungeonFloor`, and the sun
of `tools/generate_dungeon_map.py` (50 degrees high, shining the way the camera looks). THE EXPOSURE IS MEASURED: the game's
picture of the empty floor shows about (59, 56, 56), so the picture is brightened until this floor shows the same."""
import math
import pathlib
import sys
sys.path[:0] = [str(pathlib.Path(__file__).resolve().parent), str(pathlib.Path(__file__).resolve().parents[1])]
import blender_kit as kit
import numpy as np
bpy = kit.bpy
EXPOSURE = 0.0


def colour(code):
    c = np.array([int(code[k:k + 2], 16) for k in (0, 2, 4)]) / 255
    return tuple(np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4))


def paint(name, code, share):
    """A flat colour laid over the floor that does not take the light, `share` of it seen."""
    n = kit.Nodes(name)
    tree = n.tree
    glow, clear, mix = (tree.nodes.new(k) for k in ("ShaderNodeEmission", "ShaderNodeBsdfTransparent", "ShaderNodeMixShader"))
    glow.inputs[0].default_value = (*colour(code), 1)
    glow.inputs[1].default_value = 2.0 ** -bpy.context.scene.view_settings.exposure
    mix.inputs[0].default_value = share
    tree.links.new(clear.outputs[0], mix.inputs[1]); tree.links.new(glow.outputs[0], mix.inputs[2])
    out = next(k for k in tree.nodes if k.type == "OUTPUT_MATERIAL")
    tree.links.new(mix.outputs[0], out.inputs[0])
    return n.material


def ring(name, middle, inner, outer, material, high=1.0, count=128):
    a = np.linspace(0, 2 * np.pi, count, endpoint=False)
    rows = [(middle[0] + r * math.cos(k), middle[1] + r * math.sin(k), high) for r in (inner, outer) for k in a]
    thing = kit.new_mesh(name, rows, [(k, count + k, count + (k + 1) % count, (k + 1) % count) for k in range(count)], False)
    thing.data.materials.append(material)


def room(exposure=None):
    bpy.context.scene.view_settings.exposure = EXPOSURE if exposure is None else exposure
    a = np.linspace(0, 2 * np.pi, 128, endpoint=False)
    floor = kit.new_mesh("floor", [(1840 * np.cos(k), 1840 * np.sin(k), 0) for k in a], [tuple(range(128))], False)
    floor.data.materials.append(kit.plain("floor", colour("06040A"), 0.9))
    lines = paint("lines", "B978F5", 0.45)
    for r in (600, 1000, 1795):
        ring("line", (0, 0), r - 5, r + 5, lines)
    for which in range(5):
        # The player arrives midway between two seals.
        t = 2 * np.pi * which / 5 - np.pi / 2 + np.pi / 5
        go, over = np.array((math.cos(t), math.sin(t))), np.array((-math.sin(t), math.cos(t)))
        spoke = kit.new_mesh("spoke", [(*(go * r + over * s), 1.0) for r, s in ((0, -5), (1150, -5), (1150, 5), (0, 5))], [(0, 1, 2, 3)], False)
        spoke.data.materials.append(lines)
        if which in (0, 2):
            ring("seal", go * 1450, 270, 300, paint("seal", "F0E8FA", 0.95))
            ring("seal", go * 1450, 170, 180, paint("seal", "F0E8FA", 0.95))
            ring("seal", go * 1450, 0.5, 270, paint("dim", "F0E8FA", 0.55), 0.8)
        else:
            ring("seal", go * 1450, 290, 300, lines)
    a = np.linspace(0, 2 * np.pi, 128, endpoint=False)
    rows = [(1800 * math.cos(k), 1800 * math.sin(k), z) for z in (0, 400) for k in a]
    wall = kit.new_mesh("wall", rows, [(k, (k + 1) % 128, 128 + (k + 1) % 128, 128 + k) for k in range(128)], False)
    wall.data.materials.append(kit.plain("wall", colour("140A20"), 0.9))
    data = bpy.data.lights.new("sun", "SUN")
    data.energy, data.angle, data.color = 10.0, math.radians(0.55), (1.0, 0.97, 0.92)
    sun = bpy.data.objects.new("sun", data)
    sun.rotation_euler = (math.radians(40), 0, 0)
    bpy.context.scene.collection.objects.link(sun)
    way = sun.rotation_euler.to_matrix() @ kit.Vector((0, 0, -1))
    print("OM1 the sun shines", tuple(round(k, 2) for k in way))
    kit.background((0.50, 0.66, 1.0), 0.55)


if __name__ == "__main__":
    for exposure in (0.0, 2.0, 3.0):
        kit.fresh_scene()
        room(exposure)
        kit.use_graphics_card(32)
        kit.person(place=(0, -500, 0), colour=(0.6, 0.6, 0.6))
        kit.camera((0, -900, 783), (0, -500, 90), 90)
        kit.picture(pathlib.Path(f"C:/vn1_shots/r/room_{exposure:.0f}.png"), (960, 405), look="AgX - Medium High Contrast")
