"""Brings the four Hellhounds into the game's files. Run inside the Unreal editor, by `tools/run_editor_python.py`.

It reads what `creature_export.py -- hound <folder>` wrote and the three `hound_*.png` from the folder named by `CATACLYSM_MODEL_FOLDER` and writes into `/Game/Models/Hellhound`:

    SK_Hound_Starved, _Heavy, _Ram, _Long    the bodies, all on the one skeleton `SKEL_Hound`, which the first of them makes, and with the one `PA_Hound`
    Clips/Hound_<Kind>_<movement>            21 movements for EACH body. A body plays its own: the bones have the same names but not the same lengths
    M_Hound, T_Hound_*                       one material for all four and its three pictures; its steps are the imps', in `imp_skin.py`

THE NUMBERS OF THE MATERIAL: `FallsAt` the second of the world in which it dies, `BurnsOutIn` in how many seconds its glow goes out (1.6 for `Death_BurnsOut`); `GlowStrength`, to be set by eye in the game. IN THE GAME THE FRONT IS +Y: turn the mesh by -90 degrees.
THE BONES' PLACES COME FROM THE MOVEMENT, never from the skeleton: translation retargeting stays on "Animation", which is what a new skeleton has.
"""

import pathlib
import sys


sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import creature_import as creature  # noqa: E402
import imp_import  # noqa: E402
import imp_skin  # noqa: E402
import voidling_import as shared  # noqa: E402

KINDS = ("Starved", "Heavy", "Ram", "Long")


def main():
    shared.HERE = "/Game/Models/Hellhound"
    wears = {"hound": imp_import.material(shared.pictures("hound", "Hound", "rough_shade_heat"), "M_Hound", imp_skin.TONES["black"], 1.2)}
    skeleton = physics = None
    for kind in KINDS:
        made = creature.body(f"Hound_{kind}", f"SK_Hound_{kind}", wears, skeleton, physics)
        if not skeleton:
            skeleton, physics = made.skeleton, made.get_editor_property("physics_asset")
            creature.named(skeleton, "SKEL_Hound")
            creature.named(physics, "PA_Hound")
            shared.assets.save_loaded_asset(made)
    for kind in KINDS:
        creature.movements(f"hound_{kind.lower()}_clips.json", skeleton, physics)
    shared.say("done")


if __name__ == "__main__":
    main()
