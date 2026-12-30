"""The clips of War's Greatsword, from key poses as in `tools/own_movements.py`, which says what each figure means.

`tools/generate_own_movements.py` makes them. `docs/Skill_Looks.md`, "War", says what each must show, and `tools/tests/test_own_movements.py` and
`tools/tests/test_war_greatsword_movements.py` ask for what each promises. THE POINT is about 130 cm from the right hand. A strike that an
enchantment widens uses the clips that the greatswords and axes of the other damage types share.
"""
from __future__ import annotations

from own_movements import CARRIED, HELD, NOTHING

#: BOTH ARMS WHERE THE KEY SAYS, neither hand on a shaft: the sword is out of them.
EMPTY = {"by_key_r": 1.0, "by_key_l": 1.0, "on_shaft": 0.0}

#: War Shout: the sword upside down, the hilt held up like the top of a pole and the left hand on the blade below it.
POLE = {**NOTHING, **HELD, "pelvis": (0.0, 4.0, 1.0), "hips_turn": 2.0, "chest_turn": 6.0, "lean": -14.0, "hand_r": (-8.0, 22.0, 190.0), "blade": (0.0, 0.3, -1.0),
        "shaft_at": 46.0, "foot_l": (6.0, 14.0, 0.0), "foot_r": (-4.0, 0.0, 0.0)}
#: Warlord's Decree wound up: deep down and turned a quarter round to the right, the point on the floor behind.
CROUCHED = {**NOTHING, **HELD, "turns_on_left": 1.0, "pelvis": (-2.0, -6.0, -44.0), "hips_turn": -14.0, "chest_turn": -48.0, "lean": 30.0,
            "hand_r": (-46.0, -2.0, 66.0), "blade": (-0.55, -0.75, -0.4), "foot_r": (-12.0, -14.0, 0.0), "spins": -90.0}
#: Leaping Cleave's end: legs wide, and the sword in the floor between the boots.
SPLITS = {**NOTHING, **HELD, "pelvis": (0.0, 0.0, -42.0), "chest_turn": 4.0, "lean": 36.0, "hand_r": (-4.0, 48.0, 78.0), "blade": (0.0, 0.8, -0.62),
          "foot_l": (20.0, 10.0, 0.0), "foot_r": (-20.0, 0.0, 0.0)}

