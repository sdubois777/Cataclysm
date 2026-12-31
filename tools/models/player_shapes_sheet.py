"""Shapes of the player's bodies to choose from, in plain grey: each build as it stands, and beside it each shape `tools/metahuman_bodies.py
--shapes` made, whole figure, from the front, three quarters, the side and the back. One sheet a build.

    python tools/models/player_shapes_sheet.py <the folder tools/metahuman_bodies.py wrote> [<where the shapes of before lie>] [--titles a,b] [--girths <json>]

THE MESHES ARE STRAIGHT FROM EPIC'S TOOL (`<Build>_Body.fbx` and `_Head.fbx`), not yet on the game's skeleton: the sheet judges the SHAPE
that was asked for, and nothing our own fitting does to it. It reads `<folder>/shapes/<Build>_A/` and `_B/` and, as the shape of today,
`<second folder>/<Build>/` (the folder itself when none is given). `--girths` names a file {"<Build> <column's title>": {part: cm}} of
girths measured on the meshes, which are written under the columns. It writes `<folder>/shapes/sheets/<Build>.jpg`, and
`<Build>_<which>_<view>.png` beside them. Epic's MetaHuman files: the folder must lie outside every repository, and nothing of it goes into git.

It starts Blender itself, through `blender_slot.py`, with this same file; inside Blender it only renders (PICTURES), outside it lays the
pictures on the sheets.
"""

from __future__ import annotations

import json
import math
import pathlib
import subprocess
import sys

try:
    import bpy
    from mathutils import Vector
except ImportError:         # outside Blender the pictures are laid on sheets
    bpy = None

#: The four sides, and by how many degrees the camera has gone round the body for each.
VIEWS = {"front": 0.0, "three quarters": 40.0, "side": 90.0, "back": 180.0}
#: One picture, in pixels. The figure stands in Epic's rest pose, arms held away: 107 cm wide and 180 high.
CELL = (480, 760)
GREY = (0.42, 0.42, 0.42, 1.0)
BLENDER_SLOT = pathlib.Path("C:/Projects/Cataclysm/.claude/windows/blender_slot.py")


def which_of(folder: pathlib.Path, before: pathlib.Path) -> dict:
    """{build: {title: (body file, head file)}}: "today" first, the build as it stands, then each shape made to choose from."""
    found = {}
    for place in sorted((folder / "shapes").glob("*_[ABC]")):
        build, letter = place.name.rsplit("_", 1)
        title = {"A": "A, limbs free", "B": "B, limbs told", "C": "C, all told"}[letter]
        files = (place / f"{place.name}_Body.fbx", place / f"{place.name}_Head.fbx")
        if all(file.is_file() for file in files):
            old = (before / build / f"{build}_Body.fbx", before / build / f"{build}_Head.fbx")
            found.setdefault(build, {"today": old} if all(file.is_file() for file in old) else {})[title] = files
    return found


def plain(title: str) -> str:
    return title.replace(" ", "_").replace(".", "")


# ------------------------------------------------------------------------------------------------ inside Blender


def bring(files) -> tuple[list, dict]:
    """The finest level of each file, in plain grey, smooth; and where each joint of the files stands, in the scene's own lengths."""
    look = bpy.data.materials.new("grey")
    look.use_nodes = True
    shader = look.node_tree.nodes["Principled BSDF"]
    shader.inputs["Base Color"].default_value = GREY
    shader.inputs["Roughness"].default_value = 0.6
    kept, joints = [], {}
    for file in files:
        before = set(bpy.data.objects)
        bpy.ops.import_scene.fbx(filepath=str(file))
        bpy.context.view_layer.update()
        for holder in (thing for thing in bpy.data.objects if thing not in before and thing.type == "ARMATURE"):
            for bone in holder.data.bones:
                joints.setdefault(bone.name, holder.matrix_world @ bone.head_local)
        meshes = [thing for thing in bpy.data.objects if thing not in before and thing.type == "MESH"]
        most = max(len(thing.data.polygons) for thing in meshes)
        for thing in meshes:
            if len(thing.data.polygons) < most:
                bpy.data.objects.remove(thing)
                continue
            thing.data.materials.clear()
            thing.data.materials.append(look)
            for face in thing.data.polygons:
                face.use_smooth = True
            kept.append(thing)
    return kept, joints


