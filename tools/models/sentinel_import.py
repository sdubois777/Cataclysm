"""Brings the Corrupted Sentinel into the game's files. Run inside the Unreal editor, by `tools/run_editor_python.py`.

It reads what `creature_export.py` wrote and six pictures from the folder named by `CATACLYSM_MODEL_FOLDER` and writes into `/Game/Models/Sentinel`:

    SK_Sentinel, SKEL_Sentinel, PA_Sentinel    the body with two places for materials, its skeleton and its physics parts
    Clips/Sentinel_<movement>                  the 17 movements
    M_Sentinel_Flesh, M_Sentinel_Iron          the materials; T_Sentinel_*, T_SentinelIron_* their pictures

THE NUMBERS OF BOTH MATERIALS stand in `sentinel_skin.py`. THE BARREL'S MOUTH is a bone named `Muzzle`: `GetSocketLocation` finds it like a socket. Take its
PLACE only; the way of the shot is the game's own. IN THE GAME THE FRONT IS +Y: turn the mesh by -90 degrees.
"""

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import creature_import as creature  # noqa: E402
import imp_skin  # noqa: E402
import sentinel_skin as skin  # noqa: E402
import voidling_import as shared  # noqa: E402

HERE = "/Game/Models/Sentinel"


def graph_of(name):
    """What both materials know: the corner's colour, and how hot it gets and when."""
    graph = creature.Graph(name)
    graph.corner("Cold")
    graph.inputs["Later"] = graph.places(which=1), ""
    for number, value in ((skin.WARNING, 0.0), (skin.LEFT, 1.0), (imp_skin.BURN, 1.0), (imp_skin.STRENGTH, 8.0)):
        graph.number(number, value)
    return graph


def flesh(made):
    graph = graph_of("M_Sentinel_Flesh")
    lower = graph.places(imp_skin.BARE)
    for name, kind, what in (("colour", "COLOR", "Colour"), ("normal", "NORMAL", "Normal"), ("rough_shade_heat", "MASKS", "Rest")):
        graph.picture(f"Crust{what}", made[name], kind)
        graph.picture(f"Bare{what}", made[name], kind, lower)
    graph.inputs["Tone"] = graph.node("VectorParameter", parameter_name=imp_skin.TONE, default_value=unreal.LinearColor(*imp_skin.TONES["black"], 1)), ""
    graph.number(imp_skin.SERVED, 0.0)
    return graph.finish(skin.SKIN, imp_skin.ANSWERS)


def iron(made):
    graph = graph_of("M_Sentinel_Iron")
    for name, kind, what in (("colour", "COLOR", "Colour"), ("normal", "NORMAL", "Normal"), ("rough_shade_heat", "MASKS", "Rest")):
        graph.picture(f"Iron{what}", made[name], kind)
    return graph.finish(skin.IRON, skin.IRON_ANSWERS)


def main():
    shared.HERE = HERE
    wears = {"Sentinel_Flesh": flesh(shared.pictures("imp", "Sentinel", "rough_shade_heat")), "Sentinel_Iron": iron(shared.pictures("sentinel_iron", "SentinelIron", "rough_shade_heat"))}
    made = creature.body("Sentinel", "SK_Sentinel", wears)
    skeleton, physics = made.skeleton, made.get_editor_property("physics_asset")
    creature.named(skeleton, "SKEL_Sentinel")
    creature.named(physics, "PA_Sentinel")
    shared.assets.save_loaded_asset(made)
    creature.movements("sentinel_clips.json", skeleton, physics)
    shared.say("done")


if __name__ == "__main__":
    main()
