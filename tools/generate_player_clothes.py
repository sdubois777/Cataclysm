"""Bring the linen clothes into the engine: what the player's own body wears where it wears no gear.

    set CATACLYSM_PLAYER_CLOTHES=C:/pc1_shots/out/linen
    python tools/run_editor_python.py --allow-rendering tools/generate_player_clothes.py

It runs inside the editor's interpreter, after `tools/models/player_clothes_export.py` has written that folder. Everything it makes
is our own work and goes into git. It takes away `/Game/Models/PlayerGear/Linen` first: the engine's import keeps settings of an
asset it is asked to import over, a mesh's morph targets among them.

WHAT IT MAKES
  `/Game/Models/PlayerGear/M_Gear_Soft`                  cloth, rope, leather and mail of every look; made once, taken as it is afterwards.
                                                         One made before it had the parameters `Tint` and `Metal` gets its nodes anew.
                                                         THE MASKS' BLUE IS METAL (times `Metal`, 1): mail is rings of iron. The linen's blue is 0.
  `/Game/Models/PlayerGear/Linen/SKM_Linen_<Piece>_<Sex>`  Shirt (with the cord), Trousers, Wraps; Man, Woman
  `/Game/PlayerBodies/Skin/T_Underclothes_Linen`         one colour, undyed linen: see "THE PAINTED UNDERCLOTHES" below
  `/Game/Models/PlayerGear/Linen/MI_Linen_<Piece>_<Sex>`  the look of one piece, in its one place `Gear_Soft`: that sex's pictures and the piece's `Tint`
  `/Game/Models/PlayerGear/Linen/T_Linen_<Sex>_<Kind>`    Color (its alpha cuts out the threads at the hem), Normal, Masks (shade, roughness)

ONE SET OF PICTURES FOR EACH SEX, because the folds of the cloth that fell are in them.
EACH PIECE HAS A TINT OF ITS OWN (`TINTS`), multiplied into the picture's colour. The pictures were painted under a lamp about six
times weaker than the game's sun, in which the bare picture reads nearly white: the shirt's lit side measured (205, 196, 177) in the
film of 2026-12-31 beside a floor of 79. The first tints, (0.354, 0.305, 0.243) for the shirt and (0.50, 0.41, 0.34) for the wraps,
were right in the sun, where the shirt measured (161, 133, 94), and read olive green in the shade, where most of a figure lies from
the game's camera: the sky lights a shade blue, and a tint with little red in it turns green there. The shirt and the wraps have
more red and less blue since (the coordinator's numbers, 2026-12-31); the trousers stay.
THE PAINTED UNDERCLOTHES. A body's skin has underclothes painted on it (Epic's material: a mask and two colour pictures, both
grey). At the woman's armholes their edge showed light blue beside the shirt. `underclothes` gives every skin under
`/Game/PlayerBodies/Skin` one picture of one colour, undyed linen (`UNDERCLOTHES`, linear), in place of both, so that what shows
belongs to the clothes. The cloth's weave stays: it is in the normal pictures, which are not touched. THIS SCRIPT THEREFORE RUNS
AFTER `tools/generate_player_looks.py`, which makes those skins with Epic's grey pictures. Where `/Game/PlayerBodies` is not on the
machine nothing is done and the run says so.
EACH MESH follows the body's pose and takes the sliders' four morph targets with the body's own values. A piece is bound in the
rest pose of the body of its sex (`SKM_Man`, `SKM_Woman`) and not in the mannequin's.
THE MATERIAL IS DRAWN FROM BOTH SIDES: an armhole shows the inside of the shirt. It has the usage flags for skeletal meshes and
for morph targets; without the second the clothes are grey squares as soon as a slider is moved.

WHICH SKIN A PIECE HIDES (the places of the body, by the names all gear uses; `COVERS` below says the same)
  piece     hidden whole             half covered: MUST STAY DRAWN
  Shirt     trunk                    neck, upper arms, hips
  Trousers  hips, thighs, knees      -
  Wraps     -                        shins, feet
  trunk     the body's place Trunk lies under the shirt wholly: the neck's slit and the armholes show the places Neck and Upper arms.
  neck      stands in the wide neck of the shirt. Upper arms: the shirt has no sleeves.
  hips      the shirt's skirt ends in the middle of the hips: they are hidden only where trousers are worn.
  knees     the trousers (down to 39.5 cm over the sole) go into the wraps (up to 41.4).
  shins     the wraps' upper edge lies under the cut between Knees and Shins, so the place Shins shows above them and stays drawn.
  feet      toes and heels are bare.
The game's table of worn meshes (`CataclysmPlayerFigure::WornMeshes`) says the same of each piece.

WHAT IT CHECKS: the skeleton, the one place of each mesh, the four morph targets, the material's flags and what each mesh wears.
NOT CHECKED HERE: how it looks and how it moves in the game.
"""

