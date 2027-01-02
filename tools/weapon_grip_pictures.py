"""Pictures of our own character holding each weapon, in several placements at once, to judge how a weapon sits in the hand.

    python tools/weapon_grip_pictures.py <worktree root> <a new or empty folder> [<a file of trials> [own]]

WHAT FOR. Issue #1131: the owner saw the crossbow held by its neck and the shield held wrongly. Where a weapon sits is six
numbers of the sheet Weapon Meshes (Grip X to Grip Roll) and its Scale, and they are found by looking. This shows many
placements in one start of the editor and changes nothing: the character stands, runs and strikes three blows as in the game, the weapon hangs on the
hand's socket exactly as `UCataclysmWeaponMeshes::GripFrom` hangs it, and each placement is seen from the game's side, the
front, the side and close to the hand, or both hands. One sheet for each placement, `<folder>/sheet_<number>_<weapon>.png`, and `<folder>/figures.txt` with the
six numbers of every placement.

EVERY WEAPON IS OUR OWN MODEL. With `own` behind the file of trials the player's own body holds them (OWN below), whose files are never in
git, and no picture of it may be: THE FOLDER MUST BE OUTSIDE THE REPOSITORY, which is public.

IT STARTS THE EDITOR (a commandlet with a renderer, no window and no sound), so run it only while holding the Unreal lock.

A FILE OF TRIALS is a JSON list. Each entry: "base" (Weapon_Crossbow), "hand" ("R" or "L"), "name", "scale", "point" [x, y, z],
and either "turn" [pitch, yaw, roll] or "lay": {"+X": "forward", "+Z": "up"}, which says where two of the mesh's axes shall point
while the character stands; the turn that does it is worked out and written to `figures.txt`. And, where it is said, "condition": how well kept the weapon is
drawn, 0 beaten to 1 pristine (`CataclysmPlayerFigure::ConditionIndex`); without it as it is made.
"""
from __future__ import annotations

import json
import os
import pathlib
import sys

try:
    import unreal
except ImportError:
    unreal = None

FOLDER, TRIALS = "CATACLYSM_GRIP_FOLDER", "CATACLYSM_GRIP_TRIALS"
#: The first look's weapons.
BASES = ("Weapon_Axe", "Weapon_Greataxe", "Weapon_Spear", "Weapon_Staff", "Weapon_Shield", "Weapon_Crossbow", "Weapon_Two_Handed_Crossbow",
         "Weapon_Sword", "Weapon_Wand", "Weapon_Whip")
MANNEQUIN = "/Game/Characters/Mannequins/"
#: The clip and how far into it, in seconds.
#: A TEXT IN PLACE OF THE SECONDS: how far from the clip's start to its strike marker, 0 the start, 1 the marker, above it past it.
SWING = "Anims/Unarmed/Attack/MM_Attack_0"
POSES = {"stands": ("Anims/Unarmed/MM_Idle", 0.5), "runs": ("Anims/Unarmed/Jog/MF_Unarmed_Jog_Fwd", 0.2),
         **{f"attack{clip}{what}": (f"{SWING}{clip}", part) for clip in (1, 2, 3)
            for what, part in (("raised", "0.5"), ("strikes", "1.0"), ("after", "1.5"))}}
#: Where things lie from the character, whose body faces +Y in its own space.
DIRECTIONS = {"forward": (0, 1, 0), "back": (0, -1, 0), "left": (1, 0, 0), "right": (-1, 0, 0), "up": (0, 0, 1),
              "down": (0, 0, -1)}
SIDE = 400
#: WITH `own` BEHIND THE LIST OF PLACEMENTS the player's own man stands in the place of the grey figure, in linen: his body, a head, and
#: the clothes, whose bones all take the pose of the same clip. His files are the ones of `tools/generate_slider_bodies.py`, which are
#: never in git, so the folder must have them (`game/Content/PlayerBodies`). Only these two moments are taken then.
OWN, OWN_POSES = "CATACLYSM_GRIP_OWN_BODY", ("attack1strikes", "runs")
OWN_BODIES, OWN_LINEN = "/Game/PlayerBodies/", "/Game/Models/PlayerGear/Linen/SKM_Linen_"
OWN_PARTS = (f"{OWN_BODIES}Faces/ManB/SKM_ManB", f"{OWN_LINEN}Shirt_Man", f"{OWN_LINEN}Trousers_Man", f"{OWN_LINEN}Wraps_Man")
#: What the clothes cover whole, which the game does not draw either (`WornRows` in `CataclysmPlayerFigure.cpp`).
OWN_COVERED = ("Trunk", "Hips", "Thighs", "Knees")
#: The right hand's fingers, which `A_Grip_Man` closes round a shaft as the game does.
FINGERS = ("thumb_", "index_", "middle_", "ring_", "pinky_")
#: Held in both hands: a close look at the left one too.
BOTH_HANDS = ("Weapon_Two_Handed_Crossbow", "Weapon_Spear")


