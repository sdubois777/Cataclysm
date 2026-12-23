"""Make the player's animation graph `ABP_Player` from the engine template's `ABP_Unarmed`, so that the legs walk on during a skill.

Runs inside the Unreal editor's Python interpreter, not the system Python:

    python tools/run_editor_python.py tools/generate_player_animation.py

`ABP_Unarmed` has one slot for clips and a clip in it moves the whole body: a walking player's legs stopped and the body glided on.
`UCataclysmAnimationAuthoring::LetTheLegsWalkUnderTheSlot` says what the copy does instead. `ABP_Unarmed` itself stays as it came.

IT REFUSES TO TOUCH AN `ABP_Player` THAT IS THERE, because the editor refuses to make an asset it has just deleted. To make it anew,
delete `game/Content/Characters/Mannequins/Anims/Unarmed/ABP_Player.uasset` first and run this again.
"""
import unreal

FOLDER = "/Game/Characters/Mannequins/Anims/Unarmed"
FROM = f"{FOLDER}/ABP_Unarmed"
TO = f"{FOLDER}/ABP_Player"


def main():
    assets = unreal.EditorAssetLibrary
    if assets.does_asset_exist(TO):
        raise RuntimeError(f"{TO} is there already. Delete its file first to make it anew.")
    made = assets.duplicate_asset(FROM, TO)
    if not made:
        raise RuntimeError(f"{FROM} could not be copied to {TO}")
    wrong = unreal.CataclysmAnimationAuthoring.let_the_legs_walk_under_the_slot(made)
    if wrong:
        raise RuntimeError(f"{TO} was not saved: {wrong}")
    if not assets.save_asset(TO, only_if_is_dirty=False):
        raise RuntimeError(f"{TO} was not saved")
    unreal.log("PLAYER GRAPH| DONE")


if __name__ == "__main__":
    main()
