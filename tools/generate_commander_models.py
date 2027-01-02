"""What the Siege Commander raises and wears, in the engine. Runs inside the editor:

    blender --background --factory-startup --python tools/models/commander_things.py -- <folder>
    blender --background --factory-startup --python tools/models/commander_coat.py -- <folder> <folder with Murdock.bones.csv and Murdock.points.csv>
    python tools/run_editor_python.py --allow-rendering tools/generate_commander_models.py

`CATACLYSM_COMMANDER_MODELS` names the folder the first two wrote. Everything is made again from scratch into `/Game/Models/SiegeCommander`. The pictures are those of
War's battlefield (`generate_war_pieces.py`), which must be there.

THE COAT HAS A MATERIAL OF ITS OWN, `M_Commander_Cloth`: a copy of `M_War_Piece` that a skeletal mesh may wear and whose back is seen. Its skeleton has the names and the
rest pose of the bones of the body it is worn on, and nothing else of that body, which is bought.
"""
from __future__ import annotations

import json
import os
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
import piece_import as common  # noqa: E402
from generate_ground_looks import replace  # noqa: E402
from generate_void_town import there  # noqa: E402

HERE, PICTURES = "/Game/Models/SiegeCommander", "/Game/Models/WarField/Pieces"
COAT = "SKM_Commander_Coat"
#: The coat's slots and the set each wears.
CLOTHS = ("camp", "iron", "wood")


def name_of(thing: str) -> str:
    return "SM_Commander_" + "_".join(word.capitalize() for word in thing.split("_"))


def model(folder: pathlib.Path, thing: str, told: dict) -> None:
    common.model(HERE, folder / f"{thing}.fbx", name_of(thing), told, {f"war_{slot}": f"{PICTURES}/MI_War_{slot}" for slot in told["slots"]}, "COMMANDER THING")


def cloth() -> dict:
    """The coat's material and one instance for each set of pictures."""
    for name in (*(f"MI_Commander_{which}" for which in CLOTHS), "M_Commander_Cloth"):
        replace(f"{HERE}/{name}")
    made = unreal.EditorAssetLibrary.duplicate_asset(f"{PICTURES}/M_War_Piece", f"{HERE}/M_Commander_Cloth") or fx.stop("M_War_Piece could not be copied")
    for key in ("used_with_skeletal_mesh", "two_sided"):
        fx.set_and_check(made, key, True)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    out = {}
    for which in CLOTHS:
        one = fx.create(f"MI_Commander_{which}", HERE, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        fx.LIBRARY.set_material_instance_parent(one, made)
        for parameter, kind in (("Colour", "colour"), ("Normals", "normal"), ("Orm", "orm")):
            fx.LIBRARY.set_material_instance_texture_parameter_value(one, parameter, there(f"{PICTURES}/T_War_{which}_{kind}"))
        fx.LIBRARY.set_material_instance_scalar_parameter_value(one, "Iron", 1.0 if which == "iron" else 0.0)
        fx.LIBRARY.set_material_instance_scalar_parameter_value(one, "Hot", 0.0)
        fx.save(one)
        out[f"war_{which}"] = one
    return out


def coat(folder: pathlib.Path) -> None:
    """A skeletal mesh on a skeleton of its own, which follows the body's pose by the bones' names."""
    told = json.loads((folder / "commander_coat.json").read_text(encoding="utf-8"))
    looks = cloth()
    for name in (COAT, f"{COAT}_Skeleton", f"{COAT}_PhysicsAsset"):
        replace(f"{HERE}/{name}")
    ui = unreal.FbxImportUI()
    for key, value in {"import_as_skeletal": True, "import_mesh": True, "import_animations": False, "import_materials": False, "import_textures": False, "create_physics_asset": False,
                       "automated_import_should_detect_type": False, "mesh_type_to_import": unreal.FBXImportType.FBXIT_SKELETAL_MESH}.items():
        ui.set_editor_property(key, value)
    data = ui.get_editor_property("skeletal_mesh_import_data")
    for key, value in {"use_t0_as_ref_pose": False, "normal_import_method": unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,
                       "vertex_color_import_option": unreal.VertexColorImportOption.REPLACE}.items():
        data.set_editor_property(key, value)
    made = common.imported(HERE, folder / f"{COAT}.fbx", COAT, ui)
    # A PLACE TAKEN OUT OF THE LIST IS A COPY: it is changed and put back.
    places = list(made.get_editor_property("materials"))
    names = [str(one.get_editor_property("material_slot_name")).split(".")[0] for one in places]
    if set(names) != set(told["slots"]):
        fx.stop(f"{COAT} has the slots {names}, and its file says {told['slots']}")
    for place, which in zip(places, names, strict=True):
        place.set_editor_property("material_interface", looks[which])
    made.set_editor_property("materials", places)
    fx.save(made)
    fx.save(made.get_editor_property("skeleton"))
    box = made.get_bounds()
    found = (box.origin.z - box.box_extent.z, box.origin.z + box.box_extent.z)
    if abs(found[0] - told["low"][2]) > 12.0 or abs(found[1] - told["high"][2]) > 12.0:
        fx.stop(f"{COAT} reaches from {found[0]:.1f} to {found[1]:.1f} cm, and its file says from {told['low'][2]} to {told['high'][2]}")
    unreal.log(f"COMMANDER COAT: {told['triangles']} triangles, {len(told['bones'])} bones, from {found[0]:.1f} to {found[1]:.1f} cm high, wears {names}")


def build() -> None:
    folder = pathlib.Path(os.environ.get("CATACLYSM_COMMANDER_MODELS") or fx.stop("CATACLYSM_COMMANDER_MODELS does not name the folder of the models"))
    common.models(folder / "commander_things.json", model, "COMMANDER THING")
    if (folder / "commander_coat.json").is_file():
        coat(folder)
    else:
        unreal.log_warning("COMMANDER MODELS: no coat in the folder; the things alone were made")
    unreal.log("COMMANDER MODELS: DONE.")


if __name__ == "__main__":
    build()
