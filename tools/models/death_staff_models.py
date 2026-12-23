"""The three staffs in the Skeletal Mage's hand, photographed.

    blender --background --factory-startup -t 4 --python death_staff_models.py -- look <folder> <the Mannequin's .fbx> [near] [grey] [game] [<idea> ...]

The folder must hold the servants' pictures (`death_servant_models.py -- pictures`). The shapes are in `death_staff_shapes.py`.
"""

from __future__ import annotations

import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import death_models as death  # noqa: E402
import death_servant_models as servants  # noqa: E402
import death_servant_shapes as shapes  # noqa: E402
import death_staff_shapes as staffs  # noqa: E402
import numpy as np  # noqa: E402
import skill_models as shared  # noqa: E402

bpy, MAGE = kit.bpy, "SkeletalMage"
X, Y, Z = (1, 0, 0), (0, 1, 0), (0, 0, 1)
#: On top of the Mage's own stand: its right arm comes forward and out, so that the staff stands beside it and hides nothing.
ARM = (("upperarm_r", X, 68), ("upperarm_r", Y, -17), ("lowerarm_r", X, 14))
#: Where the top of the staff leans: to its right and ahead. How far, the floor decides, because the foot touches it.
LEANS = (-0.92, -0.30)


def close_the_hand(bones):
    bpy.context.view_layer.update()
    place = {k: np.array(bones.pose.bones[f"{k}_r"].matrix.translation) for k in ("index_01", "pinky_01", "middle_01", "hand", "thumb_03")}
    across = place["pinky_01"] - place["index_01"]
    sign = np.sign(np.cross(across, place["middle_01"] - place["hand"]) @ (place["thumb_03"] - place["middle_01"])) or 1.0
    for finger in ("index", "middle", "ring", "pinky"):
        for joint, bend in (("01", 42), ("02", 58), ("03", 40)):
            servants.turn(bones, f"{finger}_{joint}_r", tuple(across / np.linalg.norm(across)), sign * bend)


def with_staff(name, path, material, place=(0, 0), turned=0.0):
    """The Mage with a staff in its right hand, the foot of the staff on the floor."""
    servants.stand(MAGE, path, material, place, turned)
    bones = next(k for k in bpy.data.objects if k.type == "ARMATURE" and k.name.startswith(f"bones_{MAGE}") and not k.get("armed"))
    bones["armed"] = True
    for step in ARM:
        servants.turn(bones, *step)
    joints = {bone.name: np.array(bone.matrix_local.translation) for bone in bones.data.bones}
    where, way, _ = shapes.grip(joints)

    def held():
        bpy.context.view_layer.update()
        change = bones.pose.bones["hand_r"].matrix @ bones.data.bones["hand_r"].matrix_local.inverted()
        return np.array(change @ kit.Vector(where)), np.array(change.to_3x3() @ kit.Vector(way))

    tall = bones.scale.x
    for _ in range(3):  # turning the hand moves the grip a little, so again
        spot, now = held()
        high = min((spot[2] * tall + bones.location.z) / -staffs.FOOT, 1.0)
        want = kit.Vector((*(np.array(LEANS) / np.linalg.norm(LEANS) * np.sqrt(1 - high**2)), high))
        axis, angle = kit.Vector(now).rotation_difference(want).to_axis_angle()
        servants.turn(bones, "hand_r", tuple(axis), np.degrees(angle))
    close_the_hand(bones)
    spot, _ = held()
    up = np.array(want)
    ahead = np.array((-0.10, -1.0, 0.0))
    ahead -= (ahead @ up) * up
    ahead /= np.linalg.norm(ahead)
    one, lights = staffs.made(name)
    turn = kit.Matrix(np.stack((ahead, np.cross(up, ahead), up), 1).tolist()).to_4x4()
    whole = kit.Matrix.Translation((*place, 0)) @ kit.Matrix.Rotation(np.radians(turned), 4, "Z") @ kit.Matrix.Translation((*(spot[:2] * tall), spot[2] * tall + bones.location.z)) @ turn
    thing = shared.light_thing(f"staff_{name}", one)
    thing.data.materials.append(material)
    thing.matrix_world = whole
    for light in lights:
        corners, faces, _ = kit.tube_mesh(light + np.linspace(-0.45, 0.45, 5)[:, None] * (1.0, 0, 0), np.array((0.18, 0.42, 0.50, 0.42, 0.18)), 8)
        eye = kit.new_mesh("eye", corners, faces)
        eye.data.materials.append(servants.cold_light())
        eye.matrix_world = whole
    low = min((whole @ kit.Vector(k)).z for k in one.open)
    print("SM1 staff", name, "triangles", one.triangles(), "size", np.ptp(one.open, 0).round(), "from", one.open.min(0).round(), "to", one.open.max(0).round(),
          "grip at", round(spot[2] * tall + bones.location.z), "lowest", round(low, 1), "leans", round(np.degrees(np.arccos(high))), flush=True)
    return whole


def look(folder, path, what):
    names = [k for k in what if k in staffs.IDEAS] or list(staffs.IDEAS)
    what = [k for k in what if k not in staffs.IDEAS] or ["near", "grey", "game"]
    for name in names:
        for kind in ("near", "grey"):
            if kind not in what:
                continue
            shared.stage(kind == "grey")
            material = death.worn(folder, "servant") if kind == "near" else kit.plain("grey", (0.32, 0.32, 0.32))
            whole = with_staff(name, path, material)
            kit.camera((60, -400, 215), (-22, -20, 97), 34)
            kit.picture(folder / f"{name}_{kind}.png", (1000, 1300))
            if kind == "near":
                head = np.array(whole @ kit.Vector(((14, 0, 55) if name == "post" else (6, 0, 60))))
                kit.camera(head + (55, -125, 62), head, 34)
                kit.picture(folder / f"{name}_head.png", (1000, 1000))
                hand = np.array(whole @ kit.Vector((0, 0, 0)))
                kit.camera(hand + (20, -110, 45), hand, 34)
                kit.picture(folder / f"{name}_hand.png", (700, 700))
    if "game" in what:
        shared.stage(False)
        material = death.worn(folder, "servant")
        for k, name in enumerate(names):
            with_staff(name, path, material, (-150 + 175 * k, 0), (-14, 2, 12)[k])
        kit.person(place=(300, 20, 0))
        kit.game_camera(800, (20, 0, 60))
        kit.picture(folder / "staffs_game_dark.png", (3840, 2160), (0.27, 0.28, 0.73, 0.76))


if __name__ == "__main__":
    _, target, mannequin, *rest = sys.argv[sys.argv.index("--") + 1 :]
    look(pathlib.Path(target), mannequin, rest)