def path_of(base: str) -> str:
    """Every weapon base has a model named after its own row."""
    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))          # the editor does not look here by itself
    import item_pictures

    return "/".join(item_pictures.model_for(base, item_pictures.rows()))



def first_trials() -> list[dict]:
    """The first look: each weapon as it is held today, beside what the measured figures and the words of the issue suggest."""
    trials = []

    def add(base: str, name: str, scale: float, point=(0, 0, 0), hand: str = "R", **how) -> None:
        how = how or {"turn": [0, 0, 0]}
        trials.append({"base": base, "hand": hand, "name": name, "scale": scale, "point": list(point), **how})

    add("Weapon_Sword", "as today, to compare", 1.0)
    for base, scale in (("Weapon_Axe", 1.0), ("Weapon_Greataxe", 1.75)):
        add(base, "at the mesh's origin", scale)
        add(base, "lower on the shaft", scale, (0, 0, -8))
        add(base, "higher on the shaft", scale, (0, 0, 12))
    add("Weapon_Staff", "at the mesh's origin", 1.0)
    add("Weapon_Staff", "upright while standing", 1.0, lay={"+Z": "up", "+X": "right"})
    add("Weapon_Staff", "upright and higher", 1.0, (0, 0, 15), lay={"+Z": "up", "+X": "right"})
    add("Weapon_Spear", "at the mesh's origin", 1.0)
    for point in (60, 90, 110):
        add("Weapon_Spear", f"held at {point} cm", 1.0, (0, 0, point))
    add("Weapon_Spear", "held at 90 cm, level", 1.0, (0, 0, 90), lay={"+Z": "forward", "+X": "right"})
    for hand in ("R", "L"):
        add("Weapon_Crossbow", f"at the mesh's origin, hand {hand}", 1.0, hand=hand)
        for axis in ("+X", "-X", "+Y", "-Y"):
            add("Weapon_Crossbow", f"{axis} forward, hand {hand}", 0.7, hand=hand, lay={axis: "forward", "+Z": "up"})
    add("Weapon_Two_Handed_Crossbow", "at the mesh's origin", 1.75)
    for axis in ("+X", "-X", "+Y", "-Y"):
        add("Weapon_Two_Handed_Crossbow", f"{axis} forward", 1.1, lay={axis: "forward", "+Z": "up"})
    add("Weapon_Shield", "at the mesh's origin", 1.0, hand="L")
    for axis in ("+Y", "-Y"):
        for side in ("left", "forward"):
            add("Weapon_Shield", f"{axis} {side}", 1.0, hand="L", lay={axis: side, "+Z": "up"})
    for base in ("Weapon_Wand", "Weapon_Whip"):
        for hand in ("R", "L"):
            add(base, f"as the table says, hand {hand}", 1.0, hand=hand)
    return trials


# ---------------------------------------------------------------------------------------------- inside the editor


def vector(values):
    return unreal.Vector(float(values[0]), float(values[1]), float(values[2]))


def placed(rotator=None, location=(0, 0, 0), scale: float = 1.0):
    return unreal.Transform(location=vector(location), rotation=rotator or unreal.Rotator(),
                            scale=unreal.Vector(scale, scale, scale))


def axis(name: str):
    sign = -1.0 if name[0] == "-" else 1.0
    return vector([sign if letter == name[1] else 0.0 for letter in "XYZ"])


def turn_of(trial: dict, socket):
    """The grip's turn about the hand. A lay is worked out for the standing character."""
    if "turn" in trial:
        pitch, yaw, roll = trial["turn"]
        return unreal.Rotator(roll=float(roll), pitch=float(pitch), yaw=float(yaw))
    maths = unreal.MathLibrary
    (first, first_to), (second, second_to) = trial["lay"].items()
    mesh = placed(maths.make_rot_from_xz(axis(first), axis(second)))
    wanted = placed(maths.make_rot_from_xz(vector(DIRECTIONS[first_to]), vector(DIRECTIONS[second_to])))
    in_the_body = maths.compose_transforms(maths.invert_transform(mesh), wanted)
    hand = placed(socket.rotation.rotator())
    return maths.compose_transforms(in_the_body, maths.invert_transform(hand)).rotation.rotator()