from __future__ import annotations

import os
import pathlib
import struct
import sys
import tempfile
import zlib

try:
    import unreal
except ImportError:         # outside the editor only the names below are of use
    unreal = None

FOLDER = "CATACLYSM_PLAYER_CLOTHES"
GEAR = "/Game/Models/PlayerGear"
ROOT = f"{GEAR}/Linen"
SKELETON = "/Game/Characters/Mannequins/Meshes/SK_Mannequin"
# THE EDITOR RUNS THIS FILE BY ITS PATH and does not put its folder on the search path.
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import gear_wear  # noqa: E402

PARENT, SLOT = "M_Gear_Soft", "Gear_Soft"
SEXES, PIECES = ("Man", "Woman"), ("Shirt", "Trousers", "Wraps")
#: The four morph targets every mesh of a figure has.
MORPHS = ("Weight_Low", "Weight_High", "Muscle_Low", "Muscle_High")
#: A picture's name: how it is sampled. Only a COLOR is a colour, the others are numbers.
PICTURES = {"Color": "COLOR", "Normal": "NORMAL", "Masks": "MASKS"}
#: The body's skin by the names all gear uses.
SKIN = ("neck", "trunk", "hips", "upper arms", "forearms", "wrists", "hands", "thighs", "knees", "shins", "feet")
#: A piece: (the places it hides whole, the places it covers in part and that must stay drawn).
COVERS = {"Shirt": (("trunk",), ("neck", "upper arms", "hips")), "Trousers": (("hips", "thighs", "knees"), ()), "Wraps": ((), ("shins", "feet"))}
#: The parent's colour parameter, and what each piece's look sets it to (linear): see "EACH PIECE HAS A TINT" above.
TINT = "Tint"
#: The parent's number that the Masks' blue is multiplied by to be the metal: 1. A look that is no metal anywhere needs none.
METAL = "Metal"
#: The parent's switch, off, and number by which a look's surface lies so many cm deeper than its mesh (`sunk`).
DEEP, DEEPER = "Deep", "Deeper"
TINTS = {"Shirt": (0.38, 0.27, 0.19), "Trousers": (0.84, 0.54, 0.44), "Wraps": (0.50, 0.39, 0.30)}
#: The skins with painted underclothes, the picture they are given, its colour (linear), and the two places of a skin it goes into.
SKINS = "/Game/PlayerBodies/Skin"
UNDERCLOTHES_PICTURE = "T_Underclothes_Linen"
UNDERCLOTHES = (0.30, 0.22, 0.15)
UNDERCLOTHES_PLACES = ("Underwear_Body_BaseColor", "Underwear_Chest_BaseColor")
#: Its side in pixels, and what it takes over from the picture of Epic's it stands in for.
UNDERCLOTHES_SIDE = 256
UNDERCLOTHES_KEPT_AS = ("srgb", "compression_settings", "virtual_texture_streaming", "lod_group")
CUT_OUT = 0.45              # a thread whose alpha is under this is not drawn
MORPH_CM = 0.004            # a morph target keeps every point it moves by more than this


def mesh_name(piece: str, sex: str) -> str:
    return f"SKM_Linen_{piece}_{sex}"


def look_name(piece: str, sex: str) -> str:
    return f"MI_Linen_{piece}_{sex}"


