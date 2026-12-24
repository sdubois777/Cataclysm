"""Brings the ten imps of `imp_models.py` into the game's files. Run inside the Unreal editor, by `tools/run_editor_python.py`.

It reads what `creature_export.py` wrote (`Imp_1.fbx` to `Imp_10.fbx`, the movements and their list `imp_clips.json`) and the three `imp_*.png` from the folder named by `CATACLYSM_MODEL_FOLDER` and writes into `/Game/Models/Imp`:

    SK_Imp_1 to SK_Imp_10    the bodies, all on the one skeleton `SKEL_Imp`, which the first of them makes, and with the one `PA_Imp`
    Clips/Imp_<movement>_HeavyR and _HeavyL   every movement, for a heavy right arm and for a heavy left one; `imp_pack.json` says which arm a body has
    T_Imp_*                  the three pictures all of them share
    M_Imp, MI_Imp_<tone>     the material, and one of its kind for each tone of skin; which body wears which is dealt out in `imp_models.py`

THE NUMBERS OF THE MATERIAL: `FallsAt` the second of the world in which it dies, `BurnsOutIn` in how many seconds its glow goes out; `Served` 1 for the player's own; `GlowStrength`, to be set by eye in the game. Its steps stand
in `imp_skin.py`. IN THE GAME THE FRONT IS +Y, as with every creature that comes out of Blender by these scripts: turn the mesh by -90 degrees.

THE BODY STANDS 1.04 TO 1.12 M HIGH, lower than the capsule of today's Imp: its health bar has to hang by the body's height, not by the capsule's.
Nothing here comes from an art pack, so it may go into git once somebody has said so.
"""

import json
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import creature_import as creature  # noqa: E402
import imp_skin  # noqa: E402
import voidling_import as shared  # noqa: E402

HERE = "/Game/Models/Imp"
#: When each swipe strikes, in seconds after its start: the times are the game's own, and `imp_rig.py` drew the swipes to them.
STRIKES = {f"Imp_Swipe_{k}_Heavy{side}": seconds for k, seconds in ((1, 0.242), (2, 0.276), (3, 0.308)) for side in "RL"}


def material(made, name="M_Imp", tone=(1, 1, 1), goes_dark_in=1.0):
    graph = creature.Graph(name)
    graph.corner("Corner")
    lower = graph.places(imp_skin.BARE)
    for name, kind, what in (("colour", "COLOR", "Colour"), ("normal", "NORMAL", "Normal"), ("rough_shade_heat", "MASKS", "Rest")):
        graph.picture(f"Crust{what}", made[name], kind)
        graph.picture(f"Bare{what}", made[name], kind, lower)
    graph.inputs["Tone"] = graph.node("VectorParameter", parameter_name=imp_skin.TONE, default_value=unreal.LinearColor(*tone, 1)), ""
    for name, value in ((imp_skin.SERVED, 0.0), (imp_skin.STRENGTH, 8.0)):
        graph.number(name, value)
    graph.burns(goes_dark_in)
    return graph.finish(imp_skin.CODE, imp_skin.ANSWERS)


def tones(parent):
    out = {}
    for name, colour in imp_skin.TONES.items():
        path = f"{HERE}/MI_Imp_{name}"
        if shared.assets.does_asset_exist(path):
            shared.assets.delete_asset(path)
        one = shared.tools.create_asset(f"MI_Imp_{name}", HERE, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        shared.edit.set_material_instance_parent(one, parent)
        shared.edit.set_material_instance_vector_parameter_value(one, imp_skin.TONE, unreal.LinearColor(*colour, 1))
        shared.assets.save_loaded_asset(one)
        out[name] = one
    return out


def main():
    shared.HERE = HERE
    pack = json.loads(pathlib.Path(shared.FOLDER, "imp_pack.json").read_text(encoding="utf-8"))
    wears = tones(material(shared.pictures("imp", "Imp", "rough_shade_heat")))
    skeleton = physics = None
    for number, one in pack.items():
        made = creature.body(f"Imp_{number}", f"SK_Imp_{number}", {"imp": wears[one["tone"]]}, skeleton, physics)
        if not skeleton:
            skeleton, physics = made.skeleton, made.get_editor_property("physics_asset")
            creature.named(skeleton, "SKEL_Imp")
            creature.named(physics, "PA_Imp")
            shared.assets.save_loaded_asset(made)
    creature.movements("imp_clips.json", skeleton, physics, STRIKES)
    shared.say("done")


if __name__ == "__main__":
    main()