def grip(point, turn, scale: float):
    """`UCataclysmWeaponMeshes::GripFrom`: the mesh's point on the socket, turned about it, at the scale."""
    moved = unreal.MathLibrary.transform_direction(placed(turn), vector([-value * scale for value in point]))
    return placed(turn, (moved.x, moved.y, moved.z), scale)


class Studio:
    """An empty level that is never saved, with one body, one weapon, light and one camera."""

    def __init__(self) -> None:
        unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
        self.actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        self.world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        for pitch, yaw, strength in ((-50, -60, 4.0), (-25, 130, 2.0), (-10, 40, 1.0)):
            sun = self.actors.spawn_actor_from_class(unreal.DirectionalLight, vector((0, 0, 500)),
                                                     unreal.Rotator(roll=0, pitch=pitch, yaw=yaw))
            light = sun.get_component_by_class(unreal.DirectionalLightComponent)
            light.set_mobility(unreal.ComponentMobility.MOVABLE)
            light.set_intensity(strength)
        floor = self.actors.spawn_actor_from_class(unreal.StaticMeshActor, vector((0, 0, -5)))
        floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
        floor.set_actor_scale3d(vector((12, 12, 0.1)))
        self.weapon = self.actors.spawn_actor_from_class(unreal.StaticMeshActor, vector((0, 0, 0)))
        self.weapon.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
        self.body = self.a_body()
        self.camera = self.actors.spawn_actor_from_class(unreal.SceneCapture2D, vector((0, 0, 0)))
        self.eye = self.camera.get_component_by_class(unreal.SceneCaptureComponent2D)
        self.eye.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
        self.eye.set_editor_property("capture_every_frame", False)
        self.eye.set_editor_property("fov_angle", 40.0)
        settings = self.eye.get_editor_property("post_process_settings")
        settings.set_editor_property("override_auto_exposure_method", True)
        settings.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
        settings.set_editor_property("override_auto_exposure_apply_physical_camera_exposure", True)
        settings.set_editor_property("auto_exposure_apply_physical_camera_exposure", False)
        self.eye.set_editor_property("post_process_settings", settings)
        self.film = unreal.RenderingLibrary.create_render_target2d(
            self.world, SIDE, SIDE, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
        self.eye.set_editor_property("texture_target", self.film)

    def a_body(self):
        """A body whose bones are set by hand: nothing ticks here, so no animation would play."""
        self.own = bool(os.environ.get(OWN))
        self.skin = unreal.load_asset(f"{OWN_BODIES}Man/SKM_Man" if self.own else MANNEQUIN + "Meshes/SKM_Manny_Simple")
        body = self.a_mesh(self.skin)
        self.parts = [self.a_mesh(unreal.load_asset(part)) for part in OWN_PARTS] if self.own else []
        if self.own:
            for mesh, skin in ((body, "Man/MI_Man_Body_Tone4"), (self.parts[0], "ManB/MI_ManB_Head_Tone4")):
                for place, name in enumerate(mesh.get_material_slot_names()):
                    if "Skin" in str(name):
                        mesh.set_material(place, unreal.load_asset(f"{OWN_BODIES}Skin/{skin}"))
                    if mesh is body and any(f"Skin_{covered}" in str(name) for covered in OWN_COVERED):
                        for level in range(4):
                            mesh.show_material_section(place, place, False, level)
        return body

    def a_mesh(self, skin):
        """One mesh of the body, at the middle of the level."""
        if not skin:
            raise RuntimeError("a mesh of the body is not in this checkout")
        holder = self.actors.spawn_actor_from_class(unreal.StaticMeshActor, vector((0, 0, 0)))
        subsystem = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
        root = subsystem.k2_gather_subobject_data_for_instance(holder)[0]
        _, why = subsystem.add_new_subobject(
            unreal.AddNewSubobjectParams(parent_handle=root, new_class=unreal.PoseableMeshComponent))
        body = holder.get_component_by_class(unreal.PoseableMeshComponent)
        if not body:
            raise RuntimeError(f"no body could be made: {why}")
        body.set_skinned_asset_and_update(skin)
        return body

    def pose(self, name: str):
        clip, seconds = POSES[name]
        if isinstance(seconds, str):
            marks = [event for event in unreal.AnimationLibrary.get_animation_notify_events(unreal.load_asset(MANNEQUIN + clip))
                     if isinstance(event.notify, unreal.CataclysmSwingConnectsNotify)]
            if len(marks) != 1:
                raise RuntimeError(f"{clip} has {len(marks)} markers, not one")
            seconds = float(seconds) * unreal.AnimationLibrary.get_anim_notify_event_trigger_time(marks[0])
            unreal.log(f"WEAPON POSE: {name} at {seconds:.3f} s")
        options = unreal.AnimPoseEvaluationOptions()
        options.set_editor_property("optional_skeletal_mesh", self.skin)
        library = unreal.AnimPoseExtensions
        pose = library.get_anim_pose_at_time(unreal.load_asset(MANNEQUIN + clip), seconds, options)
        grip = library.get_anim_pose_at_time(unreal.load_asset(f"{OWN_BODIES}Hands/A_Grip_Man"), 0.0, options) if self.own else None
        stands = {}
        for bone in map(str, library.get_bone_names(pose)):
            stands[bone] = library.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD)
            above = str(self.body.get_parent_bone(bone))
            if grip and bone.startswith(FINGERS) and bone.endswith("_r") and above in stands:
                stands[bone] = unreal.MathLibrary.compose_transforms(
                    library.get_bone_pose(grip, bone, unreal.AnimPoseSpaces.LOCAL), stands[above])
            for mesh in (self.body, *self.parts):
                mesh.set_bone_transform_by_name(bone, stands[bone], unreal.BoneSpaces.COMPONENT_SPACE)
        sockets = {hand: library.get_socket_pose(pose, f"HandGrip_{hand}", unreal.AnimPoseSpaces.WORLD) for hand in "RL"}
        # NOTHING TICKS HERE, so the bones set above reach the drawn body only when its component is registered again, which the
        # change of a property does. CHECKED, because the body otherwise stands in its rest pose while the weapon follows the clip.
        self.larger = not getattr(self, "larger", False)
        for mesh in (self.body, *self.parts):
            mesh.set_editor_property("bounds_scale", 2.0 if self.larger else 1.5)
        off = max(unreal.MathLibrary.vector_distance(self.body.get_socket_location(f"HandGrip_{hand}"), at.translation)
                  for hand, at in sockets.items())
        if off > 1.0:
            raise RuntimeError(f"the body does not take the pose '{name}': its hands are {off:.1f} cm from the clip's")
        return sockets

    def hang(self, mesh: str, grip_of_it, socket, condition: float = 0.6) -> None:
        self.weapon.static_mesh_component.set_static_mesh(unreal.load_asset(mesh))
        self.weapon.static_mesh_component.set_custom_primitive_data_float(0, 1.0 + condition)
        self.weapon.set_actor_transform(unreal.MathLibrary.compose_transforms(grip_of_it, socket), False, True)

    def shoot(self, at, away, folder: str, name: str) -> None:
        eye = unreal.Vector(at.x + away[0], at.y + away[1], at.z + away[2])
        self.camera.set_actor_location_and_rotation(eye, unreal.MathLibrary.find_look_at_rotation(eye, at), False, True)
        self.eye.capture_scene()
        unreal.RenderingLibrary.export_render_target(self.world, self.film, folder, name)


