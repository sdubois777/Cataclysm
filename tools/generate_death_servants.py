"""The material of Death's four servants (Barrow Guard, Husk, Bone Reaper, Skeletal Mage), and the places of their eyes, mouths and necks. Runs inside the
editor, from Unreal 5.9 on, after `tools/models/death_servant_import.py` has brought the bodies in:

    python tools/run_editor_python.py --allow-rendering tools/generate_death_servants.py

NOT RUN YET (2026-12-23). `CATACLYSM_MODEL_FOLDER` names the folder of the bodies' .fbx files; `servant_places.json` in it says where eyes, mouth and neck are,
in the pose the bodies are modelled in and at the player's height.

BARE YELLOW-GREY BONE AND GREY LINEN, with a small cold light only in the eyes: the owner approved that on 2026-12-23. No blue glow, no hood, no black
cloak, which are the Reaper's. THE GAME TELLS IT TWO NUMBERS: `FallsAt`, the time at which the body falls apart and its eyes go out, and `Seed`, so that the
linen of two servants does not swing alike. ONLY THE SERVANTS WHOSE BODY IS THERE are dressed: they come in one after another. That the bones leave their places is the clips' work and not the material's.
"""
from __future__ import annotations

import json
import os
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_death_signs as signs  # noqa: E402
import generate_effect_materials as fx  # noqa: E402
import own_movements  # noqa: E402
from generate_ground_looks import NEVER, ONE, THREE, code, replace  # noqa: E402

HERE, PICTURES = "/Game/Models/DeathServants", "T_Death_Servants_"
SERVANTS = ("BarrowGuard", "Husk", "BoneReaper", "SkeletalMage")
SCALARS = {"FallsAt": NEVER, "Seed": 0.0, "Lift": 0.10, "Deep": 0.9, "Least": 0.10, "Lighter": 1.0}

#: LOOSE ENDS SWING, the more the farther from where they are tied. `Loose` is the corner's red. In the world, so that they swing the same however a bone turns.
MOVES = """
float Far = Loose * Loose;
float2 By = float2(5.0 * sin(Now * 1.7 + Seed * 6.28 + P.z * 0.05) + 1.8 * sin(Now * 4.3 + Seed * 17 + P.x * 0.2),
                   4.0 * sin(Now * 1.3 + Seed * 11 + P.z * 0.04) + 1.5 * sin(Now * 3.7 + Seed * 5 + P.x * 0.3));
return float3(By * Far, -0.06 * dot(By, By) * Far);
"""
#: The corner's red, green and blue: loose, lower jaw, how DARK it is (0 in the open, 1 in a deep fold or black earth). The picture's green is the shade in cracks.
#: `Deep` is how much of the colour the deepest fold loses, and `Least` what always stays of it, folds and cracks together. `Lighter` multiplies the painted colour, so that a body
#: can be tuned in the game's light without new pictures. THE LIGHT IS SMALL AND ONLY IN THE TWO EYES: deep AND near them, because folds everywhere are deep
#: too, and the skulls on the Bone Reaper's hump have sockets. `SIDE`, `AHEAD` and `UP` are the eyes' place in `servant_places.json`.
SKIN = """
float Grain = Noise.Sample(NoiseSampler, UV * 7).r;
float3 Skins = Colour * Lighter * max(Least, (1 - Deep * Told.z) * lerp(0.25, 1, saturate(Mask.g / 0.8)));
Rough = max(Mask.r, 0.7);
// WHERE THERE IS NO LINEN the picture says so; threads thin out toward a loose end.
Cover = Mask.b > 0.5 && (Told.x < 0.05 || Grain > 0.55 * Told.x - 0.25) ? 1 : 0;
float Near = 1 - smoothstep(2.0, 3.0, length(float3(abs(P.x) - SIDE, P.y - AHEAD, P.z - UP)));
float Eye = Near * smoothstep(0.55, 0.95, Told.z) * (1 - saturate((Now - FallsAt) / 0.12)) * (0.88 + 0.12 * sin(Now * 2.3 + Seed * 9));
Glow = lerp(Skins * Lift, float3(0.42, 0.62, 0.72) * 2.4, Eye);
return Skins * (1 - Eye);
"""


def with_eyes(places: dict) -> str:
    """The skin's code with the place of the eyes, which stand opposite each other."""
    left, right = places["eye_l"]["at"], places["eye_r"]["at"]
    if left != [-right[0], right[1], right[2]]:
        raise ValueError(f"the eyes at {left} and {right} do not stand opposite each other")
    said = SKIN
    for word, number in zip(("SIDE", "AHEAD", "UP"), (abs(left[0]), *left[1:]), strict=True):
        said = said.replace(word, f"{number:.3f}")
    return said