def measured(points: list, joints: dict, cm: float) -> dict:
    """TWO NUMBERS THAT SAY WHAT THE EYE SEES, in cm, each the mean of both sides.

    Shoulders against hips: how wide the skin is at the height of the shoulder joints (the deltoids' tops, 3 cm of height), and how wide
    at its widest between the hip joints and 12 cm under them, within 30 cm of the body's middle so that no hand counts.
    The shoulder's top against the neck's base: the skin's highest point within 1.5 cm of the shoulder joint's place across the body, and
    its highest point 7 to 9 cm from the body's middle and under the middle of the neck (the joint neck_02: no ear and no jaw counts),
    which is where the neck goes over into the shoulder.
    """
    if not all(bone in joints for bone in ("upperarm_l", "upperarm_r", "thigh_l", "thigh_r", "neck_02")):
        return {}
    at = {bone: place * cm for bone, place in joints.items()}
    skin = [point * cm for point in points]
    middle = (at["upperarm_l"].x + at["upperarm_r"].x) / 2
    joint = (at["upperarm_l"].z + at["upperarm_r"].z) / 2
    band = [point.x for point in skin if abs(point.z - joint) <= 1.5]
    hips = (at["thigh_l"].z + at["thigh_r"].z) / 2
    widest = max((max(row) - min(row) for row in ([point.x for point in skin if hips - 2 * step - 2 <= point.z < hips - 2 * step and abs(point.x - middle) < 30]
                                                 for step in range(6)) if row), default=0.0)
    tops, bases = [], []
    for side in ("upperarm_l", "upperarm_r"):
        out = at[side].x - middle
        tops.append(max((point.z for point in skin if abs(point.x - at[side].x) <= 1.5), default=joint))
        bases.append(max((point.z for point in skin if 7.0 <= (point.x - middle) * (1 if out > 0 else -1) <= 9.0 and point.z < at["neck_02"].z), default=joint))
    return {"shoulders wide": round(max(band) - min(band), 1) if band else 0.0, "hips wide": round(widest, 1),
            "shoulder's top under the neck's base": round(sum(bases) / 2 - sum(tops) / 2, 1)}


def pictures(things: list, joints: dict, out: pathlib.Path, tag: str) -> dict:
    """The four sides of what stands there, each with the camera straight on and the light from the camera's upper left."""
    bpy.context.view_layer.update()
    points = [thing.matrix_world @ point.co for thing in things for point in thing.data.vertices]
    low, high = (Vector(way(point[axis] for point in points) for axis in range(3)) for way in (min, max))
    tall = high.z - low.z
    scene = bpy.context.scene
    engines = {one.identifier for one in bpy.types.RenderSettings.bl_rna.properties["engine"].enum_items}
    scene.render.engine = "BLENDER_EEVEE" if "BLENDER_EEVEE" in engines else "BLENDER_EEVEE_NEXT"
    scene.render.resolution_x, scene.render.resolution_y = CELL
    scene.render.image_settings.file_format = "PNG"
    world = bpy.data.worlds.new("world")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.23, 0.24, 0.26, 1.0)
    world.node_tree.nodes["Background"].inputs[1].default_value = 0.7
    scene.world = world
    for view, degrees in VIEWS.items():
        # THE CAMERA GOES ROUND THE BODY, whose front looks along -Y in Blender after the import.
        angle = math.radians(degrees)
        way = Vector((math.sin(angle), -math.cos(angle), 0.0))
        lens = bpy.data.cameras.new(view)
        lens.type, lens.ortho_scale, lens.clip_end = "ORTHO", tall * 1.06, 100 * tall
        eye = bpy.data.objects.new(view, lens)
        eye.location = Vector(((low.x + high.x) / 2, (low.y + high.y) / 2, low.z + tall / 2)) + way * 6 * tall
        eye.rotation_euler = (math.radians(90), 0, angle)
        sun = bpy.data.lights.new("sun", "SUN")
        sun.energy, sun.angle = 3.0, math.radians(6)
        light = bpy.data.objects.new("sun", sun)
        light.rotation_euler = (math.radians(55), 0, angle - math.radians(35))
        for thing in (eye, light):
            scene.collection.objects.link(thing)
        scene.camera = eye
        scene.render.filepath = str(out / f"{tag}_{plain(view)}.png")
        bpy.ops.render.render(write_still=True)
        for thing in (eye, light):
            bpy.data.objects.remove(thing)
    cm = 100.0 if tall < 10 else 1.0
    return {"cm tall": round(tall * cm, 1), "cm wide": round((high.x - low.x) * cm, 1), **measured(points, joints, cm)}


def in_blender(arguments: list) -> None:
    folder, before = (pathlib.Path(word) for word in arguments[:2])
    out = folder / "shapes" / "sheets"
    out.mkdir(parents=True, exist_ok=True)
    said = {}
    for build, shapes in which_of(folder, before).items():
        for title, files in shapes.items():
            bpy.ops.wm.read_factory_settings(use_empty=True)
            said[f"{build} {title}"] = pictures(*bring(files), out, f"{build}_{plain(title)}")
            print("SHAPES:", build, title, said[f"{build} {title}"], flush=True)
    (out / "pictures.json").write_text(json.dumps(said, indent=1), encoding="utf-8")
    print("SHAPES: DONE", flush=True)


# ------------------------------------------------------------------------------------------------ outside Blender


