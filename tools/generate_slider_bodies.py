"""Bring THE SLIDERS' BODIES into the engine: a body without a head for each sex, and three heads a sex, each with the four morph targets.

    set CATACLYSM_PLAYER_BODIES=C:/pc1_shots/bodies
    python tools/run_editor_python.py --allow-rendering tools/generate_slider_bodies.py

It runs inside the editor's interpreter, after `tools/models/player_slider_bodies.py` (Blender) has written `game_places/<Sex>/`,
`game_places/<Face>/` and `game_places/slider_bodies.json` in that folder (FILES). EVERYTHING IT MAKES LIES UNDER `/Game/PlayerBodies`, WHICH GIT IGNORES: the bodies and
the faces come out of MetaHuman, and nothing of MetaHuman goes into this public repository.

WHAT IT MAKES (the names of `CataclysmPlayerFigure.cpp`, which puts them on a figure, and of the new-character screen)
  `Man/SKM_Man`, `Woman/SKM_Woman`          the body, four levels, on `SK_Mannequin` with the mannequin's physics asset
  `Faces/<Face>/SKM_<Face>`                 a head, four levels, on the same skeleton: `ManA`, `ManB`, `ManC`, `WomanA`, `WomanB`, `WomanC`
  `Grey/M_PlayerGrey*`                      what they wear until the skin, eyes and hair of Epic's are on them (stage 2)
  `Hands/A_Grip_<Sex>`                      a clip of one picture: both hands of that body closed round a shaft of SHAFT_CM
  `Hands/ABP_PlayerHands_<Sex>`             the body's post-process Blueprint, which closes the hands and brings the left one to
                                            a weapon held with both (`UCataclysmPlayerHandsAnimInstance` says when)

THE ENGINE'S OWN IMPORT, with `import_morph_targets`: every mesh gets `Weight_Low`, `Weight_High`, `Muscle_Low` and `Muscle_High`, on
every level. A level is imported with the settings of the mesh it is added to (`FbxMeshUtils::ImportSkeletalMeshLOD`), so its morph
targets come with it; that is checked here point by point (`UCataclysmBodyAuthoring::MorphTargetPoints`), because a level without
them is drawn at its middle and the body would jump where the game changes levels.
THE FOLDERS IT MAKES IT TAKES AWAY FIRST: the engine's import keeps settings of an asset it is asked to import over, a mesh's morph
targets among them.

GREY, WITH PAINTED UNDERCLOTHES. The body's points carry a colour that says where the underclothes are
(`player_slider_bodies.underclothes`): red above a half is cloth. `M_PlayerGreyBody` reads it: light grey skin, dark grey cloth.
The head wears plain greys (`GREYS`). No picture of a figure that could reach the owner shows it bare.

WHAT IT CHECKS AND SAYS (lines beginning `PLAYER BODIES:` and `game_places/engine_slider_bodies.json` in the folder)
  everything `generate_player_bodies.mesh` checks of a mesh (the skeleton, the weapon's sockets, every bone's rest pose against the grey
  figure's), and that each mesh has the four morph targets with points on all four levels.
  what each finger of a grip did, and `GRIP WRONG` where a pad lies more than PAD_CM off the shaft or skin more than DEEP_CM in it
  (said and carried on: the film measures the hands where they hold).

IT NEEDS THE EDITOR BUILT FROM THIS BRANCH (`UCataclysmBodyAuthoring`).

NOT CHECKED HERE: how it looks and how it moves. `tools/player_body_film.py --sliders` films and measures that in the game.
"""
from __future__ import annotations

import json
import math
import os
import pathlib
import re
import sys

try:
    import unreal
except ImportError:         # outside the editor only the plan below is of use
    unreal = None

