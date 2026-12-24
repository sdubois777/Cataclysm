"""Brings the Watcher or the Angler, with all movements, into the game's files. Run inside the Unreal editor, by `tools/run_editor_python.py`.

It reads the folder named by `CATACLYSM_MODEL_FOLDER`, which `light_body.py`, `body_export.py` and `moves_export.py` filled, and the
creature's name from `CATACLYSM_MODEL_NAME` ("Watcher" or "Angler"). It writes three pictures, one material, the body with two simpler
levels, its skeleton and its physics parts into `/Game/Creatures/<name>` and the movements into `Clips` there. Nothing comes from an art pack.
"""

import json
import os
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import voidling_import as shared  # noqa: E402

NAME = os.environ["CATACLYSM_MODEL_NAME"]
shared.HERE = f"/Game/Creatures/{NAME}"


def main():
    wears = shared.material(shared.pictures(NAME.lower(), NAME), NAME, moves=0.0, tones=False, bones=True)
    made, corners = shared.body(NAME, wears, None, None, "{}", "SK_{}")
    skeleton, parts = made.skeleton, made.get_editor_property("physics_asset")
    shared.say(f"{NAME}: corners at each distance {corners}")
    for clip, row in json.loads(pathlib.Path(shared.FOLDER, "clips.json").read_text()).items():
        shared.say(f"movement {clip}: {shared.movement(clip, row['rate'], row['seconds'], skeleton, NAME):.3f} seconds")
    shared.finish(skeleton, parts)
    # THE BODY AGAIN, now that its skeleton lies on the disk: a body saved before it is loaded without one and never moves.
    if not shared.assets.save_loaded_asset(made, only_if_is_dirty=False):
        raise RuntimeError(f"{NAME}'s body was not saved")


if __name__ == "__main__":
    main()
