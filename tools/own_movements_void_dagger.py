"""The clips of the Void's dagger, from key poses as in `tools/own_movements.py`, which says what each figure means.

`docs/Skill_Looks.md`, "Void", "Dagger", says what each must show. TWO OF THEM THE PLAYER'S OWN BODY NEVER PLAYS: `Dagger_Dive` and `Dagger_Step_Back` are for the
copy of it under slime (`ACataclysmSlimeFigure`), because the body itself is out of sight by then or stands somewhere else.
"""
from __future__ import annotations

from own_movements import NOTHING

ARMS = {"by_key_r": 1.0, "by_key_l": 1.0}
AT_THE_SIDE = {"hand_r": (-28.0, 4.0, 94.0), "hand_l": (27.0, 14.0, 94.0), "blade": (0.0, 1.0, 0.1)}
#: SLIP OUT: bent low over the knees, the dagger drawn along behind. The same at both ends of the round.
BENT_LOW = {"pelvis": (0.0, -6.0, -30.0), "hips_turn": 0.0, "chest_turn": 36.0, "lean": 58.0, **ARMS, "hand_r": (-38.0, -26.0, 84.0), "hand_l": (26.0, 52.0, 88.0),
            "blade": (-0.2, -1.0, 0.1)}

CLIPS = {
    # Hollow Edge: the free hand is held out open, the blade laid across it and drawn off it to the right. Nothing below the hips.
    "PM_Own_Dagger_Palm": {"seconds": 0.9, "strike": None, "keys": [
        {"at": 0.0, **NOTHING, **AT_THE_SIDE},
        {"at": 0.2, "chest_turn": 14.0, "lean": 10.0, **ARMS, "hand_l": (6.0, 42.0, 118.0), "hand_r": (-10.0, 40.0, 127.0), "blade": (0.95, 0.25, 0.05)},
        {"at": 0.28, "chest_turn": 14.0, "lean": 12.0, **ARMS, "hand_l": (6.0, 42.0, 117.0), "hand_r": (-10.0, 40.0, 125.0), "blade": (0.95, 0.25, 0.05)},
        {"at": 0.46, "chest_turn": -26.0, "lean": 6.0, **ARMS, "hand_l": (12.0, 42.0, 119.0), "hand_r": (-48.0, 24.0, 118.0), "blade": (0.9, 0.4, 0.05)},
        {"at": 0.58, "chest_turn": -30.0, "lean": 4.0, **ARMS, "hand_l": (14.0, 40.0, 116.0), "hand_r": (-54.0, 14.0, 108.0), "blade": (0.3, 0.9, -0.1)},
        {"at": 0.9, **NOTHING, **AT_THE_SIDE},
    ]},
    # Absent Cut: one short stab from close by, the elbow as high as the shoulder, the free hand on the enemy.
    "PM_Own_Dagger_Absent": {"seconds": 1.0, "strike": 0.3, "keys": [
        {"at": 0.0, **NOTHING, **AT_THE_SIDE},
        {"at": 0.17, "pelvis": (0.0, -6.0, -8.0), "hips_turn": -22.0, "chest_turn": -48.0, "lean": 2.0, **ARMS, "hand_r": (-40.0, -4.0, 152.0),
         "hand_l": (14.0, 46.0, 132.0), "blade": (0.1, 1.0, -0.15), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.24, "foot_r": (2.0, 26.0, 8.0)},
        {"at": 0.3, "pelvis": (0.0, 22.0, -14.0), "hips_turn": 18.0, "chest_turn": 30.0, "lean": 12.0, **ARMS, "hand_r": (-4.0, 66.0, 136.0),
         "hand_l": (24.0, 44.0, 130.0), "blade": (0.0, 1.0, -0.2), "foot_r": (3.0, 50.0, 0.0)},
        {"at": 0.48, "pelvis": (0.0, 24.0, -15.0), "hips_turn": 18.0, "chest_turn": 32.0, "lean": 13.0, **ARMS, "hand_r": (-4.0, 68.0, 135.0),
         "hand_l": (24.0, 44.0, 129.0), "blade": (0.0, 1.0, -0.2), "foot_r": (3.0, 50.0, 0.0)},
        {"at": 0.62, "pelvis": (0.0, 8.0, -8.0), "chest_turn": -18.0, "lean": 4.0, **ARMS, "hand_r": (-36.0, 20.0, 132.0), "hand_l": (22.0, 34.0, 122.0),
         "blade": (0.0, 1.0, 0.0), "foot_r": (2.0, 26.0, 8.0)},
        {"at": 1.0, **NOTHING, **AT_THE_SIDE},
    ]},
    # Under Its Skin, in: head first with both arms ahead, the legs after it off the floor. THE COPY'S, drawn thin as it is swallowed.
    "PM_Own_Dagger_Dive": {"seconds": 0.3, "strike": None, "goes_on": True, "both_feet": True, "lifts": 46.0, "keys": [
        {"at": 0.0, **NOTHING, **AT_THE_SIDE},
        {"at": 0.1, "pelvis": (0.0, 8.0, -24.0), "chest_turn": 0.0, "lean": 48.0, **ARMS, "hand_r": (-14.0, 66.0, 104.0), "hand_l": (14.0, 66.0, 106.0),
         "blade": (0.0, 1.0, 0.0), "foot_l": (0.0, -8.0, 4.0), "foot_r": (0.0, -20.0, 12.0)},
        {"at": 0.3, "pelvis": (0.0, 30.0, -6.0), "chest_turn": 0.0, "lean": 88.0, **ARMS, "hand_r": (-10.0, 136.0, 96.0), "hand_l": (10.0, 136.0, 98.0),
         "blade": (0.0, 1.0, -0.1), "foot_l": (0.0, -40.0, 36.0), "foot_r": (0.0, -52.0, 44.0)},
    ]},
    # And out: the blade comes first, high, then the body after it out of a crouch, one step on, and it stands.
    "PM_Own_Dagger_Climb": {"seconds": 0.8, "strike": None, "comes_from_another": True, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, "pelvis": (0.0, -6.0, -46.0), "chest_turn": 20.0, "lean": 52.0, **ARMS, "hand_r": (-4.0, 74.0, 118.0), "hand_l": (26.0, 36.0, 62.0),
         "blade": (0.0, 0.75, 0.65), "foot_l": (4.0, 6.0, 0.0), "foot_r": (-4.0, -16.0, 0.0)},
        {"at": 0.09, "foot_r": (0.0, 16.0, 8.0)},
        {"at": 0.17, "pelvis": (0.0, 20.0, -18.0), "hips_turn": 10.0, "chest_turn": 28.0, "lean": 18.0, **ARMS, "hand_r": (0.0, 84.0, 158.0),
         "hand_l": (42.0, -8.0, 100.0), "blade": (0.0, 0.8, 0.6), "foot_l": (4.0, 6.0, 0.0), "foot_r": (2.0, 46.0, 0.0)},
        {"at": 0.32, "pelvis": (0.0, 22.0, -18.0), "hips_turn": 10.0, "chest_turn": 30.0, "lean": 16.0, **ARMS, "hand_r": (2.0, 82.0, 160.0),
         "hand_l": (44.0, -10.0, 99.0), "blade": (0.0, 0.8, 0.6), "foot_l": (4.0, 6.0, 0.0), "foot_r": (2.0, 46.0, 0.0)},
        {"at": 0.5, "pelvis": (0.0, 10.0, -9.0), "chest_turn": -10.0, "lean": 4.0, **ARMS, "hand_r": (-42.0, 34.0, 106.0), "hand_l": (34.0, 10.0, 98.0),
         "blade": (-0.2, 1.0, -0.2), "foot_l": (4.0, 6.0, 0.0), "foot_r": (1.0, 24.0, 8.0)},
        {"at": 0.62, "foot_r": (0.0, 0.0, 0.0), "foot_l": (4.0, 6.0, 0.0)},
        {"at": 0.7, "foot_l": (2.0, 3.0, 4.0)},
        {"at": 0.8, **NOTHING, **AT_THE_SIDE},
    ]},
    # Slip Out: runs bent low, and at each step turns the other shoulder ahead, past the next body.
    "PM_Own_Dagger_Smear": {"seconds": 0.4, "strike": None, "comes_from_another": True, "goes_on": True, "lifts": 40.0, "keys": [
        {"at": 0.0, **NOTHING, **BENT_LOW, "foot_l": (0.0, 46.0, 4.0), "foot_r": (0.0, -40.0, 14.0)},
        {"at": 0.1, "pelvis": (0.0, -6.0, -34.0), "foot_l": (0.0, 4.0, 0.0), "foot_r": (0.0, 0.0, 30.0)},
        {"at": 0.2, "pelvis": (0.0, -6.0, -30.0), "chest_turn": -40.0, "hand_r": (-34.0, 2.0, 82.0), "hand_l": (36.0, 18.0, 86.0), "foot_l": (0.0, -40.0, 14.0),
         "foot_r": (0.0, 46.0, 4.0)},
        {"at": 0.3, "pelvis": (0.0, -6.0, -34.0), "foot_l": (0.0, 0.0, 30.0), "foot_r": (0.0, 4.0, 0.0)},
        {"at": 0.4, **NOTHING, **BENT_LOW, "foot_l": (0.0, 46.0, 4.0), "foot_r": (0.0, -40.0, 14.0)},
    ]},
    # Trade Places, at the new place: out of the tear with the arm drawn back, and the stab at once, a long step with it.
    "PM_Own_Dagger_Out": {"seconds": 0.8, "strike": 0.1, "comes_from_another": True, "keys": [
        {"at": 0.0, **NOTHING, "pelvis": (0.0, -8.0, -12.0), "hips_turn": -20.0, "chest_turn": -48.0, "lean": 8.0, **ARMS, "hand_r": (-34.0, -16.0, 112.0),
         "hand_l": (12.0, 44.0, 126.0), "blade": (0.0, 1.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.05, "foot_r": (2.0, 30.0, 8.0)},
        {"at": 0.1, "pelvis": (0.0, 26.0, -20.0), "hips_turn": 20.0, "chest_turn": 38.0, "lean": 18.0, **ARMS, "hand_r": (0.0, 98.0, 118.0),
         "hand_l": (42.0, -8.0, 102.0), "blade": (0.0, 1.0, 0.0), "foot_r": (3.0, 62.0, 0.0)},
        {"at": 0.28, "pelvis": (0.0, 28.0, -21.0), "hips_turn": 20.0, "chest_turn": 40.0, "lean": 19.0, **ARMS, "hand_r": (0.0, 100.0, 117.0),
         "hand_l": (42.0, -10.0, 101.0), "blade": (0.0, 1.0, 0.0), "foot_r": (3.0, 62.0, 0.0)},
        {"at": 0.5, "foot_r": (2.0, 31.0, 8.0)},
        {"at": 0.8, **NOTHING, **AT_THE_SIDE},
    ]},
    # And at the old one: one step backward, leaning away, the arms drawn in before the chest. THE COPY'S.
    "PM_Own_Dagger_Step_Back": {"seconds": 0.3, "strike": None, "goes_on": True, "keys": [
        {"at": 0.0, **NOTHING, **AT_THE_SIDE},
        {"at": 0.12, "pelvis": (0.0, -12.0, -9.0), "chest_turn": -14.0, "lean": -8.0, **ARMS, "hand_r": (-26.0, 28.0, 122.0), "hand_l": (18.0, 36.0, 130.0),
         "blade": (0.1, 0.7, 0.6), "foot_r": (-2.0, -26.0, 8.0)},
        {"at": 0.3, "pelvis": (0.0, -28.0, -14.0), "hips_turn": -14.0, "chest_turn": -30.0, "lean": -4.0, **ARMS, "hand_r": (-24.0, 12.0, 126.0),
         "hand_l": (16.0, 26.0, 134.0), "blade": (0.1, 0.6, 0.7), "foot_r": (-4.0, -52.0, 0.0)},
    ]},
}