ROOT = "/Game/PlayerBodies"
FOLDER = "CATACLYSM_PLAYER_BODIES"
#: The environment variable that names the FACES a run makes the heads of, with commas: only their heads are taken away and made,
#: and the two bodies, every other head, the grey materials and the hands are left as they lie. For the faces that came after the six.
FACES_ONLY = "CATACLYSM_SLIDER_BODIES_FACES"
SEXES = ("Man", "Woman")
#: The four morph targets every mesh of a figure has (`CataclysmCharacterLook.cpp`, `player_slider_bodies.ENDS`).
MORPHS = ("Weight_Low", "Weight_High", "Muscle_Low", "Muscle_High")
LEVELS = 4
#: The folders this script makes and takes away first. `generate_player_looks.py` leaves them alone (its SLIDERS).
MADE = ("Man", "Woman", "Faces", "Grey", "Hands")
#: WHAT THEY WEAR UNTIL STAGE 2: a plain grey for each place of a mesh, by the ending of the place's name as Blender wrote it.
#: (red, green, blue, roughness). The body's is another material, which reads the points' colour (CLOTH).
GREYS = {"PlayerHeadSkin": (0.42, 0.42, 0.43, 0.6), "PlayerEyeLeft": (0.75, 0.75, 0.75, 0.25), "PlayerEyeRight": (0.75, 0.75, 0.75, 0.25),
         "PlayerTeeth": (0.6, 0.6, 0.58, 0.4), "PlayerLashes": (0.05, 0.05, 0.05, 0.8)}
SKIN, CLOTH = (0.42, 0.42, 0.43, 0.6), (0.06, 0.06, 0.065, 0.85)
BODY = "PlayerBodySkin"
#: THE BODY'S SKIN IS TWELVE MATERIAL PLACES, `PlayerBodySkin_<one of these>` (`tools/models/player_skin_places.py`, which the
#: editor's Python cannot read: it needs numpy). Every one wears the body's material; the game hides a place by its name.
SKIN_PLACES = ("Neck", "Chest", "Trunk", "Hips", "UpperArms", "Forearms", "Wrists", "Hands", "Thighs", "Knees", "Shins", "Feet")
#: A HEAD'S SKIN UNDER THE NECK FITTING LINE is a place of its own behind the head's other places, and wears the head's skin.
HEAD_NECK = "PlayerHeadSkin_Neck"
#: The folder under the bodies' folder that holds the files `player_slider_bodies.py` wrote.
FILES = "game_places"
#: THE SHAFT A HAND CLOSES ROUND, its radius in cm, and what a grip may be off it (the coordinator's order of 2026-12-31): a
#: finger's pad at most PAD_CM from the shaft, no skin deeper than DEEP_CM in it.
SHAFT_CM, PAD_CM, DEEP_CM = 1.8, 0.6, 0.4
#: The clips asked whether they bring a closed hand (Epic's punches, one of our fist clips, standing), and the bones it is read from.
FIST_CLIPS = ("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01", "/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_ChargedAttack",
              "/Game/Characters/Mannequins/Anims/Skills/PM_Own_Fist_Cross", "/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle")
FIST_BONES = ("index_01_r", "index_02_r", "middle_02_r", "pinky_02_r", "thumb_02_r")


def plan(folder: pathlib.Path, record: dict) -> dict:
    """What is made of which file: {"meshes": {asset path: {"files", "colours": whether its points' colour is read, "sex"}}, "missing":
    [files that are not there], "unknown": [faces of the record that are no face of their sex]}. Nothing is read but names."""
    game, meshes, unknown = folder / FILES, {}, []
    for sex in SEXES:
        meshes[f"{ROOT}/{sex}/SKM_{sex}"] = {"files": [game / sex / f"{sex}_L{level}.fbx" for level in range(LEVELS)], "colours": True, "sex": sex}
        for face in record.get("sexes", {}).get(sex, {}).get("faces", {}):
            if not face.startswith(sex) or face == sex:
                unknown.append(face)
                continue
            meshes[f"{ROOT}/Faces/{face}/SKM_{face}"] = {"files": [game / face / f"{face}_L{level}.fbx" for level in range(LEVELS)], "colours": False, "sex": sex}
    return {"meshes": meshes, "missing": sorted(str(file) for here in meshes.values() for file in here["files"] if not file.is_file()), "unknown": unknown}