CLIPS = {
    # Basic attack, one: from over the right shoulder slanting down to the left boot, and the knees go with it.
    "PM_Own_Gsword_Slant": {"seconds": 0.8, "strike": 0.3, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.16, "pelvis": (-5.0, -7.0, 1.0), "hips_turn": -20.0, "chest_turn": -54.0, "lean": -8.0, **HELD, "hand_r": (-38.0, -2.0, 164.0),
         "blade": (-0.35, -0.65, 0.68), "foot_l": (2.0, 6.0, 6.0)},
        {"at": 0.3, "through": True, "pelvis": (0.0, 14.0, -24.0), "hips_turn": 10.0, "chest_turn": 20.0, "lean": 26.0, **HELD, "hand_r": (-4.0, 64.0, 102.0),
         "blade": (0.1, 1.0, -0.1), "foot_l": (6.0, 34.0, 0.0)},
        {"at": 0.46, "pelvis": (4.0, 14.0, -30.0), "hips_turn": 26.0, "chest_turn": 60.0, "lean": 32.0, **HELD, "hand_r": (34.0, 44.0, 70.0),
         "blade": (0.75, 0.5, -0.42), "foot_l": (6.0, 34.0, 0.0)},
        {"at": 0.62, "foot_l": (3.0, 17.0, 6.0)},
        {"at": 0.8, **NOTHING, **CARRIED},
    ]},
    # Basic attack, two: out of the knees, from beside the left boot up over the right shoulder.
    "PM_Own_Gsword_Rise": {"seconds": 0.8, "strike": 0.3, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.15, "pelvis": (5.0, -4.0, -32.0), "hips_turn": 24.0, "chest_turn": 60.0, "lean": 28.0, **HELD, "hand_r": (34.0, 28.0, 74.0),
         "blade": (0.8, 0.0, -0.45), "foot_l": (4.0, 8.0, 6.0)},
        {"at": 0.3, "through": True, "pelvis": (0.0, 12.0, -13.0), "hips_turn": -2.0, "chest_turn": 0.0, "lean": 8.0, **HELD, "hand_r": (-4.0, 62.0, 108.0),
         "blade": (0.05, 1.0, 0.08), "foot_l": (6.0, 30.0, 0.0)},
        {"at": 0.45, "pelvis": (-4.0, 10.0, -2.0), "hips_turn": -24.0, "chest_turn": -60.0, "lean": -12.0, **HELD, "hand_r": (-46.0, 12.0, 164.0),
         "blade": (-0.6, -0.1, 0.8), "foot_l": (6.0, 30.0, 0.0)},
        {"at": 0.62, "foot_l": (3.0, 15.0, 6.0)},
        {"at": 0.8, **NOTHING, **CARRIED},
    ]},
    # War Shout: the sword is turned over, the left hand takes the blade, and the hilt goes up like a banner pole.
    "PM_Own_Gsword_Banner": {"seconds": 1.4, "strike": 0.4, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.12, "foot_l": (3.0, 7.0, 6.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.24, "pelvis": (0.0, -2.0, -22.0), "chest_turn": -6.0, "lean": 20.0, **HELD, "hand_r": (-12.0, 40.0, 124.0), "blade": (0.1, 0.6, -0.8),
         "shaft_at": 40.0, "foot_l": (6.0, 14.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.32, "foot_r": (-2.0, 0.0, 3.0)},
        {"at": 0.4, **POLE},
        {"at": 0.6, **POLE, "lean": -18.0, "hand_r": (-8.0, 20.0, 191.0)},
        {"at": 1.02, **POLE, "lean": -17.0, "hand_r": (-8.0, 20.0, 190.0)},
        {"at": 1.2, "foot_l": (3.0, 7.0, 6.0), "foot_r": (-4.0, 0.0, 0.0), "shaft_at": 20.0},
        {"at": 1.32, "foot_l": (0.0, 0.0, 0.0), "foot_r": (-2.0, 0.0, 2.0)},
        {"at": 1.4, **NOTHING, **CARRIED},
    ]},
    # Executioner's Arc: the blade lies behind the neck, the hips turn first, and the swing comes after them, level with a throat.
    "PM_Own_Gsword_Neck": {"seconds": 1.2, "strike": 0.54, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.12, "pelvis": (-2.0, -2.0, -4.0), "hips_turn": -8.0, "chest_turn": -20.0, "lean": 0.0, "by_key_r": 1.0, "by_key_l": 1.0, "on_shaft": 0.0,
         "hand_r": (-34.0, 10.0, 150.0), "hand_l": (22.0, 34.0, 118.0), "blade": (0.2, -0.4, 0.9)},
        {"at": 0.26, "pelvis": (-3.0, -6.0, -14.0), "hips_turn": -20.0, "chest_turn": -46.0, "lean": 8.0, "by_key_r": 1.0, "by_key_l": 1.0, "on_shaft": 0.0,
         "hand_r": (-30.0, -16.0, 150.0), "hand_l": (4.0, 44.0, 126.0), "blade": (0.85, -0.5, 0.05), "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.36, "pelvis": (-1.0, 2.0, -16.0), "hips_turn": 0.0, "chest_turn": -50.0, "hand_r": (-34.0, -14.0, 148.0), "blade": (0.6, -0.75, 0.05),
         "hand_l": (-8.0, 40.0, 130.0), "by_key_l": 1.0, "on_shaft": 0.0, "foot_l": (4.0, 18.0, 7.0)},
        {"at": 0.45, "pelvis": (0.0, 8.0, -18.0), "hips_turn": 12.0, "chest_turn": -34.0, **HELD, "hand_r": (-40.0, 18.0, 142.0), "blade": (-0.95, 0.1, 0.0),
         "foot_l": (6.0, 30.0, 0.0)},
        {"at": 0.54, "through": True, "pelvis": (0.0, 12.0, -18.0), "hips_turn": 18.0, "chest_turn": 14.0, "lean": 10.0, **HELD, "hand_r": (-4.0, 58.0, 140.0),
         "blade": (-0.05, 1.0, 0.0), "foot_l": (6.0, 30.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.68, "pelvis": (5.0, 14.0, -17.0), "hips_turn": 34.0, "chest_turn": 74.0, "lean": 6.0, **HELD, "hand_r": (42.0, 34.0, 140.0),
         "blade": (0.95, -0.2, 0.03), "foot_l": (6.0, 30.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.86, "pelvis": (5.0, 14.0, -17.0), "hips_turn": 34.0, "chest_turn": 72.0, "lean": 6.0, **HELD, "hand_r": (42.0, 34.0, 138.0),
         "blade": (0.95, -0.15, 0.03), "foot_l": (6.0, 30.0, 0.0)},
        {"at": 1.02, "foot_l": (3.0, 15.0, 7.0)},
        {"at": 1.2, **NOTHING, **CARRIED},
    ]},
    # Warlord's Decree, one: down into a crouch and a slow quarter round to the right, ON THE LEFT FOOT, the right one set after it in two steps. The
    # point drags over the floor behind. The next clip but one begins 0.7 seconds after the press.
    "PM_Own_Gsword_Crouch": {"seconds": 1.0, "strike": None, "goes_on": True, "upright": True, "lifts": 14.0, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED, "turns_on_left": 1.0},
        {"at": 0.06, "spins": 0.0},
        {"at": 0.13, "foot_r": (-6.0, -8.0, 8.0)},
        {"at": 0.22, "spins": -22.0},
        {"at": 0.26, "pelvis": (-2.0, -4.0, -36.0), "hips_turn": -14.0, "chest_turn": -46.0, "lean": 28.0, **HELD, "hand_r": (-46.0, 0.0, 73.0),
         "blade": (-0.55, -0.75, -0.44), "foot_r": (-12.0, -14.0, 0.0)},
        # THE BODY TURNS ONLY WHILE THE RIGHT FOOT IS OFF THE FLOOR.
        {"at": 0.3, "foot_r": (-12.0, -14.0, 0.0), "spins": -22.0},
        {"at": 0.33, "spins": -22.0},
        {"at": 0.38, "foot_r": (-12.0, -14.0, 7.0)},
        {"at": 0.43, "spins": -56.0},
        {"at": 0.47, "foot_r": (-12.0, -14.0, 0.0)},
        {"at": 0.5, "foot_r": (-12.0, -14.0, 0.0), "spins": -56.0},
        {"at": 0.53, "spins": -56.0},
        {"at": 0.58, "foot_r": (-12.0, -14.0, 7.0)},
        {"at": 0.63, "spins": -90.0},
        {"at": 0.67, **CROUCHED},
        {"at": 1.0, **CROUCHED},
    ]},
    # And held there, for a wind-up that something lengthens: it breathes.
    "PM_Own_Gsword_Crouched": {"seconds": 0.8, "strike": None, "comes_from_another": True, "goes_on": True, "upright": True, "keys": [
        {"at": 0.0, **CROUCHED},
        {"at": 0.4, **CROUCHED, "pelvis": (-2.0, -6.0, -45.5), "lean": 31.0, "hand_r": (-46.0, -2.0, 65.0)},
        {"at": 0.8, **CROUCHED},
    ]},
    # Two: once round, still on the left foot, the point tearing through the floor, and up with it. The ring is torn as it passes the front.
    "PM_Own_Gsword_Decree": {"seconds": 1.2, "strike": 0.3, "comes_from_another": True, "lifts": 22.0, "keys": [
        {"at": 0.0, **CROUCHED},
        {"at": 0.06, "spins": -90.0, "foot_r": (-12.0, -14.0, 2.0)},
        {"at": 0.14, "pelvis": (0.0, -2.0, -42.0), "hips_turn": -6.0, "chest_turn": -26.0, "lean": 28.0, **HELD, "hand_r": (-26.0, 46.0, 68.0),
         "blade": (-0.35, 0.9, -0.45), "foot_r": (-14.0, -10.0, 16.0)},
        {"at": 0.3, "pelvis": (0.0, 2.0, -34.0), "hips_turn": 4.0, "chest_turn": 10.0, "lean": 24.0, **HELD, "hand_r": (-2.0, 62.0, 74.0),
         "blade": (0.0, 1.0, -0.55), "foot_r": (-14.0, -8.0, 16.0)},
        {"at": 0.4, "pelvis": (0.0, 2.0, -14.0), "chest_turn": 34.0, "lean": 6.0, **HELD, "hand_r": (18.0, 54.0, 112.0), "blade": (0.45, 0.85, 0.2),
         "foot_r": (-10.0, -8.0, 6.0)},
        {"at": 0.46, "spins": 360.0},
        {"at": 0.5, "foot_r": (-10.0, -8.0, 0.0)},
        {"at": 0.52, "pelvis": (0.0, 0.0, 0.0), "hips_turn": 14.0, "chest_turn": 48.0, "lean": -10.0, **HELD, "hand_r": (20.0, 34.0, 168.0),
         "blade": (0.45, 0.15, 0.9)},
        {"at": 0.76, "pelvis": (0.0, 0.0, -2.0), "hips_turn": 12.0, "chest_turn": 44.0, "lean": -8.0, **HELD, "hand_r": (18.0, 34.0, 164.0),
         "blade": (0.45, 0.2, 0.9), "foot_r": (-10.0, -8.0, 0.0)},
        {"at": 0.98, "foot_r": (-5.0, -4.0, 5.0)},
        {"at": 1.2, **NOTHING, **CARRIED, "turns_on_left": 1.0, "spins": 360.0},
    ]},
    # THE SAME BLOW FAR AWAY, its enchantment: out of the crouch the hands reach along the chain, and heave it back with the whole body.
    "PM_Own_Gsword_Yank": {"seconds": 1.1, "strike": 0.3, "comes_from_another": True, "upright": True, "lifts": 14.0, "keys": [
        {"at": 0.0, **CROUCHED},
        {"at": 0.03, "spins": -90.0},
        {"at": 0.08, "foot_r": (-12.0, -10.0, 9.0)},
        {"at": 0.17, "pelvis": (0.0, 6.0, -34.0), "hips_turn": 0.0, "chest_turn": 4.0, "lean": 30.0, **EMPTY, "hand_r": (-12.0, 58.0, 98.0),
         "hand_l": (8.0, 66.0, 100.0), "blade": (0.0, 1.0, 0.1), "spins": 0.0},
        {"at": 0.21, "foot_r": (-10.0, -16.0, 0.0)},
        {"at": 0.3, "through": True, "pelvis": (0.0, -12.0, -26.0), "hips_turn": -16.0, "chest_turn": -46.0, "lean": -12.0, **EMPTY, "hand_r": (-40.0, 0.0, 122.0),
         "hand_l": (-14.0, 22.0, 120.0), "blade": (0.1, 1.0, 0.3), "foot_r": (-10.0, -16.0, 0.0), "spins": 0.0},
        {"at": 0.42, "pelvis": (0.0, -14.0, -28.0), "chest_turn": -52.0, "lean": -14.0, "hand_r": (-44.0, -4.0, 124.0), "hand_l": (-16.0, 20.0, 122.0)},
        # THE SWORD COMES BACK INTO THEM.
        {"at": 0.6, "pelvis": (0.0, -6.0, -14.0), "hips_turn": -8.0, "chest_turn": -22.0, "lean": -2.0, **HELD, "hand_r": (-30.0, 24.0, 116.0),
         "blade": (0.0, 0.8, 0.5), "foot_r": (-10.0, -16.0, 0.0)},
        {"at": 0.84, "foot_r": (-5.0, -8.0, 6.0)},
        {"at": 1.1, **NOTHING, **CARRIED, "turns_on_left": 1.0, "spins": 0.0},
    ]},
    # Leaping Cleave through the air: the blade level before the chest with its edge down, the knees drawn up.
    "PM_Own_Gsword_Edge_Down": {"seconds": 0.3, "strike": None, "goes_on": True, "lands_with": "PM_Own_Gsword_Splits", "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.1, "pelvis": (0.0, 0.0, 0.0), "lean": 2.0, **HELD, "hand_r": (-8.0, 40.0, 138.0), "blade": (0.0, 1.0, 0.15), "foot_l": (6.0, 8.0, 26.0),
         "foot_r": (-6.0, 0.0, 26.0)},
        {"at": 0.2, "pelvis": (0.0, 0.0, 2.0), "lean": 4.0, **HELD, "hand_r": (-6.0, 42.0, 146.0), "blade": (0.0, 1.0, 0.05), "foot_l": (12.0, 12.0, 40.0),
         "foot_r": (-12.0, 4.0, 40.0)},
        {"at": 0.3, **SPLITS},
    ]},
    # And as it lands: the sword goes into the floor between the boots, and it stays down there a moment.
    "PM_Own_Gsword_Splits": {"seconds": 1.0, "strike": 0.1, "comes_from_another": True, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, "pelvis": (0.0, 0.0, -8.0), "lean": 6.0, **HELD, "hand_r": (-6.0, 42.0, 140.0), "blade": (0.0, 1.0, 0.0),
         "hand_l": (25.0, 15.0, 100.0), "foot_l": (16.0, 11.0, 8.0), "foot_r": (-16.0, 2.0, 8.0)},
        {"at": 0.1, **SPLITS},
        {"at": 0.2, **SPLITS, "pelvis": (0.0, 0.0, -48.0), "lean": 40.0, "hand_r": (-4.0, 48.0, 74.0)},
        {"at": 0.52, **SPLITS, "pelvis": (0.0, 0.0, -47.0), "lean": 39.0, "hand_r": (-4.0, 48.0, 75.0)},
        {"at": 0.68, "pelvis": (0.0, -2.0, -16.0), "lean": 12.0, "hand_r": (-10.0, 38.0, 102.0), "blade": (0.0, 0.95, -0.2), "foot_l": (20.0, 10.0, 0.0)},
        {"at": 0.76, "foot_l": (10.0, 5.0, 7.0)},
        {"at": 0.84, "foot_l": (0.0, 0.0, 0.0), "foot_r": (-20.0, 0.0, 0.0)},
        {"at": 0.92, "foot_r": (-10.0, 0.0, 7.0)},
        {"at": 1.0, **NOTHING, **CARRIED},
    ]},
    # Sundering Throw: from behind the hip, underhand and point first, and the front leg takes the weight.
    "PM_Own_Gsword_Hurl": {"seconds": 1.1, "strike": 0.44, "lifts": 14.0, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.22, "pelvis": (-4.0, -12.0, -26.0), "hips_turn": -24.0, "chest_turn": -62.0, "lean": 18.0, **HELD, "hand_r": (-44.0, -16.0, 86.0),
         "blade": (0.08, 0.98, -0.12), "shaft_at": 22.0, "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.33, "foot_l": (4.0, 24.0, 12.0)},
        {"at": 0.44, "through": True, "pelvis": (0.0, 24.0, -24.0), "hips_turn": 8.0, "chest_turn": 14.0, "lean": 22.0, **HELD, "hand_r": (-10.0, 66.0, 100.0),
         "blade": (0.0, 1.0, 0.1), "shaft_at": 6.0, "foot_l": (6.0, 48.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.58, "pelvis": (0.0, 28.0, -20.0), "hips_turn": 12.0, "chest_turn": 24.0, "lean": 6.0, **EMPTY, "hand_r": (-10.0, 76.0, 146.0),
         "hand_l": (18.0, 74.0, 138.0), "blade": (0.0, 0.8, 0.6), "shaft_at": 6.0, "foot_l": (6.0, 48.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.76, "pelvis": (0.0, 24.0, -18.0), "lean": 8.0, "hand_r": (-16.0, 62.0, 118.0), "hand_l": (22.0, 58.0, 112.0), "foot_l": (6.0, 48.0, 0.0)},
        {"at": 0.93, "foot_l": (3.0, 24.0, 8.0)},
        {"at": 1.1, **NOTHING, **CARRIED},
    ]},
    # And back: both hands take the chain out of the air before the chest, jerk it over the right shoulder, and the sword comes into them.
    "PM_Own_Gsword_Haul": {"seconds": 0.9, "strike": None, "comes_from_another": True, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, "lean": 12.0, "chest_turn": 6.0, **EMPTY, "hand_r": (-12.0, 54.0, 122.0), "hand_l": (8.0, 60.0, 126.0), "blade": (0.0, 1.0, 0.1)},
        {"at": 0.14, "pelvis": (-2.0, -8.0, -14.0), "hips_turn": -12.0, "chest_turn": -44.0, "lean": 4.0, **EMPTY, "hand_r": (-34.0, 0.0, 160.0),
         "hand_l": (-14.0, 20.0, 148.0), "blade": (0.1, 0.9, 0.3)},
        {"at": 0.26, "pelvis": (-2.0, -8.0, -15.0), "hips_turn": -12.0, "chest_turn": -48.0, "lean": 4.0, **EMPTY, "hand_r": (-36.0, -2.0, 160.0),
         "hand_l": (-14.0, 20.0, 150.0), "blade": (0.1, 0.9, 0.3)},
        {"at": 0.42, "pelvis": (0.0, -4.0, -10.0), "hips_turn": -6.0, "chest_turn": -22.0, "lean": 2.0, **HELD, "hand_r": (-30.0, 22.0, 126.0), "blade": (0.0, 0.7, 0.7)},
        {"at": 0.9, **NOTHING, **CARRIED},
    ]},
}
