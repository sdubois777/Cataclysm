"""Brings one creature of our own, with all movements, into the game's files. Run inside the Unreal editor, by `tools/run_editor_python.py`.

It reads the folder named by `CATACLYSM_MODEL_FOLDER`, which the scripts that make the creature filled, and its name from
`CATACLYSM_MODEL_NAME`: "Watcher", "Angler", "Gorge", "Splinterer", "SplintererTear", "Pallbearer" or "Nailer". It writes its pictures,
its material, the body with two simpler levels, its skeleton and its physics parts into `/Game/Creatures/<name>` and the movements into
`Clips` there. Nothing comes from an art pack.

THE PALLBEARER has a second place for a material, his coffin. THE NAILER brings his nail, a model without bones, and a still material for
the chains to his fists, made of the pictures Death's things wear.
"""

import json
import os
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import voidling_import as shared  # noqa: E402

NAME = os.environ["CATACLYSM_MODEL_NAME"]
shared.HERE = f"/Game/Creatures/{NAME}"
#: What a creature's pictures are called where they are not called as it is.
PICTURES = {"SplintererTear": "splinterer_tear"}
#: A second place for a material: the place, and what its pictures are called.
SECOND = {"Pallbearer": ("PallbearerCoffin", "coffin")}


#: How much of its own colour the Nailer's cloth face gives back as light. In a wall's shadow it was 75 bright beside 102 of the floor in the
#: sun; the coordinator asked for at least 60 beside 72 on 2026-12-30, so that he is found by his face. `nailer_cloth.png` marks the cloth.
CLOTH_SHINES = 0.12


def movements():
    """Each movement's row by its bare name. One of the two who make them puts the creature's name before it, in the file's name too."""
    own = pathlib.Path(shared.FOLDER, f"{NAME}_clips.json")
    rows = json.loads((own if own.is_file() else own.with_name("clips.json")).read_text())
    return {name.removeprefix(f"{NAME}_"): row for name, row in rows.items()}


def bring_the_nail(wears):
    ui = shared.unreal.FbxImportUI()
    for key, value in {"import_as_skeletal": False, "import_mesh": True, "import_materials": False, "import_textures": False,
                       "import_animations": False, "automated_import_should_detect_type": False,
                       "mesh_type_to_import": shared.unreal.FBXImportType.FBXIT_STATIC_MESH}.items():
        ui.set_editor_property(key, value)
    data = ui.get_editor_property("static_mesh_import_data")
    for key, value in {"combine_meshes": True, "auto_generate_collision": False, "generate_lightmap_u_vs": False,
                       "normal_import_method": shared.unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS}.items():
        data.set_editor_property(key, value)
    nail = shared.bring(f"{shared.FOLDER}/Nailer_Nail.fbx", "SM_Nailer_Nail", ui, shared.unreal.FbxFactory())
    nail.set_material(0, wears)
    box = nail.get_bounding_box()
    # WHAT THE GAME PLACES IT BY: its middle at nought and its length along X.
    if abs(box.max.x - box.min.x - 54.6) > 1.0 or abs(box.max.x + box.min.x) > 1.0:
        raise RuntimeError(f"the nail reaches from {box.min.x} to {box.max.x} along X")
    shared.assets.save_loaded_asset(nail)
    things = "/Game/Models/DeathThings/T_Death_Things"
    chain = {"colour": f"{things}_colour", "normal": f"{things}_normal", "rough_shade_glow": f"{things}_rough_shade_cover"}
    # THE THIRD PICTURE'S BLUE IS NO LIGHT there, so it gives none.
    shared.material({name: shared.assets.load_asset(path) for name, path in chain.items()}, "Nailer_Chain", moves=0.0, tones=False,
                    glows=0.0, instances=True)
    shared.say("the nail and the chain's material")


def the_cloth():
    """The grey picture that marks the cloth over the Nailer's face, and how much it shines."""
    made = shared.bring(str(pathlib.Path(__file__).resolve().with_name("nailer_cloth.png")), "T_Nailer_cloth")
    made.set_editor_property("srgb", False)
    made.set_editor_property("compression_settings", shared.unreal.TextureCompressionSettings.TC_MASKS)
    shared.assets.save_loaded_asset(made)
    return made, CLOTH_SHINES


def main():
    made = shared.pictures(PICTURES.get(NAME, NAME.lower()), NAME)
    skin = wears = shared.material(made, NAME, moves=0.0, tones=False, bones=True, pale=the_cloth() if NAME == "Nailer" else None)
    if NAME in SECOND:
        place, called = SECOND[NAME]
        wears = {NAME: skin, place: shared.material(shared.pictures(called, place), place, moves=0.0, tones=False, bones=True)}
    made, corners = shared.body(NAME, wears, None, None, "{}", "SK_{}")
    skeleton, parts = made.skeleton, made.get_editor_property("physics_asset")
    shared.say(f"{NAME}: corners at each distance {corners}")
    for clip, row in movements().items():
        shared.say(f"movement {clip}: {shared.movement(clip, row['rate'], row['seconds'], skeleton, NAME):.3f} seconds")
    if NAME == "Nailer":
        bring_the_nail(skin)
    shared.finish(skeleton, parts)
    # THE BODY AGAIN, now that its skeleton lies on the disk: a body saved before it is loaded without one and never moves.
    if not shared.assets.save_loaded_asset(made, only_if_is_dirty=False):
        raise RuntimeError(f"{NAME}'s body was not saved")


if __name__ == "__main__":
    main()