def files_of() -> dict:
    """{asset's name: the file it is made from}"""
    return {**{f"T_Linen_{sex}_{kind}": f"T_Linen_{sex}_{kind}.png" for sex in SEXES for kind in PICTURES},
            **{mesh_name(piece, sex): f"{mesh_name(piece, sex)}.fbx" for sex in SEXES for piece in PIECES}}


def as_shown(linear: float) -> int:
    """A linear value as the byte a colour picture holds for it (sRGB)."""
    linear = min(max(linear, 0.0), 1.0)
    return round(255.0 * (12.92 * linear if linear <= 0.0031308 else 1.055 * linear ** (1.0 / 2.4) - 0.055))


def one_colour_png(colour: tuple, side: int = 4) -> bytes:
    """A square picture of one colour (linear), as the bytes of a PNG file: eight bits a channel, no alpha."""
    def part(kind: bytes, data: bytes) -> bytes:
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    row = b"\0" + bytes(as_shown(value) for value in colour) * side
    return (b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">IIBBBBB", side, side, 8, 2, 0, 0, 0)) + part(b"IDAT", zlib.compress(row * side))
            + part(b"IEND", b""))


def missing(folder: pathlib.Path) -> list:
    return sorted(file for file in files_of().values() if not (folder / file).is_file())


def wrong_with(morphs, places, skeleton_is_right: bool) -> list:
    """What is not as it must be with an imported mesh, as sentences."""
    wrong = [f"it has no morph target {name}" for name in MORPHS if name not in morphs]
    if list(places) != [SLOT]:
        wrong.append(f"its places are {list(places)} and not {[SLOT]}")
    if not skeleton_is_right:
        wrong.append("it is on another skeleton")
    return wrong


# ------------------------------------------------------------------------------------------------ in the editor


def bring(fx, folder: pathlib.Path, name: str, options=None):
    task = unreal.AssetImportTask()
    for key, value in {"filename": (folder / files_of()[name]).as_posix(), "destination_path": ROOT, "destination_name": name, "automated": True, "save": False,
                       "replace_existing": True}.items():
        task.set_editor_property(key, value)
    if options:
        task.set_editor_property("options", options)
        task.set_editor_property("factory", unreal.FbxFactory())
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    return fx.there(ROOT, name) or fx.stop(f"PLAYER CLOTHES: {files_of()[name]} was not imported")


def pictures(fx, folder: pathlib.Path) -> dict:
    kinds = unreal.TextureCompressionSettings
    made = {}
    for sex in SEXES:
        for kind, how in PICTURES.items():
            one = bring(fx, folder, f"T_Linen_{sex}_{kind}")
            fx.set_and_check(one, "srgb", how == "COLOR")
            fx.set_and_check(one, "compression_settings", {"COLOR": kinds.TC_DEFAULT, "NORMAL": kinds.TC_NORMALMAP, "MASKS": kinds.TC_MASKS}[how])
            fx.set_and_check(one, "address_x", unreal.TextureAddress.TA_CLAMP)
            fx.set_and_check(one, "address_y", unreal.TextureAddress.TA_CLAMP)
            fx.save(one)
            made[sex, kind] = one
    return made


def soft_lacks(fx, look) -> list:
    """The parameters the parent of the soft parts must have and has not."""
    return ([] if TINT in [str(name) for name in fx.LIBRARY.get_vector_parameter_names(look)] else [f"the parameter {TINT}"]) \
        + ([] if METAL in [str(name) for name in fx.LIBRARY.get_scalar_parameter_names(look)] else [f"the parameter {METAL}"]) + gear_wear.lacks(fx, look, True) \
        + ([] if DEEP in [str(name) for name in fx.LIBRARY.get_static_switch_parameter_names(look)] else [f"the parameter {DEEP}"])


