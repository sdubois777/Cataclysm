"""The clips of War's Warhammer and Greataxe, from key poses as in `tools/own_movements.py`, which says what each figure means.

`tools/generate_own_movements.py` makes them. `docs/Skill_Looks.md`, "War", says what each must show, and `tools/tests/test_own_movements.py` and
`tools/tests/test_war_heavy_movements.py` ask for what each promises. HOW LONG THE WEAPONS ARE stands beside the clips of `own_movements.py`.
The greataxe's basic attack, and a strike of either weapon that an enchantment widens, use the clips there: they are the same movements.
"""
from __future__ import annotations

from own_movements import CARRIED, HELD, NOTHING

#: ONLY THE RIGHT HAND ON THE SHAFT, the left arm where the key says.
ONE_HAND = {"by_key_r": 1.0, "by_key_l": 1.0, "on_shaft": 0.0}

#: Worldbreaker's hammer as high as it goes, held there with shaking knees.
HIGH = {**NOTHING, **HELD, "pelvis": (0.0, -4.0, -9.0), "hips_turn": -4.0, "chest_turn": -8.0, "lean": -9.0, "hand_r": (-12.0, 8.0, 186.0),
        "blade": (-0.05, -0.35, 0.95), "foot_l": (6.0, 12.0, 0.0), "foot_r": (-6.0, -10.0, 0.0)}
#: Annihilator's body: it leans back against the axe, which is far out ahead of it.
PULLED = {**NOTHING, **HELD, "pelvis": (0.0, -13.0, -17.0), "chest_turn": 8.0, "lean": -13.0, "hand_r": (0.0, 48.0, 112.0), "blade": (0.1, 1.0, -0.1),
          "foot_l": (6.0, 16.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)}
#: Shockwave Leap's end: the hammer straight down before the toes and the whole weight on its shaft.
DRIVEN = {**NOTHING, **HELD, "pelvis": (0.0, 6.0, -34.0), "chest_turn": 4.0, "lean": 40.0, "hand_r": (-4.0, 50.0, 111.0), "blade": (0.0, 0.2, -1.0),
          "foot_l": (10.0, 18.0, 0.0), "foot_r": (-10.0, 2.0, 0.0)}
#: Savage Leap's end: deep down, the axe chopped past the left hip.
CHOPPED = {**NOTHING, **HELD, "pelvis": (4.0, 4.0, -47.0), "hips_turn": 12.0, "chest_turn": 34.0, "lean": 44.0, "hand_r": (16.0, 58.0, 62.0),
           "blade": (0.32, 0.76, -0.56), "foot_l": (6.0, 34.0, 0.0), "foot_r": (-10.0, -34.0, 2.0)}
#: Shockwave Leap with the head in the floor all the way (`EPart::Ploughs`).
PLOUGHS = {**NOTHING, **HELD, "pelvis": (0.0, 6.0, -26.0), "hips_turn": -10.0, "chest_turn": -16.0, "lean": 36.0, "hand_r": (-24.0, 34.0, 88.0),
           "blade": (-0.1, -0.68, -0.72)}