def in_the_editor() -> None:
    folder = os.environ[FOLDER]
    trials = json.loads(pathlib.Path(os.environ[TRIALS]).read_text(encoding="utf-8"))
    studio = Studio()
    sockets = {name: studio.pose(name) for name in POSES}
    absent = [base for base in {trial["base"] for trial in trials} if not unreal.EditorAssetLibrary.does_asset_exist(path_of(base))]
    figures = [f"NOT PHOTOGRAPHED: {base}, because {path_of(base)} is not in this checkout" for base in absent]
    shown = None
    for pose, hands in sockets.items():
        if studio.own and pose not in OWN_POSES:
            continue
        studio.pose(pose)
        for number, trial in enumerate(trials):
            if trial["base"] in absent:
                continue
            hand = trial["hand"]
            turn = turn_of(trial, sockets["stands"][hand])
            studio.hang(path_of(trial["base"]), grip(trial["point"], turn, trial["scale"]), hands[hand], trial.get("condition", 0.6))
            if shown != trial["base"]:
                shown = trial["base"]
                unreal.AutomationLibrary.finish_loading_before_screenshot()
            chest, wrist = unreal.Vector(0, 0, 95), hands[hand].translation
            side = 1 if hand == "L" else -1
            left = hands["L"].translation
            studio_views = (("left hand", left, (90, 110, 50)),) if trial["base"] in BOTH_HANDS or trial.get("both_hands") else ()
            for view, at, away in (*studio_views, ("game", chest, (side * 140, 230, 330)), ("front", chest, (0, 430, 30)),
                                   ("side", chest, (side * 430, 0, 30)), ("hand", wrist, (side * 90, 110, 50))):
                studio.shoot(at, away, folder, f"{number:03d}_{pose}_{view}.png")
            if pose == ("runs" if studio.own else "stands"):
                figures.append(f"{number:03d} {trial['base']} ({trial['name']}): scale {trial['scale']}, point "
                               f"{trial['point']}, pitch {turn.pitch:.1f}, yaw {turn.yaw:.1f}, roll {turn.roll:.1f}")
    (pathlib.Path(folder) / "figures.txt").write_text("\n".join(figures) + "\n", encoding="utf-8")
    unreal.log(f"WEAPON GRIPS: {sum(trial['base'] not in absent for trial in trials)} placements photographed")