def look(places: dict):
    replace(f"{fx.MATERIALS}/M_Death_Servant")
    made = fx.create("M_Death_Servant", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "used_with_skeletal_mesh", True)
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_MASKED)
    fx.set_and_check(made, "two_sided", True)
    g = fx.Graph(made)
    told, now = signs.scalars(g, SCALARS), g.node(unreal.MaterialExpressionTime)
    corner, uv = g.node(unreal.MaterialExpressionVertexColor), g.node(unreal.MaterialExpressionTextureCoordinate)
    pictures = {}
    for name, kind in (("colour", "COLOR"), ("normal", "NORMAL"), ("rough_shade_cover", "MASKS")):
        pictures[name] = g.node(unreal.MaterialExpressionTextureSample, texture=signs.found(f"{HERE}/{PICTURES}{name}"),
                                sampler_type=getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{kind}"))
    at = g.node(unreal.MaterialExpressionPreSkinnedPosition)
    moved = code(g, MOVES, {"P": at, "Loose": (corner, "R"), "Now": now, "Seed": told["Seed"]}, THREE)
    seen = code(g, with_eyes(places), {
        "UV": uv, "P": signs.carried(g, at), "Told": corner, "Colour": pictures["colour"], "Mask": pictures["rough_shade_cover"], "Now": now, "FallsAt": told["FallsAt"], "Seed": told["Seed"],
        "Lift": told["Lift"], "Deep": told["Deep"], "Least": told["Least"], "Lighter": told["Lighter"], "Noise": signs.picture(g, signs.found(f"{fx.TEXTURES}/T_FX_Noise"), "MASKS")}, THREE,
        (("Glow", THREE), ("Rough", ONE), ("Cover", ONE)))
    g.out(moved, unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    g.out(pictures["normal"], unreal.MaterialProperty.MP_NORMAL)
    for out, where in (("return", unreal.MaterialProperty.MP_BASE_COLOR), ("Glow", unreal.MaterialProperty.MP_EMISSIVE_COLOR),
                       ("Rough", unreal.MaterialProperty.MP_ROUGHNESS), ("Cover", unreal.MaterialProperty.MP_OPACITY_MASK)):
        g.out((seen, out), where)
    g.out(g.number(0.15), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    return made


def against(place, rotation, at):
    """A place in the body's space as its bone sees it."""
    return own_movements.turned(own_movements.back(rotation), own_movements.less(tuple(at), place))


def build() -> None:
    folder = os.environ.get("CATACLYSM_MODEL_FOLDER") or fx.stop("CATACLYSM_MODEL_FOLDER does not name the bodies' folder")
    places = json.loads((pathlib.Path(folder) / "servant_places.json").read_text(encoding="utf-8"))["sockets"]
    here = [name for name in SERVANTS if unreal.EditorAssetLibrary.does_asset_exist(f"{HERE}/SK_{name}")]
    if not here:
        fx.stop(f"none of the servants' bodies is in {HERE}")
    material = look(places)
    editor = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem) or unreal.get_default_object(unreal.SkeletalMeshEditorSubsystem)
    for name in here:
        body = signs.found(f"{HERE}/SK_{name}")
        slots = list(body.get_editor_property("materials"))
        if len(slots) != 1:
            fx.stop(f"{name} has {len(slots)} materials, not one")
        slots[0].set_editor_property("material_interface", material)
        body.set_editor_property("materials", slots)
        stands = unreal.AnimPoseExtensions.get_reference_pose(body.get_editor_property("skeleton"))
        for socket, says in places.items():
            bone = unreal.AnimPoseExtensions.get_ref_bone_pose(stands, says["bone"], unreal.AnimPoseSpaces.WORLD)
            at, q = bone.translation, bone.rotation
            seen = against((at.x, at.y, at.z), (q.x, q.y, q.z, q.w), says["at"])
            if own_movements.size(seen) > 60.0:
                fx.stop(f"{name}: {socket} lies {own_movements.size(seen):.0f} cm from its bone")
            if not body.find_socket(socket):
                editor.add_socket(body, socket, says["bone"], unreal.Transform(location=unreal.Vector(*seen)))
            if not body.find_socket(socket):
                fx.stop(f"{name}: {socket} was not made")
        fx.save(body)
    unreal.log(f"Dressed {', '.join(here)}, {len(here)} of Death's {len(SERVANTS)} servants, each with {len(places)} places on its bones.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building Death's servants raised {type(error).__name__}: {error}")
        sys.exit(1)