def sunk(g):
    """How far every corner of a look goes IN along its normal: `Deeper` cm where the switch `Deep` is on, and nothing at all where it is off. Only the covers
    of a set's skin turn it on (`generate_player_gear.py`): covered skin lies close under the cloth and comes through it where a limb bends."""
    deep = g.node(unreal.MaterialExpressionStaticSwitchParameter, parameter_name=DEEP, default_value=False)
    far = g.times(g.node(unreal.MaterialExpressionScalarParameter, parameter_name=DEEPER, default_value=0.0), -1.0)
    g.wire(g.times(g.node(unreal.MaterialExpressionVertexNormalWS), far), deep, "True")
    g.wire(g.triple(0.0, 0.0, 0.0), deep, "False")
    return deep


def lie_deeper(fx, one, much: float) -> None:
    """Turns `sunk` on for one look, and reads it back."""
    fx.LIBRARY.set_material_instance_static_switch_parameter_value(one, DEEP, True)
    fx.LIBRARY.set_material_instance_scalar_parameter_value(one, DEEPER, much)
    took = fx.LIBRARY.get_material_instance_static_switch_parameter_value(one, DEEP), fx.LIBRARY.get_material_instance_scalar_parameter_value(one, DEEPER)
    if not took[0] or abs(took[1] - much) > 0.0005:
        fx.stop(f"PLAYER CLOTHES: {one.get_name()} did not take {DEEP} and {DEEPER} {much}: it has {took}")