def sheets(folder: pathlib.Path, before: pathlib.Path, titles: tuple = (), girths_of: dict | None = None) -> list:
    """One sheet a build: a column for the shape of before and for each shape to choose from, a row for each side. `titles` are written
    over the columns in place of their own, for laying other things beside each other than shapes to choose from."""
    from PIL import Image, ImageDraw, ImageFont

    out, made = folder / "shapes" / "sheets", []
    told = json.loads((folder / "shapes" / "bodies.json").read_text(encoding="utf-8"))["builds"] if (folder / "shapes" / "bodies.json").is_file() else {}
    try:
        letters, small = ImageFont.truetype("arial.ttf", 22), ImageFont.truetype("arial.ttf", 18)
    except OSError:
        letters = small = ImageFont.load_default()
    seen = json.loads((out / "pictures.json").read_text(encoding="utf-8"))
    for build, shapes in which_of(folder, before).items():
        head, foot = 64, 64 + (60 if girths_of else 0)
        sheet = Image.new("RGB", (CELL[0] * len(shapes), head + CELL[1] * len(VIEWS) + foot), (20, 20, 22))
        draw = ImageDraw.Draw(sheet)
        for column, title in enumerate(shapes):
            girths = told.get(f"{build}_{title[0]}", {}).get("told", {})
            draw.text((column * CELL[0] + 10, 6), f"{build}: {titles[column] if column < len(titles) else title}", fill=(255, 235, 170), font=letters)
            draw.text((column * CELL[0] + 10, 34), ("fat {Fat:.2f}, muscle {Muscularity:.2f}, chest {Chest:.0f}, waist {Waist:.0f}, hip {Hip:.0f}".format(**girths)
                                                    if girths else "as it stands" if title == "today" and not titles else ""), fill=(200, 200, 200), font=letters)
            here = seen.get(f"{build} {title}", {})
            if "hips wide" in here and here["hips wide"]:
                under = head + CELL[1] * len(VIEWS)
                draw.text((column * CELL[0] + 10, under + 6), f"shoulders {here['shoulders wide']:.1f} cm wide, hips {here['hips wide']:.1f}: "
                                                              f"{here['shoulders wide'] / here['hips wide']:.2f} to 1", fill=(255, 235, 170), font=letters)
                drop = here["shoulder's top under the neck's base"]
                draw.text((column * CELL[0] + 10, under + 34), f"shoulder's top {drop:.1f} cm under the neck's base", fill=(255, 235, 170), font=letters)
            # WHAT WAS MEASURED ON THE MESH ITSELF, square to the bone, by another script: neck, arm and leg in cm.
            limbs = [f"{part} {cm:.1f}" for part, cm in (girths_of or {}).get(f"{build} {title}", {}).items() if isinstance(cm, (int, float)) and not part.endswith("length")]
            for line in range(0, len(limbs), 4):
                draw.text((column * CELL[0] + 10, head + CELL[1] * len(VIEWS) + 64 + 14 * (line // 4) * 2), ", ".join(limbs[line:line + 4]), fill=(200, 230, 255), font=small)
            for row, view in enumerate(VIEWS):
                file = out / f"{build}_{plain(title)}_{plain(view)}.png"
                if file.is_file():
                    with Image.open(file) as picture:
                        sheet.paste(picture.convert("RGB").resize(CELL), (column * CELL[0], head + row * CELL[1]))
        sheet.save(out / f"{build}.jpg", quality=92)
        made.append(out / f"{build}.jpg")
    return made


def main(arguments: list) -> int:
    if not arguments:
        print(__doc__)
        return 2
    asked = {"--titles": "", "--girths": ""}
    while len(arguments) >= 3 and arguments[-2] in asked:
        asked[arguments[-2]], arguments = arguments[-1], arguments[:-2]
    titles = tuple(one for one in asked["--titles"].split(",") if one)
    girths_of = json.loads(pathlib.Path(asked["--girths"]).read_text(encoding="utf-8")) if asked["--girths"] else None
    folder = pathlib.Path(arguments[0]).resolve()
    before = pathlib.Path(arguments[1]).resolve() if len(arguments) > 1 else folder
    if any((place / ".git").exists() for place in (folder, *folder.parents)):
        print(f"REFUSED: {folder} lies inside a git repository, and MetaHuman files never go into one.")
        return 2
    if not which_of(folder, before):
        print(f"NO SHAPES in {folder / 'shapes'}: tools/metahuman_bodies.py --shapes 0.7,0.85,1.0 makes them.")
        return 1
    ran = subprocess.run([sys.executable, "-u", str(BLENDER_SLOT), "--background", "--factory-startup", "--python", str(pathlib.Path(__file__).resolve()),
                          "--", str(folder), str(before)], capture_output=True, text=True, errors="replace", check=False)
    print("\n".join(line for line in ran.stdout.splitlines() if line.startswith(("SHAPES:", "blender_slot:"))))
    if ran.returncode or "SHAPES: DONE" not in ran.stdout:
        print(f"BLENDER ENDED WITH {ran.returncode} and did not finish:", "\n".join((ran.stdout + ran.stderr).splitlines()[-15:]))
        return 1
    print("\n".join(str(sheet) for sheet in sheets(folder, before, titles, girths_of)))
    return 0


if __name__ == "__main__":
    if bpy is not None:
        in_blender(sys.argv[sys.argv.index("--") + 1:])
    else:
        sys.exit(main(sys.argv[1:]))