def right_names(names: list) -> list:
    """The names a mesh's places are to have, from the names the engine has them under. A BODY'S ARE THE TWELVE, IN THEIR ORDER,
    without the number Blender puts behind a name: the game hides a place by its name. A place the engine still names as the body
    before the cut was named (`PlayerBodySkin`, with a number or without) takes the name of its number; any other name, or another
    count, raises. A HEAD HAS ONE NECK PLACE, WHEREVER IT STANDS: the game finds it by its name, and the engine lists a head's places
    in the order its levels first use them (ManP's finest level has no lashes, so his lashes come after his neck, 2026-12-31). Its
    places keep their order and their names. Any other mesh keeps its names."""
    plain = [re.sub(r"[._][0-9]{3}$", "", name) for name in names]
    if plain and plain[0].startswith(BODY):
        wanted = [f"{BODY}_{place}" for place in SKIN_PLACES]
        if len(plain) != len(wanted) or any(one not in (BODY, right) for one, right in zip(plain, wanted, strict=True)):
            raise ValueError(f"a body's places are {names} and not {wanted}, in that order")
        return wanted
    if plain and plain[0].startswith(HEAD_NECK.rsplit("_", 1)[0]):
        if plain.count(HEAD_NECK) != 1:
            raise ValueError(f"a head's places are {names}: not exactly one of them is {HEAD_NECK}")
        return [HEAD_NECK if one == HEAD_NECK else name for one, name in zip(plain, names, strict=True)]
    return list(names)


def worn_at(wears: dict, place: str):
    """What a place of a mesh wears, by the ending of its name. BLENDER PUTS A NUMBER BEHIND A NAME IT HAS USED ALREADY, and the file
    carries it: the woman's body came as `PlayerBodySkin_021` and the import stopped at it (2026-12-31)."""
    plain = re.sub(r"[._][0-9]{3}$", "", place)
    if any(plain.endswith(f"{BODY}_{one}") for one in SKIN_PLACES):
        return wears.get(BODY)
    if plain.endswith(HEAD_NECK):
        return wears.get(HEAD_NECK.rsplit("_", 1)[0])
    return next((material for ending, material in wears.items() if plain.endswith(ending)), None)


def off_the_mannequin(record: dict, sex: str) -> float:
    """How far a joint of that sex's bodies lies from the mannequin's ON PURPOSE, in cm: its collar bones, upper arms and neck have
    their own lengths (`player_slider_bodies.py`), and the Blender script read the farthest back from the file it wrote."""
    return float(record["sexes"][sex]["levels"][0]["read back"]["farthest from the mannequin's, cm"])


def without_morph_targets(found: dict) -> list:
    """What is wrong with a mesh's morph targets, as sentences: `found` is {morph target: [points it moves on each level]}."""
    wrong = [f"it has no morph target {name}" for name in MORPHS if not found.get(name)]
    wrong += [f"{name} moves no point on level {level}" for name in MORPHS for level, points in enumerate(found.get(name, [])) if points <= 0]
    wrong += [f"{name} has {len(found[name])} levels and not {LEVELS}" for name in MORPHS if found.get(name) and len(found[name]) != LEVELS]
    return wrong


def turned_by(one: tuple, other: tuple) -> float:
    """The angle between two rotations (x, y, z, w), in degrees."""
    along = abs(sum(a * b for a, b in zip(one, other, strict=True)))
    return math.degrees(2.0 * math.acos(min(1.0, along)))


def grip_wrong(told: str) -> list:
    """What is outside the order in what `UCataclysmBodyAuthoring::MakeTheGrip` said of a grip, as sentences. It says, for each hand,
    `r: index 34/71/22 pad 0.03 ... deepest 0.12, 60 points`."""
    wrong = []
    for hand in told.split(" | "):
        side = hand.split(":", 1)[0].strip()
        for finger, pad in re.findall(r"([a-z]+) [0-9]+/[0-9]+/[0-9]+ pad (-?[0-9.]+)", hand):
            if float(pad) > PAD_CM:
                wrong.append(f"the {finger} finger's pad of the hand {side} lies {pad} cm off the shaft")
        for deep in re.findall(r"deepest (-?[0-9.]+)", hand):
            if float(deep) > DEEP_CM:
                wrong.append(f"skin of the hand {side} lies {deep} cm in the shaft")
    return wrong if len(re.findall(r"pad ", told)) == 10 else [*wrong, f"ten fingers were expected in: {told}"]


# ------------------------------------------------------------------------------------------------ in the editor