def soft(fx, made: dict):
    """The parent of every look's soft parts. One that is there is taken as it is: other looks may hang on it. One that is there
    without the parameter `Tint`, `Metal` or `Deep`, or without those of `gear_wear.py`, keeps its place and gets its nodes anew, so that what hangs on it goes on hanging.
    `made` {(the first sex, kind): picture} are what its three places read where a look says nothing."""
    look = fx.there(GEAR, PARENT)
    if look is None or soft_lacks(fx, look):
        if look is None:
            look = fx.create(PARENT, GEAR, unreal.Material, unreal.MaterialFactoryNew())
        else:
            fx.LIBRARY.delete_all_material_expressions(look)
        for name, value in {"used_with_skeletal_mesh": True, "used_with_morph_targets": True, "two_sided": True, "blend_mode": unreal.BlendMode.BLEND_MASKED}.items():
            fx.set_and_check(look, name, value)
        look.set_editor_property("opacity_mask_clip_value", CUT_OUT)
        g = fx.Graph(look)
        seen = {kind: g.node(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name=kind, texture=made[SEXES[0], kind],
                             sampler_type=getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{how}")) for kind, how in PICTURES.items()}
        where = unreal.MaterialProperty
        tint = g.node(unreal.MaterialExpressionVectorParameter, parameter_name=TINT, default_value=unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
        metal = g.times((seen["Masks"], "B"), g.node(unreal.MaterialExpressionScalarParameter, parameter_name=METAL, default_value=1.0))
        colour, rough, metal = gear_wear.laid_on(g, made[SEXES[0], "Masks"], True, g.times(seen["Color"], tint), (seen["Masks"], "G"), metal)
        for value, place in ((colour, where.MP_BASE_COLOR), ((seen["Color"], "A"), where.MP_OPACITY_MASK), (seen["Normal"], where.MP_NORMAL),
                             ((seen["Masks"], "R"), where.MP_AMBIENT_OCCLUSION), (rough, where.MP_ROUGHNESS), (g.number(0.25), where.MP_SPECULAR), (metal, where.MP_METALLIC),
                             (sunk(g), where.MP_WORLD_POSITION_OFFSET)):
            g.out(value, place)
        fx.LIBRARY.recompile_material(look)
        fx.save(look)
    lacks = [flag for flag in ("used_with_skeletal_mesh", "used_with_morph_targets", "two_sided") if not look.get_editor_property(flag)]
    lacks += soft_lacks(fx, look)
    if lacks:
        fx.stop(f"PLAYER CLOTHES: {PARENT} is there and lacks {lacks}")
    return look


def dressed(fx, made: dict, parent) -> dict:
    """The look of each piece of each sex, {(piece, sex): look}: the parent with that sex's pictures and the piece's tint."""
    out = {}
    for sex in SEXES:
        for piece in PIECES:
            one = fx.create(look_name(piece, sex), ROOT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
            fx.LIBRARY.set_material_instance_parent(one, parent)
            for kind in PICTURES:
                fx.LIBRARY.set_material_instance_texture_parameter_value(one, kind, made[sex, kind])
                if fx.LIBRARY.get_material_instance_texture_parameter_value(one, kind) != made[sex, kind]:
                    fx.stop(f"PLAYER CLOTHES: {one.get_name()} did not take its picture {kind}")
            wanted = unreal.LinearColor(*TINTS[piece], 1.0)
            fx.LIBRARY.set_material_instance_vector_parameter_value(one, TINT, wanted)
            took = fx.LIBRARY.get_material_instance_vector_parameter_value(one, TINT)
            if max(abs(took.r - wanted.r), abs(took.g - wanted.g), abs(took.b - wanted.b)) > 0.0005:
                fx.stop(f"PLAYER CLOTHES: {one.get_name()} did not take its tint: it has ({took.r:.3f}, {took.g:.3f}, {took.b:.3f})")
            fx.LIBRARY.update_material_instance(one)
            fx.save(one)
            out[piece, sex] = one
    return out


def underclothes(fx) -> str:
    """Every skin's painted underclothes in the linen's colour; what was done, as a sentence."""
    library = unreal.EditorAssetLibrary
    if not library.does_directory_exist(SKINS):
        return f"{SKINS} is not on this machine: no skin's painted underclothes were given the linen's colour"
    # THE PICTURE IS WRITTEN HERE AND NOT EXPORTED: it is one colour. Its file is gone again when it is in the engine.
    with tempfile.TemporaryDirectory() as folder:
        file = pathlib.Path(folder) / f"{UNDERCLOTHES_PICTURE}.png"
        file.write_bytes(one_colour_png(UNDERCLOTHES, UNDERCLOTHES_SIDE))
        task = unreal.AssetImportTask()
        for key, value in {"filename": file.as_posix(), "destination_path": SKINS, "destination_name": UNDERCLOTHES_PICTURE, "automated": True, "save": False,
                           "replace_existing": True}.items():
            task.set_editor_property(key, value)
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    picture = fx.there(SKINS, UNDERCLOTHES_PICTURE) or fx.stop(f"PLAYER CLOTHES: {UNDERCLOTHES_PICTURE} was not imported")
    given, without, alike = 0, [], False
    for path in sorted(str(one) for one in library.list_assets(SKINS, recursive=True, include_folder=False)):
        skin = unreal.load_asset(path.split(".")[0])
        if not isinstance(skin, unreal.MaterialInstanceConstant):
            continue
        # A PLACE THE SKIN'S MATERIAL DOES NOT HAVE answers with no picture, and is left alone.
        places = [place for place in UNDERCLOTHES_PLACES if fx.LIBRARY.get_material_instance_texture_parameter_value(skin, place)]
        if not places:
            without.append(skin.get_name())
            continue
        if not alike:
            # THE PICTURE IS KEPT AS EPIC'S IS, the one it stands in for: a material reads a place in one way only, and a picture
            # kept in another way (streamed in tiles or whole, a colour or numbers) is refused there and the skin is drawn grey.
            was = fx.LIBRARY.get_material_instance_texture_parameter_value(skin, places[0])
            for name in UNDERCLOTHES_KEPT_AS:
                fx.set_and_check(picture, name, was.get_editor_property(name))
            fx.save(picture)
            alike = True
        for place in places:
            fx.LIBRARY.set_material_instance_texture_parameter_value(skin, place, picture)
            if fx.LIBRARY.get_material_instance_texture_parameter_value(skin, place) != picture:
                fx.stop(f"PLAYER CLOTHES: {skin.get_name()} did not take the linen's colour in {place}")
        fx.LIBRARY.update_material_instance(skin)
        fx.save(skin)
        given += 1
    if not given:
        fx.stop(f"PLAYER CLOTHES: no skin under {SKINS} has painted underclothes ({UNDERCLOTHES_PLACES}); found without: {without[:6]}")
    return (f"the painted underclothes of {given} skins are {UNDERCLOTHES} (linear), as bytes {tuple(as_shown(value) for value in UNDERCLOTHES)}; "
            f"{len(without)} materials there have none")


def mesh(fx, folder: pathlib.Path, name: str, look, skeleton) -> str:
    ui = unreal.FbxImportUI()
    for key, value in {"import_as_skeletal": True, "import_mesh": True, "import_animations": False, "import_materials": False, "import_textures": False,
                       "create_physics_asset": False, "automated_import_should_detect_type": False, "mesh_type_to_import": unreal.FBXImportType.FBXIT_SKELETAL_MESH,
                       "skeleton": skeleton}.items():
        ui.set_editor_property(key, value)
    data = ui.get_editor_property("skeletal_mesh_import_data")
    # THE MESH KEEPS ITS OWN REST POSE, that of the body it is worn on, AND THE SKELETON KEEPS ITS OWN.
    for key, value in {"update_skeleton_reference_pose": False, "use_t0_as_ref_pose": False, "import_morph_targets": True, "morph_threshold_position": MORPH_CM,
                       "normal_import_method": unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS}.items():
        data.set_editor_property(key, value)
    made = bring(fx, folder, name, ui)
    # A PLACE TAKEN OUT OF THE LIST IS A COPY: it is changed and put back.
    places = list(made.get_editor_property("materials"))
    # Blender puts a number behind a name it has used already, and the file carries it.
    names = [str(place.get_editor_property("material_slot_name")).split(".")[0] for place in places]
    morphs = [str(one) for one in made.get_all_morph_target_names()]
    wrong = wrong_with(morphs, names, made.get_editor_property("skeleton") == skeleton)
    if wrong:
        fx.stop(f"PLAYER CLOTHES: {name}: {'; '.join(wrong)}")
    places[0].set_editor_property("material_interface", look)
    places[0].set_editor_property("material_slot_name", SLOT)
    made.set_editor_property("materials", places)
    worn = [place.get_editor_property("material_interface") for place in made.get_editor_property("materials")]
    if worn != [look]:
        fx.stop(f"PLAYER CLOTHES: {name} wears {[one.get_name() if one else None for one in worn]} and not {look.get_name()}")
    fx.save(made)
    tool = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem) or unreal.get_default_object(unreal.SkeletalMeshEditorSubsystem)
    box = made.get_bounds()
    return (f"{name}: {tool.get_num_verts(made, 0)} points, {len(morphs)} morph targets, wears {look.get_name()}, "
            f"from {box.origin.z - box.box_extent.z:.1f} to {box.origin.z + box.box_extent.z:.1f} cm high")


def build() -> None:
    import generate_effect_materials as fx

    folder = pathlib.Path(os.environ.get(FOLDER, ""))
    gone = missing(folder) if os.environ.get(FOLDER) else sorted(files_of().values())
    if gone:
        fx.stop(f"PLAYER CLOTHES: {FOLDER} must name the folder with the exported files; these are not in it: {gone}")
    skeleton = unreal.load_asset(SKELETON)
    if not skeleton:
        fx.stop(f"PLAYER CLOTHES: {SKELETON} is missing")
    library = unreal.EditorAssetLibrary
    if library.does_directory_exist(ROOT):
        library.delete_directory(ROOT)
        left = [str(one) for one in library.list_assets(ROOT, recursive=True, include_folder=False)]
        if left:
            fx.stop(f"PLAYER CLOTHES: these could not be taken away: {left}")
    made = pictures(fx, folder)
    looks = dressed(fx, made, soft(fx, made))
    for sex in SEXES:
        for piece in PIECES:
            unreal.log(f"PLAYER CLOTHES: {mesh(fx, folder, mesh_name(piece, sex), looks[piece, sex], skeleton)}")
    unreal.log(f"PLAYER CLOTHES: {underclothes(fx)}")
    unreal.log(f"PLAYER CLOTHES: DONE: {len(SEXES) * len(PIECES)} meshes, {len(made)} pictures, {len(looks)} looks in {ROOT}")


if __name__ == "__main__":
    # THE EDITOR RUNS THIS FILE BY ITS PATH and does not put its folder on the search path: `build` imports a script that lies beside it.
    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
    build()