# --------------------------------------------------------------------------------------------- outside the editor


def sheets(folder: pathlib.Path, trials: list[dict]) -> list[pathlib.Path]:
    """One sheet for each placement: a row for each moment, a column for each view."""
    from PIL import Image, ImageDraw

    made = []
    for number, trial in enumerate(trials):
        views = ["game", "front", "side", "hand"] + (["left hand"] if trial["base"] in BOTH_HANDS or trial.get("both_hands") else [])
        poses = [pose for pose in POSES if (folder / f"{number:03d}_{pose}_hand.png").is_file()]
        if not poses:
            continue
        sheet = Image.new("RGB", (SIDE * len(views), (SIDE + 22) * len(poses)), "black")
        pen = ImageDraw.Draw(sheet)
        for row, pose in enumerate(poses):
            top = row * (SIDE + 22)
            pen.text((6, top + 5), f"{number:03d}  {trial['base']}  {trial['name']}  scale {trial['scale']}  {pose}", fill="white")
            for column, view in enumerate(views):
                with Image.open(folder / f"{number:03d}_{pose}_{view}.png") as picture:
                    sheet.paste(picture.convert("RGB"), (column * SIDE, top + 22))
        made.append(folder / f"sheet_{number:03d}_{trial['base']}.png")
        sheet.save(made[-1])
    return made


def main(argv: list[str]) -> int:
    import subprocess

    import effect_shots
    import unreal_build

    if len(argv) not in (2, 3, 4) or argv[3:] not in ([], ["own"]):
        print(__doc__)
        return 2
    root, folder = pathlib.Path(argv[0]).resolve(), pathlib.Path(argv[1]).resolve()
    if not effect_shots.outside_the_repository(folder) or root in folder.parents:
        print(f"{folder} is inside the repository, which is public")
        return 2
    folder.mkdir(parents=True, exist_ok=True)
    if any(folder.iterdir()):
        print(f"{folder} is not empty")
        return 2
    trials = json.loads(pathlib.Path(argv[2]).read_text(encoding="utf-8")) if len(argv) > 2 else first_trials()
    wanted = folder / "trials.json"
    wanted.write_text(json.dumps(trials, indent=1), encoding="utf-8")
    log = folder / "editor.log"
    # NO TIMEOUT: `CLAUDE.md`, "NEVER PUT A TIMEOUT ON AN UNREAL BUILD", and an editor that compiles a pack's shaders is as long.
    subprocess.run(
        [str(unreal_build.EDITOR_CMD), str(root / "game" / "Cataclysm.uproject"), "-run=pythonscript",
         f"-script={pathlib.Path(__file__).resolve()}", f"-abslog={log}", "-unattended", "-nopause", "-nosplash", "-nosound",
         "-AllowCommandletRendering", unreal_build.MCP_SERVER_OFF],
        env={**os.environ, FOLDER: str(folder), TRIALS: str(wanted), OWN: "1" if argv[3:] else ""}, check=False,
        creationflags=unreal_build.BELOW_NORMAL)
    text = log.read_text(encoding="utf-8", errors="replace") if log.is_file() else ""
    if "WEAPON GRIPS:" not in text or not (folder / "figures.txt").is_file():
        print("\n".join(line for line in text.splitlines() if "LogPython: Error" in line) or f"no pictures; read {log}")
        return 1
    print((folder / "figures.txt").read_text(encoding="utf-8"))
    for sheet in sheets(folder, trials):
        print(sheet)
    return 0


if __name__ == "__main__":
    if unreal is not None:
        in_the_editor()
    else:
        sys.exit(main(sys.argv[1:]))