def grey(fx, name: str, colour: tuple, cloth: tuple | None = None):
    """A grey material for skeletal meshes with morph targets. With `cloth` it reads the points' colour: red above a half is cloth."""
    material = fx.create(name, f"{ROOT}/Grey", unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(material, "used_with_skeletal_mesh", True)
    fx.set_and_check(material, "used_with_morph_targets", True)
    g = fx.Graph(material)
    base, rough = g.triple(*colour[:3]), g.number(colour[3])
    if cloth:
        # THE HEM IS WHERE THE COLOUR PASSES A HALF, and a fortieth of the colour's range wide, so that it has no steps.
        painted = g.node(unreal.MaterialExpressionVertexColor)
        how_far = g.held(g.add(g.times(g.minus((painted, "R"), 0.5), 40.0), 0.5))
        base, rough = g.between(base, g.triple(*cloth[:3]), how_far), g.between(rough, g.number(cloth[3]), how_far)
    g.out(base, unreal.MaterialProperty.MP_BASE_COLOR)
    g.out(rough, unreal.MaterialProperty.MP_ROUGHNESS)
    fx.LIBRARY.recompile_material(material)
    fx.save(material)
    return material


def hands(fx, sex: str, skeleton, say) -> dict:
    """The grip and the post-process Blueprint of one body, which the body is then given."""
    body = unreal.load_asset(f"{ROOT}/{sex}/SKM_{sex}")
    clip, told = unreal.CataclysmBodyAuthoring.make_the_grip(body, f"{ROOT}/Hands/A_Grip_{sex}", SHAFT_CM)
    if not clip:
        fx.stop(f"PLAYER BODIES: no grip was made for {sex}: {told}")
    if not unreal.CataclysmAnimationAuthoring.wait_until_it_is_packed(clip):
        fx.stop(f"PLAYER BODIES: the grip of {sex} could not be packed")
    fx.save(clip)
    factory = unreal.AnimBlueprintFactory()
    factory.set_editor_property("target_skeleton", skeleton)
    factory.set_editor_property("parent_class", unreal.CataclysmPlayerHandsAnimInstance)
    blueprint = fx.create(f"ABP_PlayerHands_{sex}", f"{ROOT}/Hands", unreal.AnimBlueprint, factory)
    why = unreal.CataclysmAnimationAuthoring.make_the_hands_graph(blueprint, body, clip)
    if why:
        fx.stop(f"PLAYER BODIES: the hands' Blueprint of {sex} was not made: {why}")
    fx.save(blueprint)
    fx.set_and_check(body, "post_process_anim_blueprint", unreal.BlueprintEditorLibrary.generated_class(blueprint))
    fx.save(body)
    wrong = grip_wrong(told)
    say(f"the hands of {sex}:", told, *(["GRIP WRONG:", *wrong] if wrong else []))
    return {"grip": told, "wrong": wrong, "blueprint": blueprint.get_path_name()}


def fingers_bent(clip_path: str) -> str:
    """How far a clip bends the right hand's fingers off their rest, at its middle: whether it brings a closed hand one could take.
    Said and never stopped for: it only answers what Epic's punches and our fist clips bring."""
    try:
        clip = unreal.load_asset(clip_path)
        frames = unreal.AnimationLibrary.get_num_frames(clip)
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_frame(clip, frames // 2, unreal.AnimPoseEvaluationOptions())
        bent = {}
        for bone in FIST_BONES:
            here = unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.LOCAL).rotation
            rest = unreal.AnimPoseExtensions.get_ref_bone_pose(pose, bone, unreal.AnimPoseSpaces.LOCAL).rotation
            bent[bone] = round(turned_by((here.x, here.y, here.z, here.w), (rest.x, rest.y, rest.z, rest.w)))
        return json.dumps(bent)
    except Exception as error:  # noqa: BLE001 -- a clip that cannot be read is said, the bodies are made all the same
        return f"could not be read: {error}"


def build() -> int:
    import generate_effect_materials as fx
    import generate_player_bodies as bodies

    def say(*words) -> None:
        bodies.say("sliders:", *words)

    folder = pathlib.Path(os.environ.get(FOLDER, ""))
    if not (folder / FILES / "slider_bodies.json").is_file():
        fx.stop(f"{FOLDER} must name the folder that holds {FILES}/slider_bodies.json")
    record = json.loads((folder / FILES / "slider_bodies.json").read_text(encoding="utf-8"))
    wanted = plan(folder, record)
    if wanted["missing"] or wanted["unknown"] or record.get("outside the limits"):
        fx.stop(f"PLAYER BODIES: these files are missing: {wanted['missing']}; these are no faces: {wanted['unknown']}; "
                f"the bodies are outside their limits: {record.get('outside the limits')}")
    skeleton, physics, like = (unreal.load_asset(bodies.PLAYER + file) for file in ("Meshes/SK_Mannequin", "Rigs/PA_Mannequin", "Meshes/SKM_Manny_Simple"))
    if not skeleton or not physics or not like:
        fx.stop("PLAYER BODIES: the player's skeleton, its physics asset or the grey figure is missing")
    library = unreal.EditorAssetLibrary
    faces = tuple(one for one in os.environ.get(FACES_ONLY, "").split(",") if one)
    if faces:
        heads = {f"{ROOT}/Faces/{face}/SKM_{face}" for face in faces}
        if not heads <= set(wanted["meshes"]):
            fx.stop(f"PLAYER BODIES: {FACES_ONLY} names heads the folder's record does not hold: {sorted(heads - set(wanted['meshes']))}")
        wanted["meshes"] = {asset: here for asset, here in wanted["meshes"].items() if asset in heads}
    stale = [f"{ROOT}/Faces/{face}" for face in faces] or [f"{ROOT}/{one}" for one in MADE]
    for one in stale:
        if library.does_directory_exist(one):
            library.delete_directory(one)
    left = [str(one) for stale_one in stale for one in library.list_assets(stale_one, recursive=True, include_folder=False)]
    if left:
        fx.stop(f"PLAYER BODIES: what an earlier run left could not be taken away: {left[:8]}")
    if faces:       # THE GREY MATERIALS OF THE WHOLE RUN BEFORE: the heads of some faces wear the ones every other head wears
        wears = {place: unreal.load_asset(f"{ROOT}/Grey/M_PlayerGrey{place.removeprefix('Player')}") for place in GREYS}
        if not all(wears.values()):
            fx.stop(f"PLAYER BODIES: the grey materials of a whole run are not there: {sorted(place for place, one in wears.items() if not one)}")
    else:
        wears = {BODY: grey(fx, "M_PlayerGreyBody", SKIN, CLOTH), **{place: grey(fx, f"M_PlayerGrey{place.removeprefix('Player')}", colour) for place, colour in GREYS.items()}}
    report, wrong = {"morph targets": MORPHS, "meshes": {}}, []
    for asset, here in wanted["meshes"].items():
        path, _, name = asset.rpartition("/")
        # ONE MESH THAT DOES NOT COME OUT DOES NOT STOP THE OTHERS: ten women stood after the man whose places were refused, and
        # none of them was made (2026-12-31). What is half made is taken away, it is named at the end, and the run ends with an error.
        try:
            said = bodies.mesh(name, path, here["files"], skeleton, physics, lambda place: worn_at(wears, place), like, loose_cm=off_the_mannequin(record, here["sex"]),
                               morphs=True, colours=here["colours"], names=right_names)
        except Exception as error:  # noqa: BLE001 -- named in `wrong`, which stops the run at its end
            wrong.append(f"{name} WAS NOT MADE: {error}")
            say(name, "WAS NOT MADE:", str(error))
            if library.does_asset_exist(asset):
                library.delete_asset(asset)
            continue
        made = unreal.load_asset(asset)
        said["morph targets"] = {morph: list(unreal.CataclysmBodyAuthoring.morph_target_points(made, morph)) for morph in MORPHS}
        wrong += [f"{name}: {one}" for one in without_morph_targets(said["morph targets"])] + ([said["wrong"]] if "wrong" in said else [])
        report["meshes"][asset] = said
        say(name, json.dumps(said))
    if not faces:
        report["hands"] = {sex: hands(fx, sex, skeleton, say) for sex in SEXES}
        report["what clips bend the right hand's fingers by, degrees"] = {clip.rsplit("/", 1)[-1]: fingers_bent(clip) for clip in FIST_CLIPS}
        say("fingers bent, degrees:", json.dumps(report["what clips bend the right hand's fingers by, degrees"]))
    (folder / FILES / ("engine_slider_bodies_faces.json" if faces else "engine_slider_bodies.json")).write_text(json.dumps(report, indent=1), encoding="utf-8")
    if wrong:
        fx.stop("PLAYER BODIES: " + " | ".join(wrong))
    say("done:", len(report["meshes"]), "meshes with", len(MORPHS), "morph targets each")
    return 0


if __name__ == "__main__" and unreal is not None:
    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"PLAYER BODIES: making the sliders' bodies raised: {error}")
        sys.exit(1)