CLIPS = {
    # ------------------------------------------------------------------------------------------------------------------------ THE WARHAMMER
    # Basic attack, one: the weight falls from the right shoulder, almost straight down, and the knees go with it.
    "PM_Own_Hammer_Knock": {"seconds": 0.8, "strike": 0.3, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.16, "pelvis": (-6.0, -4.0, 1.0), "hips_turn": -12.0, "chest_turn": -30.0, "lean": -9.0, **HELD, "hand_r": (-28.0, 14.0, 164.0),
         "blade": (-0.35, -0.3, 0.9), "foot_l": (4.0, 6.0, 4.0)},
        {"at": 0.3, "pelvis": (0.0, 6.0, -31.0), "hips_turn": 6.0, "chest_turn": 14.0, "lean": 30.0, **HELD, "hand_r": (-6.0, 54.0, 82.0),
         "blade": (0.05, 0.8, -0.62), "foot_l": (8.0, 20.0, 0.0), "foot_r": (-8.0, -6.0, 0.0)},
        {"at": 0.45, "pelvis": (0.0, 6.0, -33.0), "hips_turn": 6.0, "chest_turn": 14.0, "lean": 32.0, **HELD, "hand_r": (-6.0, 54.0, 80.0),
         "blade": (0.05, 0.8, -0.62), "foot_l": (8.0, 20.0, 0.0), "foot_r": (-8.0, -6.0, 0.0)},
        {"at": 0.8, **NOTHING, **CARRIED},
    ]},
    # Basic attack, two: a short knock up from beside the left knee, the legs lifting it.
    "PM_Own_Hammer_Lift": {"seconds": 0.8, "strike": 0.28, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.14, "pelvis": (4.0, 0.0, -30.0), "hips_turn": 16.0, "chest_turn": 40.0, "lean": 30.0, **HELD, "hand_r": (20.0, 38.0, 78.0),
         "blade": (0.6, 0.35, -0.7), "foot_l": (6.0, 14.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 0.28, "pelvis": (0.0, 8.0, -7.0), "hips_turn": 0.0, "chest_turn": 8.0, "lean": 4.0, **HELD, "hand_r": (-2.0, 54.0, 106.0),
         "blade": (0.1, 0.93, 0.32), "foot_l": (6.0, 14.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 0.4, "pelvis": (0.0, 6.0, -3.0), "hips_turn": -4.0, "chest_turn": -14.0, "lean": -8.0, **HELD, "hand_r": (-12.0, 40.0, 134.0),
         "blade": (-0.1, 0.35, 0.93), "foot_l": (6.0, 14.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 0.8, **NOTHING, **CARRIED},
    ]},
    # Earthquake: a full circle past the right hip, behind, over the head and down into a squat.
    "PM_Own_Hammer_Circle": {"seconds": 1.3, "strike": 0.6, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.14, "pelvis": (-2.0, 4.0, -12.0), "hips_turn": -8.0, "chest_turn": -16.0, "lean": 16.0, **HELD, "hand_r": (-28.0, 40.0, 92.0),
         "blade": (-0.25, 0.6, -0.75), "foot_l": (6.0, 10.0, 0.0), "foot_r": (-8.0, -8.0, 0.0)},
        {"at": 0.26, "pelvis": (-4.0, -4.0, -16.0), "hips_turn": -24.0, "chest_turn": -50.0, "lean": 8.0, **HELD, "hand_r": (-46.0, 6.0, 88.0),
         "blade": (-0.3, -0.6, -0.72), "foot_l": (6.0, 10.0, 0.0), "foot_r": (-8.0, -8.0, 0.0)},
        {"at": 0.37, "pelvis": (-2.0, -8.0, -2.0), "hips_turn": -20.0, "chest_turn": -44.0, "lean": -6.0, **HELD, "hand_r": (-42.0, -4.0, 136.0),
         "blade": (-0.25, -0.95, 0.25), "foot_l": (6.0, 10.0, 0.0), "foot_r": (-8.0, -8.0, 0.0)},
        {"at": 0.48, "pelvis": (0.0, -2.0, 4.0), "hips_turn": -4.0, "chest_turn": -10.0, "lean": -12.0, **HELD, "hand_r": (-12.0, 10.0, 194.0),
         "blade": (-0.05, -0.15, 1.0), "foot_l": (6.0, 10.0, 5.0), "foot_r": (-8.0, -8.0, 5.0)},
        {"at": 0.6, "pelvis": (0.0, 2.0, -52.0), "chest_turn": 6.0, "lean": 42.0, **HELD, "hand_r": (-4.0, 62.0, 48.0),
         "blade": (0.0, 0.95, -0.32), "foot_l": (14.0, 14.0, 0.0), "foot_r": (-14.0, -4.0, 0.0)},
        {"at": 0.92, "pelvis": (0.0, 2.0, -54.0), "chest_turn": 6.0, "lean": 44.0, **HELD, "hand_r": (-4.0, 62.0, 45.0),
         "blade": (0.0, 0.95, -0.32), "foot_l": (14.0, 14.0, 0.0), "foot_r": (-14.0, -4.0, 0.0)},
        {"at": 1.3, **NOTHING, **CARRIED},
    ]},
    # Worldbreaker, one: the head rests on the floor, both hands take hold, and it goes up inch by inch, dropping back a little each time.
    # ITS MARK IS WHERE THE WEIGHT IS TAKEN UP: from there on the skill counts its second and a half.
    "PM_Own_Hammer_Heaves": {"seconds": 1.3, "strike": 0.2, "goes_on": True, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.2, "pelvis": (0.0, -2.0, -34.0), "hips_turn": -4.0, "chest_turn": -8.0, "lean": 40.0, **HELD, "hand_r": (-10.0, 46.0, 66.0),
         "blade": (0.0, 0.86, -0.5), "foot_l": (6.0, 12.0, 0.0), "foot_r": (-6.0, -10.0, 0.0)},
        {"at": 0.45, "pelvis": (0.0, -6.0, -31.0), "hips_turn": -4.0, "chest_turn": -8.0, "lean": 30.0, **HELD, "hand_r": (-12.0, 40.0, 84.0),
         "blade": (0.0, 0.95, -0.2)},
        {"at": 0.52, "pelvis": (0.0, -5.0, -33.0), "lean": 32.0, "hand_r": (-12.0, 40.0, 81.0), "blade": (0.0, 0.93, -0.28)},
        {"at": 0.75, "pelvis": (0.0, -8.0, -24.0), "lean": 14.0, "hand_r": (-14.0, 34.0, 112.0), "blade": (0.0, 0.9, 0.45)},
        {"at": 0.82, "pelvis": (0.0, -7.0, -27.0), "lean": 17.0, "hand_r": (-14.0, 35.0, 107.0), "blade": (0.0, 0.93, 0.34)},
        {"at": 1.05, "pelvis": (0.0, -7.0, -15.0), "lean": 0.0, "hand_r": (-13.0, 22.0, 154.0), "blade": (-0.02, 0.35, 0.94)},
        {"at": 1.12, "pelvis": (0.0, -6.0, -18.0), "lean": 3.0, "hand_r": (-13.0, 23.0, 149.0), "blade": (-0.02, 0.42, 0.9)},
        {"at": 1.3, **HIGH},
    ]},
    # Worldbreaker, two: held up there, the knees and the shaft trembling. Played round and round until just before the blow.
    "PM_Own_Hammer_Strains": {"seconds": 0.4, "strike": None, "comes_from_another": True, "goes_on": True, "upright": True, "keys": [
        {"at": 0.0, **HIGH},
        {"at": 0.07, "pelvis": (1.0, -4.0, -11.5), "hand_r": (-10.5, 8.0, 183.5), "blade": (0.02, -0.37, 0.94)},
        {"at": 0.13, "pelvis": (-0.5, -4.0, -8.5), "hand_r": (-12.5, 8.0, 186.5), "blade": (-0.06, -0.34, 0.95)},
        {"at": 0.21, "pelvis": (-1.0, -4.0, -12.0), "hand_r": (-13.0, 8.0, 183.0), "blade": (-0.1, -0.37, 0.94)},
        {"at": 0.29, "pelvis": (0.5, -4.0, -8.5), "hand_r": (-11.5, 8.0, 186.5), "blade": (-0.03, -0.34, 0.95)},
        {"at": 0.4, **HIGH},
    ]},
    # Worldbreaker, three: all of it comes down at once, and the blow throws both boots off the floor.
    "PM_Own_Hammer_Falls": {"seconds": 1.0, "strike": 0.15, "comes_from_another": True, "lifts": 26.0, "keys": [
        {"at": 0.0, **HIGH},
        {"at": 0.15, "pelvis": (0.0, 18.0, -34.0), "chest_turn": 6.0, "lean": 54.0, **HELD, "hand_r": (-4.0, 78.0, 58.0),
         "blade": (0.0, 0.92, -0.4), "foot_l": (8.0, 20.0, 1.0), "foot_r": (-8.0, -8.0, 1.0)},
        {"at": 0.26, "pelvis": (0.0, 20.0, -20.0), "chest_turn": 6.0, "lean": 58.0, **HELD, "hand_r": (-4.0, 80.0, 60.0),
         "blade": (0.0, 0.92, -0.42), "foot_l": (8.0, 18.0, 22.0), "foot_r": (-8.0, -14.0, 24.0)},
        {"at": 0.38, "pelvis": (0.0, 16.0, -48.0), "chest_turn": 6.0, "lean": 54.0, **HELD, "hand_r": (-4.0, 78.0, 48.0),
         "blade": (0.0, 0.94, -0.36), "foot_l": (8.0, 24.0, 0.0), "foot_r": (-8.0, -12.0, 0.0)},
        {"at": 0.62, "pelvis": (0.0, 14.0, -46.0), "chest_turn": 6.0, "lean": 50.0, **HELD, "hand_r": (-4.0, 76.0, 48.0),
         "blade": (0.0, 0.94, -0.36), "foot_l": (8.0, 24.0, 0.0), "foot_r": (-8.0, -12.0, 0.0)},
        {"at": 1.0, **NOTHING, **CARRIED},
    ]},
    # Shockwave Leap through the air: upright, the hammer held straight up before the chest, and turned head down at the last moment.
    "PM_Own_Hammer_Upright": {"seconds": 0.3, "strike": None, "goes_on": True, "lands_with": "PM_Own_Hammer_Drives", "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.1, "pelvis": (0.0, 0.0, 2.0), "lean": -2.0, **HELD, "hand_r": (-10.0, 28.0, 142.0), "blade": (-0.05, 0.5, 0.86),
         "foot_l": (2.0, 4.0, 20.0), "foot_r": (-2.0, -4.0, 20.0)},
        {"at": 0.2, "pelvis": (0.0, 0.0, 4.0), "lean": -4.0, **HELD, "hand_r": (-10.0, 34.0, 168.0), "blade": (0.0, 0.97, 0.2),
         "foot_l": (4.0, 6.0, 32.0), "foot_r": (-4.0, -4.0, 32.0)},
        {"at": 0.3, **DRIVEN},
    ]},
    # Shockwave Leap as it lands: the head driven straight down, and the whole body hangs on the shaft.
    "PM_Own_Hammer_Drives": {"seconds": 1.0, "strike": 0.1, "comes_from_another": True, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, "pelvis": (0.0, 0.0, 0.0), "lean": -2.0, **HELD, "hand_r": (-8.0, 40.0, 160.0), "blade": (0.0, 0.8, -0.6),
         "hand_l": (25.0, 15.0, 100.0)},
        {"at": 0.1, **DRIVEN},
        {"at": 0.24, **DRIVEN, "pelvis": (0.0, 6.0, -38.0), "lean": 42.0, "hand_r": (-4.0, 51.0, 107.0)},
        {"at": 0.5, **DRIVEN, "pelvis": (0.0, 6.0, -38.0), "lean": 42.0, "hand_r": (-4.0, 51.0, 107.0)},
        {"at": 1.0, **NOTHING, **CARRIED},
    ]},
    # Shockwave Leap when it ploughs: a low run, the head dragged through the floor behind the right hip, and rammed in at the end.
    "PM_Own_Hammer_Ploughs": {"seconds": 0.5, "strike": None, "goes_on": True, "lands_with": "PM_Own_Hammer_Drives", "drags": True, "upright": True,
                              "lifts": 30.0, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.08, **PLOUGHS, "foot_l": (4.0, 34.0, 10.0), "foot_r": (-4.0, -26.0, 4.0)},
        {"at": 0.18, "foot_l": (4.0, -16.0, 6.0), "foot_r": (-4.0, 14.0, 22.0)},
        {"at": 0.28, "foot_l": (4.0, -26.0, 4.0), "foot_r": (-4.0, 34.0, 10.0), "pelvis": (0.0, 6.0, -26.0), "hand_r": (-24.0, 34.0, 88.0),
         "blade": (-0.1, -0.68, -0.72), "lean": 36.0},
        {"at": 0.38, "foot_l": (6.0, 14.0, 22.0), "foot_r": (-4.0, -16.0, 6.0), "pelvis": (0.0, 2.0, -14.0), "lean": 12.0,
         "hand_r": (-22.0, 34.0, 134.0), "blade": (-0.25, 0.1, 0.95)},
        {"at": 0.5, **DRIVEN},
    ]},
    # Catapult Stone: the head is wedged under the floor, the shaft pushed down as a lever until the stone jumps, and a full swing strikes it away.
    "PM_Own_Hammer_Pries": {"seconds": 1.4, "strike": 0.76, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.2, "pelvis": (0.0, 4.0, -22.0), "hips_turn": -6.0, "chest_turn": -12.0, "lean": 28.0, **HELD, "hand_r": (-14.0, 52.0, 92.0),
         "blade": (0.0, 0.6, -0.8), "foot_l": (6.0, 26.0, 0.0), "foot_r": (-8.0, -10.0, 0.0)},
        {"at": 0.34, "pelvis": (0.0, 0.0, -36.0), "hips_turn": -6.0, "chest_turn": -10.0, "lean": 42.0, **HELD, "hand_r": (-14.0, 40.0, 68.0),
         "blade": (0.0, 0.85, -0.52), "foot_l": (6.0, 26.0, 0.0), "foot_r": (-8.0, -10.0, 0.0)},
        # THE STONE IS LOOSE, and the hammer swings back out to the right.
        {"at": 0.46, "pelvis": (0.0, -2.0, -38.0), "lean": 40.0, "hand_r": (-16.0, 36.0, 64.0), "blade": (-0.15, 0.97, -0.05)},
        {"at": 0.62, "pelvis": (-6.0, -8.0, -12.0), "hips_turn": -34.0, "chest_turn": -76.0, "lean": 4.0, **HELD, "hand_r": (-50.0, -6.0, 116.0),
         "blade": (-0.55, -0.8, 0.2), "foot_l": (6.0, 26.0, 0.0), "foot_r": (-8.0, -10.0, 0.0)},
        {"at": 0.76, "through": True, "pelvis": (0.0, 12.0, -14.0), "hips_turn": 6.0, "chest_turn": 16.0, "lean": 14.0, **HELD,
         "hand_r": (-4.0, 62.0, 108.0), "blade": (0.0, 1.0, 0.1), "foot_l": (6.0, 26.0, 0.0), "foot_r": (-8.0, -10.0, 0.0)},
        {"at": 0.92, "pelvis": (6.0, 14.0, -8.0), "hips_turn": 34.0, "chest_turn": 78.0, "lean": 0.0, **HELD, "hand_r": (36.0, 34.0, 148.0),
         "blade": (0.75, -0.1, 0.65), "foot_l": (6.0, 26.0, 0.0), "foot_r": (-8.0, -10.0, 0.0)},
        {"at": 1.4, **NOTHING, **CARRIED},
    ]},
    # Warcry: the hammer planted on its head, a boot set on it, the free arm thrown wide, chest and chin forward.
    "PM_Own_Hammer_Planted": {"seconds": 1.3, "strike": None, "lifts": 26.0, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.18, "pelvis": (0.0, -2.0, -8.0), "lean": 8.0, **HELD, "hand_r": (-22.0, 44.0, 122.0), "blade": (0.02, 0.06, -1.0)},
        {"at": 0.3, "pelvis": (4.0, 0.0, -4.0), "lean": 0.0, "by_key_r": 1.0, "by_key_l": 1.0, "on_shaft": 0.0, "hand_r": (-24.0, 46.0, 122.0),
         "hand_l": (24.0, 32.0, 118.0), "blade": (0.05, 0.02, -1.0), "foot_r": (-2.0, 34.0, 25.0)},
        {"at": 0.44, "pelvis": (2.0, 9.0, -9.0), "hips_turn": -4.0, "chest_turn": 12.0, "lean": -12.0, **ONE_HAND, "hand_r": (-26.0, 46.0, 122.0),
         "hand_l": (66.0, 0.0, 142.0), "blade": (0.08, 0.02, -1.0), "foot_l": (4.0, -6.0, 0.0), "foot_r": (-4.0, 42.0, 20.0)},
        {"at": 0.62, "pelvis": (2.0, 13.0, -11.0), "lean": 6.0, "hand_l": (68.0, -6.0, 146.0)},
        {"at": 0.9, "pelvis": (2.0, 14.0, -12.0), "hips_turn": -4.0, "chest_turn": 12.0, "lean": 8.0, **ONE_HAND, "hand_r": (-26.0, 46.0, 122.0),
         "hand_l": (68.0, -8.0, 144.0), "blade": (0.08, 0.02, -1.0), "foot_l": (4.0, -6.0, 0.0), "foot_r": (-4.0, 42.0, 20.0)},
        {"at": 1.06, "foot_r": (-2.0, 22.0, 18.0)},
        {"at": 1.3, **NOTHING, **CARRIED},
    ]},
    # ------------------------------------------------------------------------------------------------------------------------- THE GREATAXE
    # Sundering Arc: the back turned to the enemy, and all of it unwinds from the heels. The axe stops at the left hip.
    "PM_Own_Axe_Unwinds": {"seconds": 1.2, "strike": 0.52, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED, "spins": 0.0},
        {"at": 0.14, "foot_l": (4.0, 10.0, 7.0)},
        {"at": 0.28, "pelvis": (-3.0, -4.0, -20.0), "hips_turn": -20.0, "chest_turn": -54.0, "lean": 14.0, **HELD, "hand_r": (-48.0, 4.0, 104.0),
         "blade": (-0.5, -0.85, 0.05), "foot_l": (6.0, 16.0, 0.0), "foot_r": (-8.0, -14.0, 0.0), "spins": -115.0},
        {"at": 0.36, "pelvis": (-3.0, -5.0, -23.0), "hips_turn": -22.0, "chest_turn": -60.0, "hand_r": (-50.0, 0.0, 102.0), "spins": -118.0},
        {"at": 0.45, "foot_r": (-8.0, -12.0, 6.0)},
        {"at": 0.52, "through": True, "pelvis": (0.0, 10.0, -23.0), "hips_turn": 4.0, "chest_turn": 10.0, "lean": 18.0, **HELD, "hand_r": (-4.0, 66.0, 100.0),
         "blade": (-0.05, 1.0, 0.0), "foot_l": (6.0, 20.0, 0.0), "foot_r": (-8.0, -10.0, 0.0), "spins": -8.0},
        {"at": 0.62, "pelvis": (5.0, 8.0, -24.0), "hips_turn": 26.0, "chest_turn": 60.0, "lean": 14.0, **HELD, "hand_r": (30.0, 34.0, 94.0),
         "blade": (0.97, 0.2, -0.05), "foot_l": (6.0, 20.0, 0.0), "foot_r": (-8.0, -10.0, 0.0), "spins": 0.0},
        # IT STOPS AT THE HIP, and does not swing on.
        {"at": 0.82, "pelvis": (5.0, 8.0, -24.0), "hips_turn": 26.0, "chest_turn": 60.0, "lean": 14.0, **HELD, "hand_r": (30.0, 33.0, 93.0),
         "blade": (0.97, 0.2, -0.05), "foot_l": (6.0, 20.0, 0.0), "foot_r": (-8.0, -10.0, 0.0), "spins": 0.0},
        {"at": 1.2, **NOTHING, **CARRIED, "spins": 0.0},
    ]},
    # Annihilator, as it begins: the axe is heaved into its circle, and the body leans back against it. ONE TURN TAKES HALF A SECOND, as in the next clip.
    "PM_Own_Axe_Pull_Begin": {"seconds": 1.0, "strike": 0.3, "goes_on": True, "lifts": 24.0, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.15, "pelvis": (-4.0, 0.0, -20.0), "hips_turn": -26.0, "chest_turn": -62.0, "lean": 14.0, **HELD, "hand_r": (-46.0, 2.0, 92.0),
         "blade": (-0.5, -0.8, -0.25), "spins": 0.0},
        {"at": 0.3, **PULLED},
        {"at": 0.4, "foot_l": (6.0, 16.0, 0.0), "foot_r": (-6.0, 0.0, 20.0)},
        {"at": 0.5, "foot_l": (6.0, 16.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 0.65, "foot_l": (6.0, 14.0, 6.0)},
        {"at": 0.8, "foot_l": (6.0, 16.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 1.0, **PULLED, "spins": 504.0},
    ]},
    # Each further turn: the right boot stamps once, and it runs on for a fifth of a second, over which the next one blends in.
    "PM_Own_Axe_Pull": {"seconds": 0.7, "strike": None, "comes_from_another": True, "goes_on": True, "lifts": 24.0, "keys": [
        {"at": 0.0, **PULLED},
        {"at": 0.1, "foot_l": (6.0, 16.0, 0.0), "foot_r": (-6.0, 0.0, 20.0), "pelvis": (0.0, -13.0, -14.0)},
        {"at": 0.2, "foot_l": (6.0, 16.0, 0.0), "foot_r": (-6.0, -8.0, 0.0), "pelvis": (0.0, -13.0, -20.0)},
        {"at": 0.35, "foot_l": (6.0, 14.0, 6.0)},
        {"at": 0.5, "foot_l": (6.0, 16.0, 0.0), "foot_r": (-6.0, -8.0, 0.0), "pelvis": (0.0, -13.0, -17.0)},
        {"at": 0.7, **PULLED, "spins": 504.0},
    ]},
    # Its last blow: the axe goes over the top and drops straight down.
    "PM_Own_Axe_Drops": {"seconds": 1.0, "strike": 0.14, "comes_from_another": True, "keys": [
        {"at": 0.0, **PULLED, "pelvis": (0.0, -6.0, 0.0), "chest_turn": -4.0, "lean": -12.0, "hand_r": (-10.0, 16.0, 190.0), "blade": (0.0, 0.1, 1.0)},
        {"at": 0.14, "pelvis": (0.0, 0.0, -46.0), "chest_turn": 6.0, "lean": 40.0, **HELD, "hand_r": (-4.0, 56.0, 74.0),
         "blade": (0.0, 0.74, -0.67), "foot_l": (14.0, 14.0, 0.0), "foot_r": (-14.0, -4.0, 0.0)},
        {"at": 0.5, "pelvis": (0.0, 0.0, -49.0), "chest_turn": 6.0, "lean": 43.0, **HELD, "hand_r": (-4.0, 56.0, 70.0),
         "blade": (0.0, 0.74, -0.67), "foot_l": (14.0, 14.0, 0.0), "foot_r": (-14.0, -4.0, 0.0)},
        {"at": 1.0, **NOTHING, **CARRIED},
    ]},
    # Savage Leap through the air: off one foot, stretched out, the axe far behind the right shoulder.
    "PM_Own_Axe_Trails": {"seconds": 0.3, "strike": None, "goes_on": True, "lands_with": "PM_Own_Axe_Chops", "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.1, "pelvis": (0.0, 4.0, -2.0), "hips_turn": -20.0, "chest_turn": -46.0, "lean": 14.0, **HELD, "hand_r": (-46.0, 0.0, 128.0),
         "blade": (-0.35, -0.9, 0.2), "foot_l": (4.0, 30.0, 22.0), "foot_r": (-4.0, -44.0, 12.0)},
        {"at": 0.2, "pelvis": (0.0, 6.0, 0.0), "hips_turn": -16.0, "chest_turn": -36.0, "lean": 4.0, **HELD, "hand_r": (-32.0, 2.0, 178.0),
         "blade": (-0.25, -0.75, 0.6), "foot_l": (6.0, 36.0, 34.0), "foot_r": (-6.0, -46.0, 28.0)},
        {"at": 0.3, **CHOPPED},
    ]},
    # Savage Leap as it lands: deep down on both legs, the axe in to the shaft beside the left hip, and torn out again.
    "PM_Own_Axe_Chops": {"seconds": 1.0, "strike": 0.1, "comes_from_another": True, "keys": [
        {"at": 0.0, **NOTHING, "pelvis": (0.0, 4.0, -8.0), "hips_turn": -14.0, "chest_turn": -30.0, "lean": 0.0, **HELD, "hand_r": (-26.0, 6.0, 182.0),
         "blade": (-0.2, -0.65, 0.7), "hand_l": (25.0, 15.0, 100.0)},
        {"at": 0.1, **CHOPPED},
        {"at": 0.46, "pelvis": (4.0, 4.0, -50.0), "hips_turn": 12.0, "chest_turn": 36.0, "lean": 46.0, "hand_r": (16.0, 58.0, 58.0),
         "blade": (0.32, 0.76, -0.56), "foot_l": (6.0, 34.0, 0.0), "foot_r": (-10.0, -34.0, 2.0)},
        {"at": 0.62, "pelvis": (0.0, -6.0, -30.0), "hips_turn": 0.0, "chest_turn": 6.0, "lean": 14.0, "hand_r": (0.0, 38.0, 96.0),
         "blade": (0.2, 0.9, -0.1), "foot_l": (6.0, 30.0, 0.0), "foot_r": (-8.0, -26.0, 1.0)},
        {"at": 1.0, **NOTHING, **CARRIED},
    ]},
    # Spinning Axe: one running step, and it is hurled from over the head with both hands.
    "PM_Own_Axe_Hurl": {"seconds": 1.1, "strike": 0.46, "lifts": 30.0, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.14, "pelvis": (0.0, 6.0, -6.0), "hips_turn": -10.0, "chest_turn": -20.0, "lean": 4.0, **HELD, "hand_r": (-20.0, 22.0, 150.0),
         "blade": (-0.15, 0.1, 1.0), "foot_r": (-2.0, 30.0, 18.0), "foot_l": (0.0, -8.0, 0.0)},
        {"at": 0.3, "pelvis": (0.0, 14.0, -2.0), "hips_turn": -8.0, "chest_turn": -14.0, "lean": -17.0, **HELD, "hand_r": (-10.0, 6.0, 190.0),
         "blade": (0.0, -0.8, 0.5), "foot_r": (-4.0, 26.0, 0.0), "foot_l": (4.0, 10.0, 18.0)},
        {"at": 0.38, "foot_l": (6.0, 52.0, 10.0)},
        {"at": 0.46, "pelvis": (0.0, 34.0, -20.0), "hips_turn": 6.0, "chest_turn": 10.0, "lean": 24.0, **HELD, "hand_r": (-6.0, 92.0, 134.0),
         "blade": (0.0, 0.95, 0.3), "foot_l": (6.0, 66.0, 0.0), "foot_r": (-4.0, 10.0, 0.0)},
        {"at": 0.58, "pelvis": (0.0, 38.0, -26.0), "hips_turn": 8.0, "chest_turn": 14.0, "lean": 42.0, **ONE_HAND, "hand_r": (-14.0, 100.0, 82.0),
         "hand_l": (22.0, 96.0, 86.0), "blade": (0.0, 0.8, -0.6), "foot_l": (6.0, 66.0, 0.0), "foot_r": (-4.0, 8.0, 0.0)},
        {"at": 0.8, "foot_l": (4.0, 34.0, 6.0), "foot_r": (-2.0, 4.0, 0.0)},
        {"at": 1.1, **NOTHING, **CARRIED},
    ]},
    # Spinning Axe as it comes back: both hands take it out of the air, and its weight swings the body half round.
    "PM_Own_Axe_Catches": {"seconds": 0.9, "strike": None, "comes_from_another": True, "keys": [
        {"at": 0.0, **NOTHING, "pelvis": (0.0, 6.0, -8.0), "hips_turn": 6.0, "chest_turn": 10.0, "lean": 8.0, **HELD, "hand_r": (-4.0, 62.0, 122.0),
         "blade": (0.0, 1.0, 0.1), "spins": 0.0},
        {"at": 0.12, "pelvis": (0.0, -6.0, -14.0), "hips_turn": -8.0, "chest_turn": -20.0, "lean": 0.0, **HELD, "hand_r": (-20.0, 40.0, 118.0),
         "blade": (-0.4, 0.9, 0.05), "foot_r": (-6.0, -8.0, 5.0), "spins": -40.0},
        {"at": 0.3, "pelvis": (-4.0, -10.0, -20.0), "hips_turn": -26.0, "chest_turn": -56.0, "lean": 4.0, **HELD, "hand_r": (-48.0, 6.0, 108.0),
         "blade": (-0.8, -0.55, 0.05), "foot_l": (6.0, 8.0, 0.0), "foot_r": (-8.0, -20.0, 0.0), "spins": -110.0},
        {"at": 0.44, "spins": -110.0, "pelvis": (-4.0, -10.0, -18.0), "hips_turn": -22.0, "chest_turn": -48.0, "hand_r": (-46.0, 8.0, 108.0)},
        {"at": 0.62, "foot_l": (4.0, 4.0, 7.0), "foot_r": (-4.0, -8.0, 0.0)},
        {"at": 0.9, **NOTHING, **CARRIED, "spins": 0.0},
    ]},
    # Blood Frenzy: the axe points from one enemy to the next, right to left, as if counting them, and is then gripped low before the knees.
    "PM_Own_Axe_Counts": {"seconds": 1.4, "strike": None, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.2, "hips_turn": -8.0, "chest_turn": -26.0, "lean": 4.0, **ONE_HAND, "hand_r": (-46.0, 44.0, 132.0), "hand_l": (26.0, -4.0, 98.0),
         "blade": (-0.55, 0.85, 0.05), "pelvis": (0.0, 2.0, -6.0), "foot_l": (4.0, 10.0, 0.0)},
        {"at": 0.32, "hand_r": (-45.0, 46.0, 132.0), "blade": (-0.52, 0.87, 0.02), "chest_turn": -25.0},
        {"at": 0.42, "chest_turn": -6.0, "hand_r": (-26.0, 58.0, 133.0), "blade": (-0.05, 1.0, 0.06)},
        {"at": 0.54, "chest_turn": -5.0, "hand_r": (-26.0, 59.0, 132.0), "blade": (-0.02, 1.0, 0.02)},
        {"at": 0.64, "hips_turn": 6.0, "chest_turn": 20.0, "hand_r": (0.0, 58.0, 134.0), "blade": (0.6, 0.8, 0.06)},
        {"at": 0.76, "chest_turn": 21.0, "hand_r": (1.0, 58.0, 133.0), "blade": (0.62, 0.8, 0.02), "by_key_l": 1.0, "on_shaft": 0.0, "by_key_r": 1.0,
         "hand_l": (26.0, -4.0, 98.0), "lean": 4.0},
        {"at": 0.98, "pelvis": (0.0, 0.0, -24.0), "hips_turn": -6.0, "chest_turn": -14.0, "lean": 26.0, **HELD, "hand_r": (-18.0, 42.0, 76.0),
         "blade": (0.45, 0.85, -0.25), "foot_l": (8.0, 12.0, 0.0), "foot_r": (-8.0, -6.0, 0.0)},
        {"at": 1.14, "pelvis": (0.0, 0.0, -25.0), "hips_turn": -6.0, "chest_turn": -14.0, "lean": 27.0, **HELD, "hand_r": (-18.0, 42.0, 74.0),
         "blade": (0.45, 0.85, -0.25), "foot_l": (8.0, 12.0, 0.0), "foot_r": (-8.0, -6.0, 0.0)},
        {"at": 1.4, **NOTHING, **CARRIED},
    ]},
}
