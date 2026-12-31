"""The clips of the Demonic Axe, Fist, Greatsword, Spear, Sword, Staff, Wand and Whip and of the aura, from key poses as in `tools/own_movements.py`, which says what each figure means.

`tools/generate_own_movements.py` makes them. `docs/Skill_Looks.md` says what each must show. The one-handed axe is `Hatchet` here, because
`PM_Own_Axe_...` are the greataxe's. The Fist's basic attack uses the punches in `tools/own_movements_void.py`, which are for everybody, and
the Whip's uses the cracks there.
"""
from __future__ import annotations

from own_movements import NOTHING

ARMS = {"by_key_r": 1.0, "by_key_l": 1.0}
#: A one-handed axe at rest, and bare hands at rest, near the standing pose's so that the way into a movement is short.
AXE = {"hand_r": (-30.0, 2.0, 95.0), "hand_l": (25.0, 15.0, 100.0), "blade": (0.0, 1.0, 0.3)}
BARE = {"hand_r": (-26.0, 8.0, 96.0), "hand_l": (26.0, 18.0, 96.0), "blade": (0.0, 1.0, 0.1)}

#: Emberhaul: dragged by the cord, the body leaning back against it, both hands on it, the feet sliding ahead.
DRAGGED = {"pelvis": (0.0, -16.0, -24.0), "hips_turn": -10.0, "chest_turn": -16.0, "lean": -20.0, **ARMS, "hand_r": (-10.0, 48.0, 116.0),
           "hand_l": (6.0, 38.0, 110.0), "blade": (0.0, 1.0, 0.1), "foot_l": (6.0, 30.0, 0.0), "foot_r": (-6.0, 6.0, 0.0)}
#: And as it arrives: the feet catch, both hands on the haft.
CATCHES = {"pelvis": (0.0, 10.0, -26.0), "hips_turn": 6.0, "chest_turn": 14.0, "lean": 22.0, **ARMS, "hand_r": (-4.0, 58.0, 112.0),
           "hand_l": (8.0, 48.0, 102.0), "blade": (0.0, 1.0, 0.2), "foot_l": (6.0, 30.0, 0.0), "foot_r": (-6.0, 0.0, 0.0)}
#: Cinder Rush: bent low, the left shoulder first, both fists tight at the ribs.
RUSHES = {"pelvis": (0.0, 6.0, -22.0), "hips_turn": -12.0, "chest_turn": -46.0, "lean": 48.0, **ARMS, "hand_r": (-26.0, 18.0, 92.0),
          "hand_l": (12.0, 46.0, 104.0), "blade": (0.1, 0.9, 0.3)}
#: Living Pyre: the arms thrown wide, the head back.
WIDE_OPEN = {"pelvis": (0.0, 5.0, -10.0), "hips_turn": 0.0, "chest_turn": 0.0, "lean": -24.0, **ARMS, "hand_r": (-66.0, 6.0, 132.0),
             "hand_l": (66.0, 6.0, 132.0), "blade": (-0.8, 0.2, 0.5), "foot_l": (9.0, 6.0, 0.0), "foot_r": (-9.0, -6.0, 0.0)}

BOTH = {"by_key_r": 1.0, "on_shaft": 1.0}
#: A two-handed weapon carried across the body, as the warhammer is (`own_movements.CARRIED`). THE LEFT HAND IS ON THE SPEAR AHEAD OF THE RIGHT
#: ONE and stays where it is while the right one drives the shaft through it, so `shaft_at` grows less as the spear goes forward.
LONG = {"hand_r": (-28.0, 18.0, 104.0), "hand_l": (25.0, 15.0, 100.0), "blade": (0.1, 0.6, 0.8)}
#: Unbroken: the feet wide, the knees bent, the greatsword upright before the chest.
PLANTED = {"pelvis": (0.0, -2.0, -14.0), "hips_turn": 0.0, "chest_turn": 6.0, "lean": 8.0, **BOTH, "hand_r": (-6.0, 40.0, 108.0),
           "blade": (0.05, 0.15, 1.0), "foot_l": (12.0, 10.0, 0.0), "foot_r": (-12.0, -8.0, 0.0)}
#: AND ITS FEET, for a cut that is made out of that stance: "it fights without moving them".
FEET_SET = {key: PLANTED[key] for key in ("foot_l", "foot_r")}
#: Backswing: turned far to the right on bent knees, the greatsword behind the hip.
DRAWN = {"pelvis": (-6.0, -12.0, -22.0), "hips_turn": -40.0, "chest_turn": -84.0, "lean": 14.0, **BOTH, "hand_r": (-50.0, -12.0, 100.0),
         "blade": (-0.3, -1.0, 0.05), "foot_l": (6.0, 26.0, 0.0), "foot_r": (-6.0, -12.0, 0.0)}
#: The Whole Weight: the greatsword straight up over the head, the whole body stretched under it.
RAISED = {"pelvis": (0.0, -4.0, -3.0), "hips_turn": -6.0, "chest_turn": -8.0, "lean": -12.0, **BOTH, "hand_r": (-8.0, 14.0, 188.0),
          "blade": (0.0, -0.25, 1.0), "foot_l": (6.0, 22.0, 0.0), "foot_r": (-8.0, -14.0, 0.0)}
#: Inexorable: bent forward behind the lowered greatsword, its point ahead and near the floor.
BEHIND_IT = {"pelvis": (0.0, 4.0, -20.0), "hips_turn": -4.0, "chest_turn": -10.0, "lean": 34.0, **BOTH, "hand_r": (-6.0, 54.0, 84.0),
             "blade": (0.05, 1.0, -0.3)}
#: Nail Down: running, the spear level at the hip.
LEVELLED = {"pelvis": (0.0, 8.0, -20.0), "hips_turn": -14.0, "chest_turn": -24.0, "lean": 28.0, **BOTH, "hand_r": (-24.0, 18.0, 96.0),
            "blade": (0.2, 1.0, 0.0), "shaft_at": 40.0}
STRIDES = {"foot_l": (2.0, 40.0, 6.0), "foot_r": (-2.0, -30.0, 12.0)}
#: And as the run ends: the spear driven down through the enemy into the floor.
NAILED = {"pelvis": (0.0, 12.0, -34.0), "hips_turn": 4.0, "chest_turn": 8.0, "lean": 44.0, **BOTH, "hand_r": (-6.0, 56.0, 96.0),
          "blade": (0.05, 0.55, -0.85), "shaft_at": 26.0, "foot_l": (6.0, 36.0, 0.0), "foot_r": (-8.0, -14.0, 0.0)}

#: Flashpoint: bent far forward in the run, the sword drawn back beside the hip with its point ahead.
DARTS = {"pelvis": (0.0, 8.0, -26.0), "hips_turn": -18.0, "chest_turn": -46.0, "lean": 40.0, **ARMS, "hand_r": (-32.0, -4.0, 86.0),
         "hand_l": (20.0, 44.0, 96.0), "blade": (0.15, 1.0, 0.0)}
#: Its long, low stride.
LOW_STRIDES = {"foot_l": (2.0, 44.0, 8.0), "foot_r": (0.0, -30.0, 8.0)}
#: And at the end of it: the whole arm and the sword straight ahead.
THRUST = {"pelvis": (0.0, 20.0, -32.0), "hips_turn": 16.0, "chest_turn": 34.0, "lean": 24.0, **ARMS, "hand_r": (0.0, 90.0, 112.0),
          "hand_l": (40.0, -20.0, 96.0), "blade": (0.0, 1.0, 0.0), "foot_l": (4.0, -12.0, 0.0), "foot_r": (0.0, 46.0, 0.0)}
#: Vesselstep: the staff's foot struck on the floor before the body, upright.
STRUCK = {"pelvis": (0.0, 2.0, -26.0), "hips_turn": 0.0, "chest_turn": -4.0, "lean": 20.0, **BOTH, "hand_r": (-10.0, 42.0, 92.0),
          "blade": (0.0, 0.12, 1.0), "shaft_at": 22.0, "foot_l": (8.0, 16.0, 0.0), "foot_r": (-8.0, -10.0, 0.0)}

#: Reel: pulled along behind the outstretched arm with the whip in it, flat and stretched, the feet sliding after the body.
REELED = {"pelvis": (0.0, 12.0, -26.0), "hips_turn": 16.0, "chest_turn": 34.0, "lean": 36.0, **ARMS, "hand_r": (-4.0, 88.0, 124.0),
          "hand_l": (40.0, -22.0, 94.0), "blade": (0.0, 1.0, 0.05), "foot_l": (4.0, -8.0, 4.0), "foot_r": (-4.0, -34.0, 8.0)}
#: And as it ends: the feet catch, and the whip's hand goes down past the hip.
REELED_IN = {"pelvis": (0.0, 6.0, -28.0), "hips_turn": 2.0, "chest_turn": 6.0, "lean": 24.0, **ARMS, "hand_r": (-30.0, 38.0, 92.0),
             "hand_l": (40.0, 24.0, 98.0), "blade": (0.0, 0.8, -0.3), "foot_l": (6.0, 30.0, 0.0), "foot_r": (-6.0, -4.0, 0.0)}
#: Foul Wake: gliding backward out of the smoke, low, the weight on the foot behind and the wand still far to the right.
SLIPS = {"pelvis": (0.0, -10.0, -24.0), "hips_turn": -18.0, "chest_turn": -44.0, "lean": 20.0, **ARMS, "hand_r": (-52.0, 30.0, 112.0),
         "hand_l": (30.0, 26.0, 118.0), "blade": (-0.8, 0.6, 0.1), "foot_l": (6.0, 24.0, 0.0), "foot_r": (-6.0, -26.0, 0.0)}

CLIPS = {
    # ------------------------------------------------------------------ THE AXE
    # Basic attack, one: a chop down from above the right shoulder, the left foot stepping into it.
    "PM_Own_Hatchet_Chop": {"seconds": 0.7, "strike": 0.26, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.13, "pelvis": (-2.0, -6.0, -3.0), "hips_turn": -16.0, "chest_turn": -38.0, "lean": -8.0, **ARMS, "hand_r": (-34.0, -4.0, 178.0),
         "hand_l": (16.0, 40.0, 122.0), "blade": (-0.1, -0.7, 0.7), "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.2, "foot_l": (2.0, 14.0, 7.0)},
        {"at": 0.26, "through": True, "pelvis": (0.0, 14.0, -16.0), "hips_turn": 12.0, "chest_turn": 26.0, "lean": 24.0, **ARMS,
         "hand_r": (0.0, 74.0, 116.0), "hand_l": (36.0, 4.0, 108.0), "blade": (0.1, 1.0, -0.1), "foot_l": (4.0, 26.0, 0.0)},
        {"at": 0.36, "pelvis": (2.0, 15.0, -20.0), "hips_turn": 18.0, "chest_turn": 40.0, "lean": 32.0, **ARMS, "hand_r": (20.0, 60.0, 74.0),
         "hand_l": (40.0, -6.0, 104.0), "blade": (0.4, 0.7, -0.6), "foot_l": (4.0, 26.0, 0.0)},
        {"at": 0.54, "foot_l": (2.0, 12.0, 6.0)},
        {"at": 0.7, **NOTHING, **AXE},
    ]},
    # Basic attack, two: a cut across from the left hip to the far right, the right foot stepping into it.
    "PM_Own_Hatchet_Cut": {"seconds": 0.7, "strike": 0.26, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.13, "pelvis": (3.0, -4.0, -8.0), "hips_turn": 20.0, "chest_turn": 50.0, "lean": 8.0, **ARMS, "hand_r": (34.0, 28.0, 112.0),
         "hand_l": (44.0, 6.0, 122.0), "blade": (0.9, -0.1, 0.2), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.2, "foot_r": (0.0, 14.0, 7.0)},
        {"at": 0.26, "through": True, "pelvis": (0.0, 10.0, -14.0), "hips_turn": -4.0, "chest_turn": -6.0, "lean": 14.0, **ARMS,
         "hand_r": (-6.0, 76.0, 118.0), "hand_l": (34.0, 18.0, 112.0), "blade": (0.1, 1.0, 0.0), "foot_r": (0.0, 26.0, 0.0)},
        {"at": 0.37, "pelvis": (-3.0, 10.0, -12.0), "hips_turn": -22.0, "chest_turn": -50.0, "lean": 10.0, **ARMS, "hand_r": (-66.0, 34.0, 124.0),
         "hand_l": (12.0, 40.0, 112.0), "blade": (-0.9, 0.4, 0.1), "foot_r": (0.0, 26.0, 0.0)},
        {"at": 0.54, "foot_r": (0.0, 12.0, 6.0)},
        {"at": 0.7, **NOTHING, **AXE},
    ]},
    # Butcher's Heat: both arms shaken loose, down and out, twice, and the axe gripped hard before the chest.
    "PM_Own_Hatchet_Heat": {"seconds": 1.0, "strike": None, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.12, "lean": 8.0, **ARMS, "hand_r": (-44.0, 10.0, 84.0), "hand_l": (44.0, 10.0, 84.0), "blade": (-0.3, 0.8, -0.5)},
        {"at": 0.21, "lean": 4.0, **ARMS, "hand_r": (-34.0, 14.0, 96.0), "hand_l": (34.0, 14.0, 96.0), "blade": (0.1, 1.0, 0.2)},
        {"at": 0.3, "lean": 9.0, **ARMS, "hand_r": (-45.0, 8.0, 83.0), "hand_l": (45.0, 8.0, 83.0), "blade": (-0.3, 0.8, -0.5)},
        {"at": 0.5, "pelvis": (0.0, 2.0, -9.0), "chest_turn": 6.0, "lean": 16.0, **ARMS, "hand_r": (-14.0, 40.0, 114.0), "hand_l": (12.0, 40.0, 106.0),
         "blade": (0.3, 0.3, 0.9), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.76, "pelvis": (0.0, 2.0, -11.0), "chest_turn": 6.0, "lean": 19.0, **ARMS, "hand_r": (-13.0, 38.0, 112.0), "hand_l": (11.0, 38.0, 104.0),
         "blade": (0.3, 0.3, 0.9), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 1.0, **NOTHING, **AXE},
    ]},
    # Carom: thrown overarm, a long step into it.
    "PM_Own_Hatchet_Throw": {"seconds": 0.9, "strike": 0.36, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.18, "pelvis": (-4.0, -12.0, -8.0), "hips_turn": -34.0, "chest_turn": -74.0, "lean": -10.0, **ARMS, "hand_r": (-36.0, -34.0, 162.0),
         "hand_l": (10.0, 58.0, 138.0), "blade": (-0.1, -0.9, 0.4), "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.27, "foot_l": (4.0, 22.0, 9.0)},
        {"at": 0.36, "through": True, "pelvis": (0.0, 20.0, -16.0), "hips_turn": 14.0, "chest_turn": 34.0, "lean": 20.0, **ARMS,
         "hand_r": (-4.0, 82.0, 150.0), "hand_l": (40.0, 0.0, 104.0), "blade": (0.0, 1.0, 0.2), "foot_l": (6.0, 42.0, 0.0), "foot_r": (-2.0, 0.0, 0.0)},
        {"at": 0.48, "pelvis": (2.0, 22.0, -20.0), "hips_turn": 24.0, "chest_turn": 56.0, "lean": 32.0, **ARMS, "hand_r": (28.0, 64.0, 86.0),
         "hand_l": (42.0, -14.0, 100.0), "blade": (0.5, 0.7, -0.4), "foot_l": (6.0, 42.0, 0.0), "foot_r": (-2.0, 0.0, 0.0)},
        {"at": 0.68, "foot_l": (3.0, 20.0, 8.0)},
        {"at": 0.9, **NOTHING, **AXE},
    ]},
    # AND CAUGHT as it comes back: the hand goes out to meet it, and gives way with it. Nothing below the hips.
    "PM_Own_Hatchet_Catch": {"seconds": 0.5, "strike": None, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.1, "chest_turn": 14.0, "hips_turn": 0.0, "lean": 4.0, **ARMS, "hand_r": (-22.0, 58.0, 134.0), "hand_l": (30.0, 10.0, 104.0),
         "blade": (-0.2, 0.5, 0.9)},
        {"at": 0.22, "chest_turn": -34.0, "hips_turn": 0.0, "lean": -4.0, **ARMS, "hand_r": (-48.0, 0.0, 122.0), "hand_l": (22.0, 28.0, 108.0),
         "blade": (-0.3, 0.2, 1.0)},
        {"at": 0.5, **NOTHING, **AXE},
    ]},
    # Butcher's Bill: SHORT THROWS WITHOUT A PAUSE, right and left in turn. Each ends with the other arm drawn back.
    "PM_Own_Hatchet_Right": {"seconds": 0.4, "strike": 0.1, "comes_from_another": True, "goes_on": True, "keys": [
        {"at": 0.0, **NOTHING, "pelvis": (0.0, 0.0, -12.0), "hips_turn": -14.0, "chest_turn": -40.0, "lean": 8.0, **ARMS, "hand_r": (-40.0, -16.0, 146.0),
         "hand_l": (14.0, 54.0, 124.0), "blade": (-0.2, -0.6, 0.8), "foot_l": (8.0, 12.0, 0.0), "foot_r": (-8.0, -12.0, 0.0)},
        {"at": 0.1, "through": True, "pelvis": (0.0, 5.0, -14.0), "hips_turn": 8.0, "chest_turn": 22.0, "lean": 16.0, **ARMS, "hand_r": (-10.0, 80.0, 132.0),
         "hand_l": (36.0, 14.0, 118.0), "blade": (0.0, 1.0, 0.0), "foot_l": (8.0, 12.0, 0.0), "foot_r": (-8.0, -12.0, 0.0)},
        {"at": 0.24, "pelvis": (0.0, 0.0, -12.0), "hips_turn": 14.0, "chest_turn": 40.0, "lean": 8.0, **ARMS, "hand_r": (-14.0, 54.0, 124.0),
         "hand_l": (40.0, -16.0, 146.0), "blade": (0.2, 0.9, 0.3), "foot_l": (8.0, 12.0, 0.0), "foot_r": (-8.0, -12.0, 0.0)},
        {"at": 0.4, "pelvis": (0.0, 0.0, -12.0), "hips_turn": 14.0, "chest_turn": 40.0, "lean": 8.0, **ARMS, "hand_r": (-14.0, 54.0, 122.0),
         "hand_l": (40.0, -16.0, 144.0), "blade": (0.2, 0.9, 0.3), "foot_l": (8.0, 12.0, 0.0), "foot_r": (-8.0, -12.0, 0.0)},
    ]},
    "PM_Own_Hatchet_Left": {"seconds": 0.4, "strike": 0.1, "comes_from_another": True, "goes_on": True, "keys": [
        {"at": 0.0, **NOTHING, "pelvis": (0.0, 0.0, -12.0), "hips_turn": 14.0, "chest_turn": 40.0, "lean": 8.0, **ARMS, "hand_r": (-14.0, 54.0, 124.0),
         "hand_l": (40.0, -16.0, 146.0), "blade": (0.2, 0.9, 0.3), "foot_l": (8.0, 12.0, 0.0), "foot_r": (-8.0, -12.0, 0.0)},
        {"at": 0.1, "through": True, "pelvis": (0.0, 5.0, -14.0), "hips_turn": -8.0, "chest_turn": -22.0, "lean": 16.0, **ARMS, "hand_l": (10.0, 80.0, 132.0),
         "hand_r": (-36.0, 14.0, 118.0), "blade": (-0.2, 0.7, 0.6), "foot_l": (8.0, 12.0, 0.0), "foot_r": (-8.0, -12.0, 0.0)},
        {"at": 0.24, "pelvis": (0.0, 0.0, -12.0), "hips_turn": -14.0, "chest_turn": -40.0, "lean": 8.0, **ARMS, "hand_l": (14.0, 54.0, 124.0),
         "hand_r": (-40.0, -16.0, 146.0), "blade": (-0.2, -0.6, 0.8), "foot_l": (8.0, 12.0, 0.0), "foot_r": (-8.0, -12.0, 0.0)},
        {"at": 0.4, "pelvis": (0.0, 0.0, -12.0), "hips_turn": -14.0, "chest_turn": -40.0, "lean": 8.0, **ARMS, "hand_l": (14.0, 54.0, 122.0),
         "hand_r": (-40.0, -16.0, 144.0), "blade": (-0.2, -0.6, 0.8), "foot_l": (8.0, 12.0, 0.0), "foot_r": (-8.0, -12.0, 0.0)},
    ]},
    # Emberhaul's way, 0.3 seconds: the axe is thrown from the hip, and the cord it left drags the body after it on sliding feet.
    "PM_Own_Hatchet_Haul": {"seconds": 0.3, "strike": None, "goes_on": True, "drags": True, "lands_with": "PM_Own_Hatchet_Haul_End",
                             "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.07, "pelvis": (0.0, 8.0, -14.0), "hips_turn": 10.0, "chest_turn": 26.0, "lean": 16.0, **ARMS, "hand_r": (-4.0, 78.0, 122.0),
         "hand_l": (32.0, 12.0, 108.0), "blade": (0.0, 1.0, 0.1), "foot_l": (2.0, 12.0, 4.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.14, **DRAGGED},
        {"at": 0.22, **DRAGGED},
        {"at": 0.3, **CATCHES},
    ]},
    # And at the enemy: the feet catch, both hands on the haft, and the axe is torn back out of it.
    "PM_Own_Hatchet_Haul_End": {"seconds": 0.8, "strike": 0.1, "comes_from_another": True, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **DRAGGED},
        {"at": 0.1, **CATCHES},
        {"at": 0.24, "pelvis": (0.0, 8.0, -26.0), "hips_turn": 4.0, "chest_turn": 8.0, "lean": 20.0, **ARMS, "hand_r": (-6.0, 56.0, 112.0),
         "hand_l": (6.0, 46.0, 102.0), "blade": (0.0, 1.0, 0.3), "foot_l": (6.0, 30.0, 0.0), "foot_r": (-6.0, 0.0, 0.0)},
        {"at": 0.4, "pelvis": (-2.0, -8.0, -14.0), "hips_turn": -20.0, "chest_turn": -48.0, "lean": -6.0, **ARMS, "hand_r": (-52.0, -4.0, 128.0),
         "hand_l": (14.0, 40.0, 112.0), "blade": (-0.3, 0.5, 0.8), "foot_l": (6.0, 30.0, 0.0), "foot_r": (-6.0, 0.0, 0.0)},
        {"at": 0.6, "foot_l": (3.0, 14.0, 7.0)},
        {"at": 0.8, **NOTHING, **AXE},
    ]},
    # Harrower: low and hard, with one arm, from behind the hip and under the shoulder.
    "PM_Own_Hatchet_Low": {"seconds": 0.8, "strike": 0.3, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.15, "pelvis": (-4.0, -10.0, -22.0), "hips_turn": -34.0, "chest_turn": -76.0, "lean": 20.0, **ARMS, "hand_r": (-52.0, -40.0, 88.0),
         "hand_l": (6.0, 50.0, 112.0), "blade": (-0.4, -0.8, 0.1), "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.23, "foot_l": (4.0, 24.0, 7.0)},
        {"at": 0.3, "through": True, "pelvis": (0.0, 20.0, -32.0), "hips_turn": 16.0, "chest_turn": 34.0, "lean": 34.0, **ARMS,
         "hand_r": (-6.0, 88.0, 88.0), "hand_l": (44.0, -8.0, 96.0), "blade": (0.0, 1.0, 0.0), "foot_l": (6.0, 44.0, 0.0), "foot_r": (-4.0, -8.0, 0.0)},
        {"at": 0.42, "pelvis": (2.0, 22.0, -32.0), "hips_turn": 26.0, "chest_turn": 60.0, "lean": 34.0, **ARMS, "hand_r": (40.0, 62.0, 112.0),
         "hand_l": (44.0, -20.0, 92.0), "blade": (0.8, 0.5, 0.3), "foot_l": (6.0, 44.0, 0.0), "foot_r": (-4.0, -8.0, 0.0)},
        {"at": 0.62, "foot_l": (3.0, 20.0, 7.0)},
        {"at": 0.8, **NOTHING, **AXE},
    ]},

    # ------------------------------------------------------------------ THE FIST
    # Martyr's Ember: both arms crossed over the chest and tightened, the body closing round them.
    "PM_Own_Fist_Cross": {"seconds": 0.9, "strike": None, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.18, "lean": -8.0, **ARMS, "hand_r": (-48.0, 26.0, 118.0), "hand_l": (48.0, 26.0, 118.0), "blade": (-0.4, 0.8, 0.4)},
        {"at": 0.36, "pelvis": (0.0, 0.0, -8.0), "lean": 18.0, **ARMS, "hand_r": (13.0, 30.0, 124.0), "hand_l": (-13.0, 25.0, 118.0), "blade": (0.6, 0.2, 0.8)},
        {"at": 0.62, "pelvis": (0.0, 0.0, -12.0), "lean": 26.0, **ARMS, "hand_r": (16.0, 28.0, 122.0), "hand_l": (-16.0, 23.0, 116.0), "blade": (0.6, 0.2, 0.8)},
        {"at": 0.9, **NOTHING, **BARE},
    ]},
    # Searing Hook: wound up low, almost at the floor behind the hip, and one wide hook with the whole body behind it.
    "PM_Own_Fist_Sear": {"seconds": 1.0, "strike": 0.42, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.24, "pelvis": (-6.0, -12.0, -34.0), "hips_turn": -38.0, "chest_turn": -86.0, "lean": 26.0, **ARMS, "hand_r": (-54.0, -38.0, 66.0),
         "hand_l": (2.0, 44.0, 122.0), "blade": (-0.5, -0.4, -0.3), "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.34, "foot_l": (4.0, 22.0, 8.0)},
        {"at": 0.42, "through": True, "pelvis": (0.0, 20.0, -20.0), "hips_turn": 12.0, "chest_turn": 24.0, "lean": 18.0, **ARMS,
         "hand_r": (-8.0, 84.0, 134.0), "hand_l": (40.0, 0.0, 118.0), "blade": (0.4, 0.9, 0.1), "foot_l": (6.0, 40.0, 0.0), "foot_r": (-2.0, 0.0, 0.0)},
        {"at": 0.56, "pelvis": (4.0, 22.0, -18.0), "hips_turn": 34.0, "chest_turn": 80.0, "lean": 14.0, **ARMS, "hand_r": (54.0, 40.0, 146.0),
         "hand_l": (40.0, -26.0, 112.0), "blade": (0.9, 0.0, 0.3), "foot_l": (6.0, 40.0, 0.0), "foot_r": (-2.0, 0.0, 0.0)},
        {"at": 0.78, "foot_l": (3.0, 18.0, 8.0)},
        {"at": 1.0, **NOTHING, **BARE},
    ]},
    # Living Pyre: drawn together, then the arms thrown wide and the head back.
    "PM_Own_Fist_Pyre": {"seconds": 1.1, "strike": None, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.2, "pelvis": (0.0, 0.0, -20.0), "lean": 34.0, **ARMS, "hand_r": (-10.0, 34.0, 104.0), "hand_l": (10.0, 34.0, 104.0), "blade": (0.5, 0.5, 0.4)},
        {"at": 0.42, **WIDE_OPEN},
        {"at": 0.76, **WIDE_OPEN, "lean": -27.0},
        {"at": 1.1, **NOTHING, **BARE},
    ]},
    # Cinder Rush: THE WHOLE RUN, two strides, over and over (`Held`): its last pose is its first.
    "PM_Own_Fist_Rush": {"seconds": 0.5, "strike": None, "comes_from_another": True, "goes_on": True, "lifts": 40.0, "keys": [
        {"at": 0.0, **NOTHING, **RUSHES, "foot_l": (0.0, 46.0, 4.0), "foot_r": (0.0, -40.0, 14.0)},
        {"at": 0.125, "pelvis": (0.0, 6.0, -27.0), "foot_l": (0.0, 4.0, 0.0), "foot_r": (0.0, 0.0, 30.0)},
        {"at": 0.25, "pelvis": (0.0, 6.0, -22.0), "chest_turn": -40.0, "foot_l": (0.0, -40.0, 14.0), "foot_r": (0.0, 46.0, 4.0)},
        {"at": 0.375, "pelvis": (0.0, 6.0, -27.0), "foot_l": (0.0, 0.0, 30.0), "foot_r": (0.0, 4.0, 0.0)},
        {"at": 0.5, **NOTHING, **RUSHES, "foot_l": (0.0, 46.0, 4.0), "foot_r": (0.0, -40.0, 14.0)},
    ]},
    # AS A WAVE THAT RUNS AHEAD ALONE, its skill enchantment: the user stands and pushes with both arms.
    "PM_Own_Fist_Shove": {"seconds": 0.8, "strike": 0.26, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.15, "pelvis": (0.0, -10.0, -12.0), "lean": -4.0, **ARMS, "hand_r": (-24.0, 14.0, 124.0), "hand_l": (24.0, 14.0, 124.0),
         "blade": (0.0, 0.5, 0.9), "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.21, "foot_l": (4.0, 20.0, 8.0)},
        {"at": 0.26, "pelvis": (0.0, 18.0, -22.0), "lean": 24.0, **ARMS, "hand_r": (-14.0, 86.0, 120.0), "hand_l": (14.0, 86.0, 120.0),
         "blade": (0.0, 0.7, 0.7), "foot_l": (6.0, 38.0, 0.0), "foot_r": (-4.0, -4.0, 0.0)},
        {"at": 0.44, "pelvis": (0.0, 20.0, -23.0), "lean": 26.0, **ARMS, "hand_r": (-16.0, 88.0, 118.0), "hand_l": (16.0, 88.0, 118.0),
         "blade": (0.0, 0.7, 0.7), "foot_l": (6.0, 38.0, 0.0), "foot_r": (-4.0, -4.0, 0.0)},
        {"at": 0.62, "foot_l": (3.0, 18.0, 7.0)},
        {"at": 0.8, **NOTHING, **BARE},
    ]},
    # Blood Pyre: the open hand scooped up from the hip and the blood hurled out of it, up and away.
    "PM_Own_Fist_Hurl": {"seconds": 0.9, "strike": 0.32, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.17, "pelvis": (-4.0, -10.0, -20.0), "hips_turn": -28.0, "chest_turn": -62.0, "lean": 12.0, **ARMS, "hand_r": (-46.0, -32.0, 80.0),
         "hand_l": (14.0, 46.0, 116.0), "blade": (-0.3, 0.2, 0.6), "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.25, "foot_l": (4.0, 18.0, 7.0)},
        {"at": 0.32, "through": True, "pelvis": (0.0, 14.0, -14.0), "hips_turn": 10.0, "chest_turn": 26.0, "lean": 6.0, **ARMS,
         "hand_r": (-10.0, 78.0, 138.0), "hand_l": (40.0, 2.0, 106.0), "blade": (0.0, 0.7, 0.8), "foot_l": (4.0, 32.0, 0.0)},
        {"at": 0.46, "pelvis": (2.0, 15.0, -10.0), "hips_turn": 18.0, "chest_turn": 42.0, "lean": -4.0, **ARMS, "hand_r": (6.0, 62.0, 178.0),
         "hand_l": (42.0, -8.0, 104.0), "blade": (0.2, 0.2, 1.0), "foot_l": (4.0, 32.0, 0.0)},
        {"at": 0.7, "foot_l": (2.0, 15.0, 7.0)},
        {"at": 0.9, **NOTHING, **BARE},
    ]},

    # ------------------------------------------------------------------ THE GREATSWORD
    # Basic attack, one: a long cut slanting down from the right shoulder to the left foot.
    "PM_Own_Greatsword_Slant": {"seconds": 0.8, "strike": 0.3, "keys": [
        {"at": 0.0, **NOTHING, **LONG},
        # WOUND UP over the right shoulder, the weight on the right foot, and THE LEFT FOOT IN THE AIR on its way forward: until 2026-12-30 it was
        # pushed 26 cm along the floor and back (53 cm of sliding in all, measured on the body of `tools/tests/test_own_movements.py`).
        {"at": 0.15, "pelvis": (-4.0, -8.0, -4.0), "hips_turn": -24.0, "chest_turn": -60.0, "lean": -6.0, **BOTH, "hand_r": (-38.0, -2.0, 164.0),
         "blade": (-0.4, -0.8, 0.7), "foot_l": (2.0, 14.0, 8.0)},
        {"at": 0.27, "foot_l": (4.0, 30.0, 0.0)},
        {"at": 0.3, "through": True, "pelvis": (0.0, 12.0, -16.0), "hips_turn": 8.0, "chest_turn": 16.0, "lean": 20.0, **BOTH, "hand_r": (-4.0, 66.0, 110.0),
         "blade": (0.05, 1.0, -0.05)},
        {"at": 0.43, "pelvis": (4.0, 12.0, -26.0), "hips_turn": 26.0, "chest_turn": 62.0, "lean": 30.0, **BOTH, "hand_r": (32.0, 40.0, 62.0),
         "blade": (0.8, 0.3, -0.55), "foot_l": (4.0, 30.0, 0.0)},
        {"at": 0.62, "foot_l": (2.0, 14.0, 8.0)},
        {"at": 0.8, **NOTHING, **LONG},
    ]},
    # Basic attack, two: back up from the left foot to above the right shoulder.
    "PM_Own_Greatsword_Rise": {"seconds": 0.8, "strike": 0.3, "keys": [
        {"at": 0.0, **NOTHING, **LONG},
        {"at": 0.15, "pelvis": (4.0, -4.0, -24.0), "hips_turn": 26.0, "chest_turn": 64.0, "lean": 26.0, **BOTH, "hand_r": (32.0, 24.0, 64.0),
         "blade": (0.8, -0.1, -0.6), "foot_r": (-1.0, 14.0, 8.0)},
        {"at": 0.27, "foot_r": (-2.0, 30.0, 0.0)},
        {"at": 0.3, "through": True, "pelvis": (0.0, 11.0, -12.0), "hips_turn": -4.0, "chest_turn": -8.0, "lean": 8.0, **BOTH, "hand_r": (-6.0, 64.0, 112.0),
         "blade": (0.0, 1.0, 0.1)},
        {"at": 0.43, "pelvis": (-4.0, 8.0, -2.0), "hips_turn": -26.0, "chest_turn": -60.0, "lean": -8.0, **BOTH, "hand_r": (-44.0, 14.0, 166.0),
         "blade": (-0.7, 0.0, 0.9), "foot_r": (-2.0, 30.0, 0.0)},
        {"at": 0.62, "foot_r": (-1.0, 14.0, 8.0)},
        {"at": 0.8, **NOTHING, **LONG},
    ]},
    # THE SAME TWO OUT OF UNBROKEN'S STANCE (`FromAStance`): from the hips up, the feet where they are.
    "PM_Own_Greatsword_Slant_Planted": {"seconds": 0.8, "strike": 0.3, "comes_from_another": True, "goes_on": True, "keys": [
        {"at": 0.0, **NOTHING, **PLANTED},
        {"at": 0.15, "pelvis": (-3.0, -5.0, -12.0), "hips_turn": -14.0, "chest_turn": -50.0, "lean": 0.0, **BOTH, "hand_r": (-36.0, 0.0, 148.0),
         "blade": (-0.4, -0.7, 0.6), **FEET_SET},
        {"at": 0.3, "through": True, "pelvis": (0.0, 3.0, -17.0), "hips_turn": 6.0, "chest_turn": 18.0, "lean": 20.0, **BOTH, "hand_r": (-4.0, 58.0, 108.0),
         "blade": (0.05, 1.0, 0.0), **FEET_SET},
        {"at": 0.43, "pelvis": (3.0, 3.0, -21.0), "hips_turn": 16.0, "chest_turn": 56.0, "lean": 26.0, **BOTH, "hand_r": (30.0, 36.0, 78.0),
         "blade": (0.8, 0.3, -0.45), **FEET_SET},
        {"at": 0.8, **NOTHING, **PLANTED},
    ]},
    "PM_Own_Greatsword_Rise_Planted": {"seconds": 0.8, "strike": 0.3, "comes_from_another": True, "goes_on": True, "keys": [
        {"at": 0.0, **NOTHING, **PLANTED},
        {"at": 0.15, "pelvis": (4.0, -3.0, -20.0), "hips_turn": 16.0, "chest_turn": 58.0, "lean": 20.0, **BOTH, "hand_r": (30.0, 26.0, 82.0),
         "blade": (0.8, -0.1, -0.5), **FEET_SET},
        {"at": 0.3, "through": True, "pelvis": (0.0, 3.0, -15.0), "hips_turn": -4.0, "chest_turn": -8.0, "lean": 12.0, **BOTH, "hand_r": (-6.0, 56.0, 110.0),
         "blade": (0.0, 1.0, 0.05), **FEET_SET},
        {"at": 0.43, "pelvis": (-3.0, 1.0, -11.0), "hips_turn": -16.0, "chest_turn": -54.0, "lean": -4.0, **BOTH, "hand_r": (-44.0, 14.0, 150.0),
         "blade": (-0.7, 0.1, 0.8), **FEET_SET},
        {"at": 0.8, **NOTHING, **PLANTED},
    ]},
    # Unbroken: the feet are set wide one after the other, and the greatsword comes upright before the chest.
    "PM_Own_Greatsword_Plant": {"seconds": 0.6, "strike": None, "goes_on": True, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **LONG},
        {"at": 0.12, "foot_l": (6.0, 5.0, 8.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.24, "pelvis": (0.0, 0.0, -4.0), "lean": 0.0, "foot_l": (12.0, 10.0, 0.0), "foot_r": (0.0, 0.0, 0.0), **BOTH, "hand_r": (-10.0, 40.0, 124.0),
         "blade": (0.05, 0.1, 1.0)},
        {"at": 0.34, "foot_r": (-6.0, -4.0, 8.0)},
        {"at": 0.44, **PLANTED},
        {"at": 0.6, **PLANTED},
    ]},
    # THE STANCE, over and over (`Held`): it breathes.
    "PM_Own_Greatsword_Stand": {"seconds": 2.4, "strike": None, "comes_from_another": True, "goes_on": True, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **PLANTED},
        {"at": 1.2, **NOTHING, **PLANTED, "pelvis": (0.0, -2.0, -12.5), "lean": 5.0, "hand_r": (-6.0, 40.0, 110.5)},
        {"at": 2.4, **NOTHING, **PLANTED},
    ]},
    # And out of it, as the ten seconds end.
    "PM_Own_Greatsword_Ease": {"seconds": 0.6, "strike": None, "comes_from_another": True, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **PLANTED},
        {"at": 0.15, "foot_l": (6.0, 5.0, 6.0), "foot_r": (-12.0, -8.0, 0.0)},
        {"at": 0.3, "foot_l": (0.0, 0.0, 0.0), "foot_r": (-12.0, -8.0, 0.0)},
        {"at": 0.45, "foot_r": (-6.0, -4.0, 6.0)},
        {"at": 0.6, **NOTHING, **LONG},
    ]},
    # Backswing: turned away and the greatsword drawn far behind the hip.
    "PM_Own_Greatsword_Draw": {"seconds": 0.5, "strike": None, "goes_on": True, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **LONG},
        # ONE FOOT AFTER THE OTHER, each off the floor on its way: the left forward, then the right back.
        {"at": 0.08, "foot_l": (3.0, 13.0, 8.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.16, "foot_l": (6.0, 26.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.23, "foot_r": (-3.0, -6.0, 8.0)},
        {"at": 0.3, **DRAWN},
        {"at": 0.5, **DRAWN},
    ]},
    # HELD THERE, over and over: the body trembles with the strain.
    "PM_Own_Greatsword_Drawn": {"seconds": 0.8, "strike": None, "comes_from_another": True, "goes_on": True, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **DRAWN},
        {"at": 0.2, **NOTHING, **DRAWN, "chest_turn": -85.5, "hand_r": (-50.5, -13.0, 100.7)},
        {"at": 0.4, **NOTHING, **DRAWN, "pelvis": (-6.0, -12.5, -22.7), "chest_turn": -84.5, "hand_r": (-50.0, -12.5, 99.4)},
        {"at": 0.6, **NOTHING, **DRAWN, "chest_turn": -86.0, "hand_r": (-50.6, -13.2, 100.4)},
        {"at": 0.8, **NOTHING, **DRAWN},
    ]},
    # AND LET GO: once across the whole front, the blow a tenth of a second after the hand opens.
    "PM_Own_Greatsword_Loose": {"seconds": 0.9, "strike": 0.1, "comes_from_another": True, "keys": [
        {"at": 0.0, **NOTHING, **DRAWN},
        # BOTH FEET STAY WHERE THE HOLD SET THEM: the swing turns over them. Until 2026-12-30 the left one was pushed 16 cm forward under the blow.
        {"at": 0.1, "through": True, "pelvis": (0.0, 14.0, -26.0), "hips_turn": 4.0, "chest_turn": 10.0, "lean": 22.0, **BOTH, "hand_r": (-4.0, 74.0, 94.0),
         "blade": (-0.05, 1.0, 0.0)},
        {"at": 0.24, "pelvis": (6.0, 16.0, -24.0), "hips_turn": 36.0, "chest_turn": 84.0, "lean": 16.0, **BOTH, "hand_r": (44.0, 30.0, 104.0),
         "blade": (0.85, -0.4, 0.15), "foot_l": (6.0, 26.0, 0.0), "foot_r": (-6.0, -12.0, 0.0)},
        {"at": 0.42, "pelvis": (6.0, 16.0, -24.0), "hips_turn": 36.0, "chest_turn": 86.0, "lean": 16.0, **BOTH, "hand_r": (44.0, 28.0, 104.0),
         "blade": (0.85, -0.4, 0.15), "foot_l": (6.0, 26.0, 0.0), "foot_r": (-6.0, -12.0, 0.0)},
        {"at": 0.55, "foot_l": (3.0, 13.0, 8.0), "foot_r": (-6.0, -12.0, 0.0)},
        {"at": 0.68, "foot_l": (0.0, 0.0, 0.0), "foot_r": (-6.0, -12.0, 0.0)},
        {"at": 0.79, "foot_r": (-3.0, -6.0, 8.0)},
        {"at": 0.9, **NOTHING, **LONG},
    ]},
    # A ROW THAT ANSWERS A STRIKER WHILE THE GREATSWORD IS HELD BACK: a short cut at that one, and back behind the hip.
    "PM_Own_Greatsword_Answer": {"seconds": 0.4, "strike": 0.1, "comes_from_another": True, "goes_on": True, "keys": [
        {"at": 0.0, **NOTHING, **DRAWN},
        {"at": 0.1, "through": True, "pelvis": (-2.0, 0.0, -20.0), "hips_turn": -20.0, "chest_turn": -26.0, "lean": 14.0, **BOTH, "hand_r": (-22.0, 56.0, 108.0),
         "blade": (-0.2, 1.0, 0.05), "foot_l": (6.0, 26.0, 0.0), "foot_r": (-6.0, -12.0, 0.0)},
        {"at": 0.18, "pelvis": (-2.0, 0.0, -20.0), "hips_turn": -16.0, "chest_turn": -14.0, "lean": 14.0, **BOTH, "hand_r": (-8.0, 56.0, 108.0),
         "blade": (0.4, 0.9, 0.1), "foot_l": (6.0, 26.0, 0.0), "foot_r": (-6.0, -12.0, 0.0)},
        {"at": 0.4, **DRAWN},
    ]},
    # The Whole Weight: from the hip up over the head, slowly, as if it were too heavy.
    "PM_Own_Greatsword_Raise": {"seconds": 0.8, "strike": None, "goes_on": True, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **LONG},
        {"at": 0.2, "pelvis": (0.0, -4.0, -18.0), "chest_turn": 0.0, "lean": 18.0, **BOTH, "hand_r": (-10.0, 40.0, 88.0), "blade": (0.1, 0.9, 0.3),
         "foot_l": (3.0, 11.0, 7.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.32, "foot_l": (6.0, 22.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.45, "foot_r": (-4.0, -7.0, 6.0)},
        {"at": 0.6, **RAISED},
        {"at": 0.8, **RAISED},
    ]},
    # HELD THERE, over and over: it sinks a little and is pushed up again.
    "PM_Own_Greatsword_Raised": {"seconds": 1.2, "strike": None, "comes_from_another": True, "goes_on": True, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **RAISED},
        {"at": 0.5, **NOTHING, **RAISED, "pelvis": (0.0, -4.0, -6.0), "lean": -9.0, "hand_r": (-8.5, 14.0, 183.0)},
        {"at": 0.75, **NOTHING, **RAISED, "pelvis": (0.0, -4.0, -5.0), "lean": -10.0, "hand_r": (-7.0, 13.0, 185.0)},
        {"at": 1.2, **NOTHING, **RAISED},
    ]},
    # AND DOWN with the whole body, onto one knee.
    "PM_Own_Greatsword_Fall": {"seconds": 1.2, "strike": 0.22, "comes_from_another": True, "keys": [
        {"at": 0.0, **NOTHING, **RAISED},
        {"at": 0.08, "pelvis": (0.0, 0.0, 0.0), "lean": -18.0, **BOTH, "hand_r": (-8.0, 8.0, 192.0), "blade": (0.0, -0.5, 0.9),
         "foot_l": (6.0, 22.0, 0.0), "foot_r": (-8.0, -14.0, 0.0)},
        # A STEP INTO THE BLOW with the left foot, set down before the sword lands; the right one stays and its knee goes down. Until 2026-12-30 both
        # feet were pushed apart along the floor as the body fell.
        {"at": 0.14, "foot_l": (7.0, 30.0, 8.0)},
        {"at": 0.2, "foot_l": (8.0, 38.0, 0.0)},
        {"at": 0.22, "pelvis": (0.0, 14.0, -46.0), "hips_turn": 6.0, "chest_turn": 8.0, "lean": 50.0, **BOTH, "hand_r": (-4.0, 74.0, 46.0),
         "blade": (0.0, 1.0, -0.3), "foot_r": (-8.0, -14.0, 0.0)},
        {"at": 0.62, "pelvis": (0.0, 14.0, -49.0), "hips_turn": 6.0, "chest_turn": 8.0, "lean": 53.0, **BOTH, "hand_r": (-4.0, 74.0, 42.0),
         "blade": (0.0, 1.0, -0.28), "foot_l": (8.0, 38.0, 0.0), "foot_r": (-8.0, -14.0, 0.0)},
        {"at": 0.8, "foot_l": (4.0, 19.0, 8.0), "foot_r": (-8.0, -14.0, 0.0)},
        {"at": 0.94, "foot_l": (0.0, 0.0, 0.0), "foot_r": (-8.0, -14.0, 0.0)},
        {"at": 1.07, "foot_r": (-4.0, -7.0, 8.0)},
        {"at": 1.2, **NOTHING, **LONG},
    ]},
    # Inexorable: THE WHOLE RUN, two heavy strides, over and over (`Held`).
    "PM_Own_Greatsword_Advance": {"seconds": 0.6, "strike": None, "comes_from_another": True, "goes_on": True, "lifts": 40.0, "keys": [
        {"at": 0.0, **NOTHING, **BEHIND_IT, "foot_l": (2.0, 44.0, 4.0), "foot_r": (-2.0, -38.0, 12.0)},
        {"at": 0.15, "pelvis": (0.0, 4.0, -27.0), "foot_l": (2.0, 4.0, 0.0), "foot_r": (-2.0, 0.0, 26.0)},
        {"at": 0.3, "pelvis": (0.0, 4.0, -20.0), "chest_turn": -4.0, "foot_l": (2.0, -38.0, 12.0), "foot_r": (-2.0, 44.0, 4.0)},
        {"at": 0.45, "pelvis": (0.0, 4.0, -27.0), "foot_l": (2.0, 0.0, 26.0), "foot_r": (-2.0, 4.0, 0.0)},
        {"at": 0.6, **NOTHING, **BEHIND_IT, "foot_l": (2.0, 44.0, 4.0), "foot_r": (-2.0, -38.0, 12.0)},
    ]},
    # And as it ends: the feet catch, and the greatsword is flung up out of the way.
    "PM_Own_Greatsword_Halt": {"seconds": 0.8, "strike": 0.1, "comes_from_another": True, "keys": [
        {"at": 0.0, **NOTHING, **BEHIND_IT, "foot_l": (2.0, 30.0, 4.0), "foot_r": (-2.0, -20.0, 4.0)},
        {"at": 0.1, "pelvis": (0.0, -4.0, -26.0), "chest_turn": 0.0, "lean": 12.0, **BOTH, "hand_r": (-6.0, 60.0, 96.0), "blade": (0.0, 1.0, 0.2),
         "foot_l": (6.0, 34.0, 0.0), "foot_r": (-6.0, -14.0, 0.0)},
        {"at": 0.26, "pelvis": (0.0, -8.0, -18.0), "chest_turn": -10.0, "lean": -8.0, **BOTH, "hand_r": (-14.0, 34.0, 146.0), "blade": (-0.2, 0.3, 1.0),
         "foot_l": (6.0, 34.0, 0.0), "foot_r": (-6.0, -14.0, 0.0)},
        {"at": 0.46, "foot_l": (3.0, 17.0, 8.0), "foot_r": (-6.0, -14.0, 0.0)},
        {"at": 0.58, "foot_l": (0.0, 0.0, 0.0), "foot_r": (-6.0, -14.0, 0.0)},
        {"at": 0.69, "foot_r": (-3.0, -7.0, 8.0)},
        {"at": 0.8, **NOTHING, **LONG},
    ]},
    # Buried Fire: lifted point down before the chest and driven into the floor with both hands. They let go of it there.
    "PM_Own_Greatsword_Bury": {"seconds": 1.0, "strike": 0.4, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **LONG},
        # THE FEET ARE SET APART ONE AFTER THE OTHER while the sword goes up, each off the floor on its way.
        {"at": 0.08, "foot_l": (4.0, 4.0, 7.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.16, "foot_l": (8.0, 8.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.2, "foot_r": (-4.0, -2.0, 7.0)},
        {"at": 0.24, "pelvis": (0.0, -4.0, 0.0), "lean": -12.0, **BOTH, "hand_r": (-6.0, 34.0, 168.0), "blade": (0.0, 0.3, -1.0),
         "foot_l": (8.0, 8.0, 0.0), "foot_r": (-8.0, -4.0, 0.0)},
        {"at": 0.4, "pelvis": (0.0, 2.0, -40.0), "lean": 36.0, **BOTH, "hand_r": (-6.0, 50.0, 88.0), "blade": (0.0, 0.2, -1.0),
         "foot_l": (8.0, 8.0, 0.0), "foot_r": (-8.0, -4.0, 0.0)},
        {"at": 0.58, "pelvis": (0.0, 2.0, -43.0), "lean": 38.0, **BOTH, "hand_r": (-6.0, 50.0, 84.0), "blade": (0.0, 0.2, -1.0),
         "foot_l": (8.0, 8.0, 0.0), "foot_r": (-8.0, -4.0, 0.0)},
        {"at": 0.7, "foot_l": (4.0, 4.0, 7.0), "foot_r": (-8.0, -4.0, 0.0)},
        {"at": 0.8, "foot_l": (0.0, 0.0, 0.0), "foot_r": (-8.0, -4.0, 0.0)},
        {"at": 0.9, "foot_r": (-4.0, -2.0, 7.0)},
        {"at": 1.0, **NOTHING, **BARE},
    ]},
    # AND PULLED FREE: from a bent back up over the head in one pull. It goes to the hand from wherever it stands, so the pull is the same.
    "PM_Own_Greatsword_Free": {"seconds": 0.9, "strike": 0.1, "comes_from_another": True, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, "pelvis": (0.0, 4.0, -36.0), "lean": 36.0, **BOTH, "hand_r": (-6.0, 48.0, 78.0), "hand_l": (6.0, 48.0, 66.0),
         "blade": (0.0, 0.3, -1.0), "foot_l": (8.0, 10.0, 0.0), "foot_r": (-8.0, -6.0, 0.0)},
        {"at": 0.1, "through": True, "pelvis": (0.0, 0.0, -20.0), "lean": 8.0, **BOTH, "hand_r": (-8.0, 48.0, 124.0), "blade": (0.0, 0.8, -0.4)},
        {"at": 0.26, "pelvis": (0.0, -6.0, -2.0), "chest_turn": -14.0, "lean": -16.0, **BOTH, "hand_r": (-18.0, 18.0, 186.0), "blade": (-0.3, 0.1, 1.0),
         "foot_l": (8.0, 10.0, 0.0), "foot_r": (-8.0, -6.0, 0.0)},
        {"at": 0.44, "pelvis": (0.0, -6.0, -3.0), "chest_turn": -14.0, "lean": -15.0, **BOTH, "hand_r": (-18.0, 18.0, 184.0), "blade": (-0.3, 0.1, 1.0),
         "foot_l": (8.0, 10.0, 0.0), "foot_r": (-8.0, -6.0, 0.0)},
        {"at": 0.56, "foot_l": (4.0, 5.0, 7.0), "foot_r": (-8.0, -6.0, 0.0)},
        {"at": 0.68, "foot_l": (0.0, 0.0, 0.0), "foot_r": (-8.0, -6.0, 0.0)},
        {"at": 0.79, "foot_r": (-4.0, -3.0, 7.0)},
        {"at": 0.9, **NOTHING, **LONG},
    ]},
    # A STRIKE THAT IS WIDENED TO A WHOLE CIRCLE: once round, low, and the greatsword comes to rest. It strikes when half the turn is made.
    "PM_Own_Greatsword_Round": {"seconds": 1.0, "strike": 0.36, "keys": [
        {"at": 0.0, **NOTHING, **LONG},
        {"at": 0.16, "pelvis": (-4.0, -8.0, -14.0), "hips_turn": -30.0, "chest_turn": -70.0, "lean": 8.0, **BOTH, "hand_r": (-46.0, -4.0, 112.0),
         "blade": (-0.5, -0.9, 0.1), "spins": 0.0},
        {"at": 0.26, "foot_l": (4.0, 10.0, 9.0), "foot_r": (-4.0, -10.0, 1.0)},
        {"at": 0.36, "pelvis": (0.0, -4.0, -15.0), "hips_turn": 0.0, "chest_turn": 10.0, "lean": 6.0, **BOTH, "hand_r": (0.0, 58.0, 112.0),
         "blade": (0.1, 1.0, 0.0), "foot_l": (4.0, 10.0, 1.0), "foot_r": (-4.0, -10.0, 9.0), "spins": 180.0},
        {"at": 0.46, "foot_l": (4.0, 10.0, 9.0), "foot_r": (-4.0, -10.0, 1.0)},
        {"at": 0.56, "pelvis": (0.0, 2.0, -12.0), "hips_turn": 14.0, "chest_turn": 34.0, "lean": 6.0, **BOTH, "hand_r": (10.0, 58.0, 112.0),
         "blade": (0.4, 1.0, 0.05), "foot_l": (4.0, 10.0, 0.0), "foot_r": (-4.0, -10.0, 0.0), "spins": 360.0},
        {"at": 1.0, **NOTHING, **LONG, "spins": 360.0},
    ]},

    # ------------------------------------------------------------------ THE SPEAR
    # Basic attack, one: a straight thrust at the chest, the right hand driving the shaft through the left one.
    "PM_Own_Spear_Thrust": {"seconds": 0.7, "strike": 0.26, "keys": [
        {"at": 0.0, **NOTHING, **LONG, "shaft_at": 46.0},
        {"at": 0.13, "pelvis": (-2.0, -8.0, -10.0), "hips_turn": -26.0, "chest_turn": -50.0, "lean": 2.0, **BOTH, "hand_r": (-34.0, -12.0, 112.0),
         "blade": (0.25, 1.0, 0.05), "shaft_at": 50.0, "foot_l": (0.0, 6.0, 0.0)},
        {"at": 0.26, "pelvis": (0.0, 14.0, -16.0), "hips_turn": 2.0, "chest_turn": 8.0, "lean": 16.0, **BOTH, "hand_r": (-8.0, 60.0, 118.0),
         "blade": (0.03, 1.0, 0.02), "shaft_at": 4.0, "foot_l": (4.0, 30.0, 0.0)},
        {"at": 0.36, "pelvis": (0.0, 15.0, -17.0), "hips_turn": 2.0, "chest_turn": 9.0, "lean": 17.0, **BOTH, "hand_r": (-8.0, 62.0, 117.0),
         "blade": (0.03, 1.0, 0.02), "shaft_at": 4.0, "foot_l": (4.0, 30.0, 0.0)},
        {"at": 0.7, **NOTHING, **LONG, "shaft_at": 46.0},
    ]},
    # Basic attack, two: lower, at the belly, with half a step of the right foot.
    "PM_Own_Spear_Low": {"seconds": 0.7, "strike": 0.26, "keys": [
        {"at": 0.0, **NOTHING, **LONG, "shaft_at": 46.0},
        {"at": 0.13, "pelvis": (-2.0, -8.0, -18.0), "hips_turn": -24.0, "chest_turn": -46.0, "lean": 12.0, **BOTH, "hand_r": (-34.0, -10.0, 96.0),
         "blade": (0.25, 1.0, -0.05), "shaft_at": 50.0, "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.2, "foot_r": (0.0, 13.0, 7.0)},
        {"at": 0.26, "pelvis": (0.0, 12.0, -26.0), "hips_turn": 4.0, "chest_turn": 12.0, "lean": 26.0, **BOTH, "hand_r": (-6.0, 60.0, 92.0),
         "blade": (0.03, 1.0, -0.12), "shaft_at": 4.0, "foot_r": (-2.0, 26.0, 0.0)},
        {"at": 0.36, "pelvis": (0.0, 13.0, -27.0), "hips_turn": 4.0, "chest_turn": 13.0, "lean": 27.0, **BOTH, "hand_r": (-6.0, 62.0, 90.0),
         "blade": (0.03, 1.0, -0.12), "shaft_at": 4.0, "foot_r": (-2.0, 26.0, 0.0)},
        {"at": 0.54, "foot_r": (0.0, 12.0, 6.0)},
        {"at": 0.7, **NOTHING, **LONG, "shaft_at": 46.0},
    ]},
    # Impale: a long lunge, held in the enemy, and both hands open and leave it there.
    "PM_Own_Spear_Lunge": {"seconds": 1.1, "strike": 0.4, "keys": [
        {"at": 0.0, **NOTHING, **LONG, "shaft_at": 46.0},
        {"at": 0.22, "pelvis": (-4.0, -14.0, -20.0), "hips_turn": -34.0, "chest_turn": -66.0, "lean": 4.0, **BOTH, "hand_r": (-40.0, -26.0, 108.0),
         "blade": (0.25, 1.0, 0.0), "shaft_at": 50.0, "foot_l": (0.0, 4.0, 0.0)},
        {"at": 0.32, "foot_l": (4.0, 34.0, 8.0), "shaft_at": 8.0},
        {"at": 0.4, "pelvis": (0.0, 26.0, -36.0), "hips_turn": 6.0, "chest_turn": 14.0, "lean": 24.0, **BOTH, "hand_r": (-4.0, 84.0, 108.0),
         "blade": (0.02, 1.0, 0.03), "shaft_at": 2.0, "foot_l": (6.0, 62.0, 0.0), "foot_r": (-4.0, -10.0, 0.0)},
        {"at": 0.58, "pelvis": (0.0, 28.0, -37.0), "hips_turn": 8.0, "chest_turn": 18.0, "lean": 26.0, **BOTH, "hand_r": (-4.0, 86.0, 107.0),
         "blade": (0.02, 1.0, 0.03), "shaft_at": 2.0, "foot_l": (6.0, 62.0, 0.0), "foot_r": (-4.0, -10.0, 0.0)},
        {"at": 0.74, "pelvis": (0.0, 14.0, -22.0), "hips_turn": 0.0, "chest_turn": 0.0, "lean": 6.0, **ARMS, "on_shaft": 0.0, "hand_r": (-34.0, 56.0, 112.0),
         "hand_l": (34.0, 48.0, 108.0), "blade": (-0.2, 1.0, 0.2), "foot_l": (6.0, 62.0, 0.0), "foot_r": (-4.0, -10.0, 0.0)},
        {"at": 0.9, "foot_l": (3.0, 28.0, 8.0), "foot_r": (-2.0, -5.0, 1.0)},
        {"at": 1.1, **NOTHING, **LONG, "shaft_at": 46.0},
    ]},
    # Nail Down: the spear comes level as the first stride begins (`SetsOff`),
    "PM_Own_Spear_Level": {"seconds": 4 / 30, "strike": None, "goes_on": True, "lifts": 45.0, "keys": [
        {"at": 0.0, **NOTHING, **LONG, "shaft_at": 46.0},
        {"at": 4 / 30, **NOTHING, **LEVELLED, **STRIDES},
    ]},
    # AND THE RUN, two long strides behind it, over and over (`Held`).
    "PM_Own_Spear_Run": {"seconds": 10 / 30, "strike": None, "comes_from_another": True, "goes_on": True, "lifts": 45.0, "keys": [
        {"at": 0.0, **NOTHING, **LEVELLED, **STRIDES},
        {"at": 2.5 / 30, **LEVELLED, "pelvis": (0.0, 8.0, -25.0), "foot_l": (2.0, 6.0, 0.0), "foot_r": (-2.0, 4.0, 28.0)},
        {"at": 5 / 30, **LEVELLED, "chest_turn": -18.0, "foot_l": (2.0, -30.0, 12.0), "foot_r": (-2.0, 40.0, 6.0)},
        {"at": 7.5 / 30, **LEVELLED, "pelvis": (0.0, 8.0, -25.0), "foot_l": (2.0, 4.0, 28.0), "foot_r": (-2.0, 6.0, 0.0)},
        {"at": 10 / 30, **NOTHING, **LEVELLED, **STRIDES},
    ]},
    # And where the run ends: held down for a moment, and torn out again.
    "PM_Own_Spear_Nail": {"seconds": 0.9, "strike": 0.1, "comes_from_another": True, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, "pelvis": (0.0, 4.0, -8.0), "lean": -4.0, **BOTH, "hand_r": (-10.0, 26.0, 156.0), "hand_l": (12.0, 40.0, 124.0),
         "blade": (0.1, 0.7, -0.6), "shaft_at": 30.0, "foot_l": (4.0, 24.0, 4.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 0.1, **NAILED},
        {"at": 0.36, **NAILED, "pelvis": (0.0, 12.0, -37.0), "lean": 47.0, "hand_r": (-6.0, 56.0, 92.0)},
        {"at": 0.54, "pelvis": (0.0, -4.0, -14.0), "hips_turn": -8.0, "chest_turn": -16.0, "lean": 2.0, **BOTH, "hand_r": (-20.0, 28.0, 126.0),
         "blade": (0.15, 0.8, 0.2), "shaft_at": 38.0, "foot_l": (6.0, 36.0, 0.0), "foot_r": (-8.0, -14.0, 0.0)},
        {"at": 0.7, "foot_l": (3.0, 16.0, 7.0), "foot_r": (-4.0, -7.0, 1.0)},
        {"at": 0.9, **NOTHING, **LONG, "shaft_at": 46.0},
    ]},
    # NAIL DOWN AS A VAULT, its skill enchantment: over the heads with the spear raised, and down with its point first. It ends as `_Nail` strikes.
    "PM_Own_Spear_Vault": {"seconds": 0.3, "strike": None, "goes_on": True, "lands_with": "PM_Own_Spear_Nail", "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **LONG, "shaft_at": 40.0},
        {"at": 0.1, "pelvis": (0.0, -2.0, -8.0), "chest_turn": -10.0, "lean": 4.0, **BOTH, "hand_r": (-18.0, 20.0, 150.0), "blade": (0.1, 0.8, 0.4),
         "shaft_at": 34.0, "foot_l": (2.0, 8.0, 28.0), "foot_r": (-2.0, -16.0, 32.0)},
        {"at": 0.2, "pelvis": (0.0, 2.0, -4.0), "chest_turn": -4.0, "lean": -8.0, **BOTH, "hand_r": (-10.0, 24.0, 176.0), "blade": (0.05, 0.7, -0.5),
         "shaft_at": 28.0, "foot_l": (4.0, 8.0, 36.0), "foot_r": (-4.0, -20.0, 40.0)},
        {"at": 0.3, **NAILED},
    ]},
    # Skewer: overarm, a long step into the throw.
    "PM_Own_Spear_Throw": {"seconds": 1.0, "strike": 0.4, "both_feet": True, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **LONG},
        {"at": 0.22, "pelvis": (-4.0, -14.0, -10.0), "hips_turn": -38.0, "chest_turn": -80.0, "lean": -12.0, **ARMS, "hand_r": (-34.0, -30.0, 162.0),
         "hand_l": (10.0, 58.0, 146.0), "blade": (0.1, 1.0, 0.15), "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.31, "foot_l": (4.0, 26.0, 9.0)},
        {"at": 0.4, "through": True, "pelvis": (0.0, 24.0, -20.0), "hips_turn": 14.0, "chest_turn": 34.0, "lean": 22.0, **ARMS, "hand_r": (-4.0, 88.0, 152.0),
         "hand_l": (42.0, -2.0, 106.0), "blade": (0.0, 1.0, 0.0), "foot_l": (6.0, 48.0, 0.0), "foot_r": (-4.0, -4.0, 0.0)},
        {"at": 0.54, "pelvis": (2.0, 27.0, -24.0), "hips_turn": 26.0, "chest_turn": 60.0, "lean": 36.0, **ARMS, "hand_r": (30.0, 66.0, 84.0),
         "hand_l": (44.0, -18.0, 102.0), "blade": (0.4, 0.8, -0.3), "foot_l": (6.0, 48.0, 0.0), "foot_r": (-4.0, -4.0, 0.0)},
        {"at": 0.76, "foot_l": (3.0, 22.0, 8.0), "foot_r": (-2.0, -2.0, 1.0)},
        {"at": 1.0, **NOTHING, **LONG},
    ]},
    # Held Fast: the spear's foot set down hard beside the body, and a look to the right and to the left.
    "PM_Own_Spear_Set": {"seconds": 1.3, "strike": None, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **LONG},
        {"at": 0.18, "pelvis": (0.0, 0.0, -2.0), "lean": -4.0, **ARMS, "hand_r": (-34.0, 32.0, 146.0), "hand_l": (28.0, 14.0, 102.0), "blade": (0.0, 0.05, 1.0)},
        {"at": 0.3, "pelvis": (0.0, 2.0, -12.0), "lean": 8.0, **ARMS, "hand_r": (-34.0, 34.0, 110.0), "hand_l": (30.0, 12.0, 98.0), "blade": (0.0, 0.0, 1.0)},
        {"at": 0.55, "pelvis": (0.0, 1.0, -8.0), "hips_turn": -10.0, "chest_turn": -30.0, "lean": 4.0, **ARMS, "hand_r": (-34.0, 34.0, 112.0),
         "hand_l": (28.0, 20.0, 98.0), "blade": (0.0, 0.0, 1.0)},
        {"at": 0.95, "pelvis": (0.0, 1.0, -8.0), "hips_turn": 12.0, "chest_turn": 36.0, "lean": 4.0, **ARMS, "hand_r": (-32.0, 36.0, 112.0),
         "hand_l": (34.0, 0.0, 98.0), "blade": (0.0, 0.0, 1.0)},
        {"at": 1.3, **NOTHING, **LONG},
    ]},
    # Thicket: lifted point down in both hands, and driven into the floor before the feet with the whole weight.
    "PM_Own_Spear_Drive": {"seconds": 1.2, "strike": 0.46, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **LONG, "shaft_at": 30.0},
        {"at": 0.28, "pelvis": (0.0, -4.0, 0.0), "lean": -14.0, **BOTH, "hand_r": (-10.0, 24.0, 184.0), "blade": (0.05, 0.3, -1.0), "shaft_at": 28.0,
         "foot_l": (8.0, 10.0, 0.0), "foot_r": (-8.0, -6.0, 0.0)},
        {"at": 0.46, "pelvis": (0.0, 4.0, -46.0), "lean": 44.0, **BOTH, "hand_r": (-8.0, 50.0, 104.0), "blade": (0.03, 0.25, -1.0), "shaft_at": 28.0,
         "foot_l": (10.0, 14.0, 0.0), "foot_r": (-10.0, -14.0, 0.0)},
        {"at": 0.8, "pelvis": (0.0, 4.0, -49.0), "lean": 47.0, **BOTH, "hand_r": (-8.0, 50.0, 100.0), "blade": (0.03, 0.25, -1.0), "shaft_at": 28.0,
         "foot_l": (10.0, 14.0, 0.0), "foot_r": (-10.0, -14.0, 0.0)},
        {"at": 1.2, **NOTHING, **LONG, "shaft_at": 30.0},
    ]},

    # ------------------------------------------------------------------ THE SWORD
    # Basic attack, one: a short, level cut from the right.
    "PM_Own_Sword_Right": {"seconds": 0.6, "strike": 0.22, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.11, "pelvis": (-2.0, -4.0, -4.0), "hips_turn": -18.0, "chest_turn": -44.0, "lean": 2.0, **ARMS, "hand_r": (-46.0, 0.0, 128.0),
         "hand_l": (12.0, 40.0, 114.0), "blade": (-0.6, -0.6, 0.3), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.16, "foot_r": (0.0, 9.0, 5.0)},
        {"at": 0.22, "through": True, "pelvis": (0.0, 9.0, -9.0), "hips_turn": 4.0, "chest_turn": 10.0, "lean": 12.0, **ARMS,
         "hand_r": (-4.0, 72.0, 116.0), "hand_l": (34.0, 6.0, 106.0), "blade": (-0.05, 1.0, 0.0), "foot_r": (0.0, 20.0, 0.0)},
        {"at": 0.32, "pelvis": (2.0, 9.0, -8.0), "hips_turn": 18.0, "chest_turn": 44.0, "lean": 8.0, **ARMS, "hand_r": (34.0, 54.0, 112.0),
         "hand_l": (40.0, -12.0, 102.0), "blade": (0.9, 0.4, -0.05), "foot_r": (0.0, 20.0, 0.0)},
        {"at": 0.46, "foot_r": (0.0, 9.0, 5.0)},
        {"at": 0.6, **NOTHING, **AXE},
    ]},
    # Basic attack, two: back from the left, with the back of the hand ahead.
    "PM_Own_Sword_Left": {"seconds": 0.6, "strike": 0.22, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.11, "pelvis": (2.0, -2.0, -7.0), "hips_turn": 18.0, "chest_turn": 42.0, "lean": 8.0, **ARMS, "hand_r": (28.0, 34.0, 122.0),
         "hand_l": (40.0, 0.0, 100.0), "blade": (0.9, -0.2, 0.2), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.16, "foot_r": (0.0, 7.0, 5.0)},
        {"at": 0.22, "through": True, "pelvis": (0.0, 9.0, -9.0), "hips_turn": -2.0, "chest_turn": -4.0, "lean": 12.0, **ARMS,
         "hand_r": (-10.0, 72.0, 118.0), "hand_l": (34.0, 10.0, 104.0), "blade": (0.1, 1.0, 0.0), "foot_r": (0.0, 16.0, 0.0)},
        {"at": 0.32, "pelvis": (-2.0, 8.0, -7.0), "hips_turn": -18.0, "chest_turn": -40.0, "lean": 6.0, **ARMS, "hand_r": (-58.0, 34.0, 120.0),
         "hand_l": (20.0, 30.0, 106.0), "blade": (-0.9, 0.4, 0.1), "foot_r": (0.0, 16.0, 0.0)},
        {"at": 0.46, "foot_r": (0.0, 7.0, 5.0)},
        {"at": 0.6, **NOTHING, **AXE},
    ]},
    # Ashen Edge: the blade level before the chest, the free hand drawn along it from the hilt to the point, and a short shake of it.
    "PM_Own_Sword_Edge": {"seconds": 1.0, "strike": None, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.2, "pelvis": (0.0, 0.0, -5.0), "chest_turn": -14.0, "lean": 4.0, **ARMS, "hand_r": (-30.0, 34.0, 122.0), "hand_l": (-8.0, 44.0, 127.0),
         "blade": (1.0, 0.25, 0.08)},
        {"at": 0.56, "pelvis": (0.0, 0.0, -5.0), "chest_turn": 8.0, "lean": 5.0, **ARMS, "hand_r": (-34.0, 32.0, 122.0), "hand_l": (40.0, 44.0, 130.0),
         "blade": (1.0, 0.25, 0.08)},
        {"at": 0.74, "pelvis": (0.0, 0.0, -8.0), "chest_turn": -18.0, "lean": 10.0, **ARMS, "hand_r": (-48.0, 26.0, 88.0), "hand_l": (36.0, 24.0, 108.0),
         "blade": (-0.4, 0.8, -0.5)},
        {"at": 1.0, **NOTHING, **AXE},
    ]},
    # Quench: one wide, level cut, the right foot far ahead.
    "PM_Own_Sword_Quench": {"seconds": 1.0, "strike": 0.36, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.2, "pelvis": (-4.0, -10.0, -14.0), "hips_turn": -34.0, "chest_turn": -80.0, "lean": 8.0, **ARMS, "hand_r": (-54.0, -22.0, 112.0),
         "hand_l": (0.0, 42.0, 114.0), "blade": (-0.5, -0.9, 0.05), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.29, "foot_r": (0.0, 24.0, 8.0)},
        {"at": 0.36, "through": True, "pelvis": (0.0, 18.0, -26.0), "hips_turn": 8.0, "chest_turn": 20.0, "lean": 18.0, **ARMS,
         "hand_r": (-4.0, 86.0, 106.0), "hand_l": (42.0, -4.0, 104.0), "blade": (-0.05, 1.0, 0.0), "foot_r": (0.0, 46.0, 0.0)},
        {"at": 0.5, "pelvis": (4.0, 20.0, -26.0), "hips_turn": 32.0, "chest_turn": 78.0, "lean": 14.0, **ARMS, "hand_r": (50.0, 46.0, 108.0),
         "hand_l": (42.0, -30.0, 100.0), "blade": (0.9, -0.2, 0.05), "foot_r": (0.0, 46.0, 0.0)},
        {"at": 0.62, "pelvis": (4.0, 20.0, -26.0), "hips_turn": 32.0, "chest_turn": 80.0, "lean": 14.0, **ARMS, "hand_r": (50.0, 44.0, 108.0),
         "hand_l": (42.0, -30.0, 100.0), "blade": (0.9, -0.2, 0.05), "foot_r": (0.0, 46.0, 0.0)},
        {"at": 0.8, "foot_r": (0.0, 20.0, 8.0)},
        {"at": 1.0, **NOTHING, **AXE},
    ]},
    # Extinction: the sword raised, and its point turned down hard, as one puts out a torch.
    "PM_Own_Sword_Snuff": {"seconds": 1.2, "strike": 0.5, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.24, "pelvis": (0.0, -2.0, -2.0), "chest_turn": -10.0, "lean": -14.0, **ARMS, "hand_r": (-20.0, 18.0, 190.0), "hand_l": (38.0, 10.0, 92.0),
         "blade": (0.0, 0.1, 1.0), "foot_l": (0.0, 0.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.38, "pelvis": (0.0, -2.0, -1.0), "chest_turn": -10.0, "lean": -15.0, **ARMS, "hand_r": (-20.0, 24.0, 188.0), "hand_l": (38.0, 8.0, 92.0),
         "blade": (0.0, 0.8, 0.4), "foot_l": (4.0, 10.0, 8.0)},
        {"at": 0.5, "pelvis": (0.0, 4.0, -40.0), "chest_turn": 4.0, "lean": 34.0, **ARMS, "hand_r": (-12.0, 50.0, 84.0), "hand_l": (44.0, -10.0, 84.0),
         "blade": (0.0, 0.2, -1.0), "foot_l": (6.0, 20.0, 0.0), "foot_r": (-4.0, -8.0, 0.0)},
        {"at": 0.8, "pelvis": (0.0, 4.0, -42.0), "chest_turn": 4.0, "lean": 36.0, **ARMS, "hand_r": (-12.0, 50.0, 81.0), "hand_l": (44.0, -10.0, 82.0),
         "blade": (0.0, 0.2, -1.0), "foot_l": (6.0, 20.0, 0.0), "foot_r": (-4.0, -8.0, 0.0)},
        {"at": 1.0, "foot_l": (3.0, 9.0, 7.0), "foot_r": (-2.0, -4.0, 1.0)},
        {"at": 1.2, **NOTHING, **AXE},
    ]},
    # Flashpoint's way, 0.3 seconds: one long low stride.
    "PM_Own_Sword_Dart": {"seconds": 4 / 30, "strike": None, "goes_on": True, "lifts": 45.0, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 4 / 30, **NOTHING, **DARTS, **LOW_STRIDES},
    ]},
    # AND THE DASH, two quick strides with the sword behind, over and over (`Held`): the enemy may be fourteen metres away.
    "PM_Own_Sword_Run": {"seconds": 8 / 30, "strike": None, "comes_from_another": True, "goes_on": True, "lifts": 45.0, "keys": [
        {"at": 0.0, **NOTHING, **DARTS, **LOW_STRIDES},
        {"at": 2 / 30, **DARTS, "pelvis": (0.0, 8.0, -29.0), "foot_l": (2.0, 2.0, 0.0), "foot_r": (0.0, 6.0, 24.0)},
        {"at": 4 / 30, **DARTS, "foot_l": (2.0, -30.0, 8.0), "foot_r": (0.0, 44.0, 8.0)},
        {"at": 6 / 30, **DARTS, "pelvis": (0.0, 8.0, -29.0), "foot_l": (2.0, 6.0, 24.0), "foot_r": (0.0, 2.0, 0.0)},
        {"at": 8 / 30, **NOTHING, **DARTS, **LOW_STRIDES},
    ]},
    # And as it ends: held in the enemy for a moment, and drawn back.
    "PM_Own_Sword_Through": {"seconds": 0.8, "strike": 0.1, "comes_from_another": True, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **DARTS, "foot_l": (2.0, 0.0, 0.0), "foot_r": (0.0, 30.0, 6.0)},
        {"at": 0.1, **THRUST},
        {"at": 0.3, **THRUST, "pelvis": (0.0, 21.0, -33.0), "hand_r": (0.0, 91.0, 111.0)},
        {"at": 0.52, "pelvis": (0.0, 6.0, -14.0), "hips_turn": -4.0, "chest_turn": -10.0, "lean": 6.0, **ARMS, "hand_r": (-34.0, 26.0, 106.0),
         "hand_l": (30.0, 16.0, 102.0), "blade": (0.0, 1.0, 0.2), "foot_l": (2.0, -6.0, 6.0), "foot_r": (0.0, 24.0, 0.0)},
        {"at": 0.66, "foot_l": (0.0, 0.0, 0.0), "foot_r": (0.0, 10.0, 6.0)},
        {"at": 0.8, **NOTHING, **AXE},
    ]},
    # Touch Off: the blade struck flat on the ground before the feet, as a flint is.
    "PM_Own_Sword_Flint": {"seconds": 0.8, "strike": 0.28, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.14, "pelvis": (-2.0, -4.0, -6.0), "hips_turn": -14.0, "chest_turn": -34.0, "lean": -2.0, **ARMS, "hand_r": (-40.0, 0.0, 160.0),
         "hand_l": (22.0, 36.0, 112.0), "blade": (-0.2, -0.3, 0.9), "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.21, "foot_l": (4.0, 16.0, 7.0)},
        {"at": 0.28, "pelvis": (0.0, 10.0, -44.0), "hips_turn": 6.0, "chest_turn": 12.0, "lean": 46.0, **ARMS, "hand_r": (-8.0, 70.0, 34.0),
         "hand_l": (42.0, 4.0, 80.0), "blade": (0.1, 1.0, -0.15), "foot_l": (6.0, 32.0, 0.0), "foot_r": (-4.0, -8.0, 0.0)},
        {"at": 0.42, "pelvis": (0.0, 10.0, -45.0), "hips_turn": 6.0, "chest_turn": 14.0, "lean": 47.0, **ARMS, "hand_r": (-6.0, 70.0, 34.0),
         "hand_l": (42.0, 2.0, 80.0), "blade": (0.2, 1.0, -0.1), "foot_l": (6.0, 32.0, 0.0), "foot_r": (-4.0, -8.0, 0.0)},
        {"at": 0.62, "foot_l": (3.0, 14.0, 7.0), "foot_r": (-2.0, -4.0, 1.0)},
        {"at": 0.8, **NOTHING, **AXE},
    ]},

    # ------------------------------------------------------------------ THE STAFF
    # Basic attack, one: the staff's head pushed forward out of both hands.
    "PM_Own_Staff_Push": {"seconds": 0.7, "strike": 0.26, "keys": [
        {"at": 0.0, **NOTHING, **LONG, "shaft_at": 36.0},
        {"at": 0.14, "pelvis": (-1.0, -6.0, -5.0), "hips_turn": -16.0, "chest_turn": -34.0, "lean": -4.0, **BOTH, "hand_r": (-24.0, 16.0, 116.0),
         "blade": (0.3, 0.7, 0.6), "shaft_at": 26.0, "foot_l": (0.0, 5.0, 0.0)},
        {"at": 0.26, "pelvis": (0.0, 9.0, -9.0), "hips_turn": 0.0, "chest_turn": 2.0, "lean": 10.0, **BOTH, "hand_r": (-10.0, 46.0, 118.0),
         "blade": (0.03, 1.0, 0.25), "shaft_at": 12.0, "foot_l": (3.0, 20.0, 0.0)},
        {"at": 0.38, "pelvis": (0.0, 9.0, -9.0), "hips_turn": 0.0, "chest_turn": 2.0, "lean": 10.0, **BOTH, "hand_r": (-10.0, 46.0, 119.0),
         "blade": (0.03, 1.0, 0.3), "shaft_at": 12.0, "foot_l": (3.0, 20.0, 0.0)},
        {"at": 0.7, **NOTHING, **LONG, "shaft_at": 36.0},
    ]},
    # Basic attack, two: its head swung up from beside the right foot.
    "PM_Own_Staff_Up": {"seconds": 0.7, "strike": 0.26, "keys": [
        {"at": 0.0, **NOTHING, **LONG, "shaft_at": 36.0},
        {"at": 0.14, "pelvis": (-3.0, -4.0, -14.0), "hips_turn": -18.0, "chest_turn": -40.0, "lean": 14.0, **BOTH, "hand_r": (-28.0, 28.0, 100.0),
         "blade": (0.1, 0.75, -0.6), "shaft_at": 14.0, "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.26, "through": True, "pelvis": (0.0, 9.0, -7.0), "hips_turn": 4.0, "chest_turn": 8.0, "lean": 4.0, **BOTH, "hand_r": (-10.0, 46.0, 118.0),
         "blade": (0.03, 1.0, 0.2), "shaft_at": 12.0, "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.38, "pelvis": (0.0, 8.0, -4.0), "hips_turn": 6.0, "chest_turn": 14.0, "lean": -5.0, **BOTH, "hand_r": (-10.0, 42.0, 138.0),
         "blade": (0.1, 0.6, 0.8), "shaft_at": 12.0},
        {"at": 0.7, **NOTHING, **LONG, "shaft_at": 36.0},
    ]},
    # Quarry: the staff held out in one hand and pointed at the prey, the free arm behind.
    "PM_Own_Staff_Point": {"seconds": 0.8, "strike": 0.28, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **LONG, "shaft_at": 36.0},
        {"at": 0.14, "pelvis": (0.0, -4.0, -4.0), "hips_turn": -14.0, "chest_turn": -36.0, "lean": -4.0, **ARMS, "hand_r": (-40.0, 10.0, 130.0),
         "hand_l": (26.0, 34.0, 114.0), "blade": (0.0, 0.4, 0.9), "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.28, "pelvis": (0.0, 8.0, -8.0), "hips_turn": 10.0, "chest_turn": 28.0, "lean": 8.0, **ARMS, "hand_r": (-8.0, 74.0, 132.0),
         "hand_l": (44.0, -20.0, 98.0), "blade": (0.0, 1.0, 0.1), "foot_l": (2.0, 16.0, 0.0)},
        {"at": 0.52, "pelvis": (0.0, 8.0, -8.0), "hips_turn": 10.0, "chest_turn": 28.0, "lean": 8.0, **ARMS, "hand_r": (-8.0, 74.0, 134.0),
         "hand_l": (44.0, -20.0, 98.0), "blade": (0.0, 1.0, 0.12), "foot_l": (2.0, 16.0, 0.0)},
        {"at": 0.8, **NOTHING, **LONG, "shaft_at": 36.0},
    ]},
    # Compel: drawn back to the ribs, driven forward with both hands, and held there while the servants strike.
    "PM_Own_Staff_Compel": {"seconds": 1.1, "strike": 0.4, "keys": [
        {"at": 0.0, **NOTHING, **LONG, "shaft_at": 36.0},
        {"at": 0.22, "pelvis": (-3.0, -12.0, -16.0), "hips_turn": -28.0, "chest_turn": -54.0, "lean": 0.0, **BOTH, "hand_r": (-30.0, 0.0, 116.0),
         "blade": (0.3, 1.0, 0.15), "shaft_at": 28.0, "foot_l": (0.0, 4.0, 0.0)},
        {"at": 0.32, "foot_l": (3.0, 24.0, 8.0)},
        {"at": 0.4, "pelvis": (0.0, 18.0, -24.0), "hips_turn": 4.0, "chest_turn": 8.0, "lean": 18.0, **BOTH, "hand_r": (-6.0, 62.0, 124.0),
         "blade": (0.02, 1.0, 0.05), "shaft_at": 10.0, "foot_l": (6.0, 42.0, 0.0), "foot_r": (-4.0, -8.0, 0.0)},
        {"at": 0.72, "pelvis": (0.0, 19.0, -25.0), "hips_turn": 4.0, "chest_turn": 9.0, "lean": 19.0, **BOTH, "hand_r": (-6.0, 63.0, 124.0),
         "blade": (0.02, 1.0, 0.05), "shaft_at": 10.0, "foot_l": (6.0, 42.0, 0.0), "foot_r": (-4.0, -8.0, 0.0)},
        {"at": 0.92, "foot_l": (3.0, 18.0, 7.0), "foot_r": (-2.0, -4.0, 1.0)},
        {"at": 1.1, **NOTHING, **LONG, "shaft_at": 36.0},
    ]},
    # Subjugate: the staff held out, the open hand beside it, and that hand slowly closes and is drawn down to the chest.
    "PM_Own_Staff_Close": {"seconds": 1.4, "strike": 0.7, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **LONG, "shaft_at": 36.0},
        {"at": 0.22, "pelvis": (0.0, 4.0, -8.0), "chest_turn": 4.0, "lean": 6.0, **ARMS, "hand_r": (-28.0, 58.0, 124.0), "hand_l": (22.0, 70.0, 138.0),
         "blade": (0.1, 0.8, 0.6), "foot_l": (4.0, 14.0, 0.0), "foot_r": (-4.0, 0.0, 0.0)},
        {"at": 0.62, "pelvis": (0.0, 3.0, -12.0), "chest_turn": 0.0, "lean": 4.0, **ARMS, "hand_r": (-28.0, 58.0, 124.0), "hand_l": (16.0, 52.0, 132.0),
         "blade": (0.1, 0.8, 0.6), "foot_l": (4.0, 14.0, 0.0), "foot_r": (-4.0, 0.0, 0.0)},
        {"at": 0.7, "pelvis": (0.0, 0.0, -20.0), "chest_turn": -10.0, "lean": 14.0, **ARMS, "hand_r": (-30.0, 56.0, 116.0), "hand_l": (10.0, 30.0, 108.0),
         "blade": (0.1, 0.9, 0.4), "foot_l": (4.0, 14.0, 0.0), "foot_r": (-4.0, 0.0, 0.0)},
        {"at": 1.04, "pelvis": (0.0, 0.0, -22.0), "chest_turn": -11.0, "lean": 15.0, **ARMS, "hand_r": (-30.0, 55.0, 114.0), "hand_l": (10.0, 28.0, 104.0),
         "blade": (0.1, 0.9, 0.4), "foot_l": (4.0, 14.0, 0.0), "foot_r": (-4.0, 0.0, 0.0)},
        {"at": 1.4, **NOTHING, **LONG, "shaft_at": 36.0},
    ]},
    # Vesselstep: out of the column of fire the user strikes the staff's foot on the floor.
    "PM_Own_Staff_Strike": {"seconds": 0.8, "strike": 0.1, "comes_from_another": True, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, "pelvis": (0.0, 0.0, -4.0), "lean": -6.0, **BOTH, "hand_r": (-10.0, 34.0, 134.0), "hand_l": (10.0, 38.0, 150.0),
         "blade": (0.0, 0.1, 1.0), "shaft_at": 22.0, "foot_l": (8.0, 16.0, 0.0), "foot_r": (-8.0, -10.0, 0.0)},
        {"at": 0.1, **STRUCK},
        {"at": 0.36, **STRUCK, "pelvis": (0.0, 2.0, -28.0), "lean": 22.0},
        {"at": 0.58, "foot_l": (4.0, 7.0, 6.0), "foot_r": (-4.0, -5.0, 1.0)},
        {"at": 0.8, **NOTHING, **LONG, "shaft_at": 36.0},
    ]},
    # Summon Imp: the staff's head set to the floor ahead and pulled up and to the side against a weight, as if a thick cloth tore.
    "PM_Own_Staff_Tear": {"seconds": 1.2, "strike": 0.5, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **LONG, "shaft_at": 36.0},
        {"at": 0.22, "pelvis": (0.0, 8.0, -34.0), "hips_turn": 4.0, "chest_turn": 14.0, "lean": 40.0, **BOTH, "hand_r": (-6.0, 48.0, 72.0),
         "blade": (0.1, 0.8, -0.6), "shaft_at": 24.0, "foot_l": (6.0, 26.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 0.36, "pelvis": (0.0, 2.0, -34.0), "hips_turn": 0.0, "chest_turn": 6.0, "lean": 30.0, **BOTH, "hand_r": (-12.0, 42.0, 80.0),
         "blade": (0.1, 0.9, -0.35), "shaft_at": 24.0, "foot_l": (6.0, 26.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 0.5, "through": True, "pelvis": (-2.0, -6.0, -14.0), "hips_turn": -14.0, "chest_turn": -34.0, "lean": -2.0, **BOTH, "hand_r": (-30.0, 26.0, 118.0),
         "blade": (0.0, 0.8, 0.6), "shaft_at": 24.0, "foot_l": (6.0, 26.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 0.62, "pelvis": (-3.0, -9.0, -8.0), "hips_turn": -20.0, "chest_turn": -50.0, "lean": -14.0, **BOTH, "hand_r": (-38.0, 14.0, 146.0),
         "blade": (-0.2, 0.4, 0.9), "shaft_at": 24.0, "foot_l": (6.0, 26.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 0.82, "pelvis": (-3.0, -9.0, -9.0), "hips_turn": -20.0, "chest_turn": -50.0, "lean": -13.0, **BOTH, "hand_r": (-38.0, 14.0, 145.0),
         "blade": (-0.2, 0.4, 0.9), "shaft_at": 24.0, "foot_l": (6.0, 26.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 1.02, "foot_l": (3.0, 12.0, 7.0), "foot_r": (-3.0, -4.0, 1.0)},
        {"at": 1.2, **NOTHING, **LONG, "shaft_at": 36.0},
    ]},

    # ------------------------------------------------------------------ THE WAND, held like a pen that is flung and not like a blade
    # Basic attack, one: a flick of the wrist outward.
    "PM_Own_Wand_Out": {"seconds": 0.6, "strike": 0.2, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.11, "pelvis": (0.0, -2.0, -3.0), "hips_turn": 4.0, "chest_turn": 14.0, "lean": 2.0, **ARMS, "hand_r": (4.0, 40.0, 128.0),
         "hand_l": (34.0, 14.0, 100.0), "blade": (0.8, 0.1, 0.6), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.2, "pelvis": (0.0, 4.0, -6.0), "hips_turn": 0.0, "chest_turn": 2.0, "lean": 7.0, **ARMS, "hand_r": (-16.0, 62.0, 126.0),
         "hand_l": (34.0, 6.0, 98.0), "blade": (-0.05, 1.0, 0.1), "foot_r": (0.0, 9.0, 0.0)},
        {"at": 0.3, "pelvis": (0.0, 4.0, -6.0), "hips_turn": -4.0, "chest_turn": -12.0, "lean": 6.0, **ARMS, "hand_r": (-34.0, 54.0, 126.0),
         "hand_l": (32.0, 10.0, 98.0), "blade": (-0.7, 0.8, 0.0), "foot_r": (0.0, 9.0, 0.0)},
        {"at": 0.6, **NOTHING, **AXE},
    ]},
    # Basic attack, two: a flick back across the body.
    "PM_Own_Wand_Back": {"seconds": 0.6, "strike": 0.2, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.11, "pelvis": (0.0, -2.0, -3.0), "hips_turn": -8.0, "chest_turn": -24.0, "lean": 0.0, **ARMS, "hand_r": (-44.0, 24.0, 130.0),
         "hand_l": (24.0, 28.0, 104.0), "blade": (-0.7, 0.0, 0.7), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.2, "pelvis": (0.0, 4.0, -6.0), "hips_turn": 0.0, "chest_turn": 0.0, "lean": 7.0, **ARMS, "hand_r": (-20.0, 62.0, 124.0),
         "hand_l": (34.0, 8.0, 100.0), "blade": (0.0, 1.0, 0.1), "foot_r": (0.0, 9.0, 0.0)},
        {"at": 0.3, "pelvis": (0.0, 4.0, -6.0), "hips_turn": 6.0, "chest_turn": 18.0, "lean": 7.0, **ARMS, "hand_r": (4.0, 52.0, 118.0),
         "hand_l": (38.0, 0.0, 98.0), "blade": (0.7, 0.8, -0.1), "foot_r": (0.0, 9.0, 0.0)},
        {"at": 0.6, **NOTHING, **AXE},
    ]},
    # Hex of Cinders: a quick sign drawn in the air before the face, three strokes and the point set in the middle of it.
    "PM_Own_Wand_Sign": {"seconds": 0.9, "strike": 0.46, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.12, "pelvis": (0.0, 0.0, -4.0), "chest_turn": -4.0, "lean": 0.0, **ARMS, "hand_r": (-14.0, 48.0, 156.0), "hand_l": (32.0, 16.0, 100.0),
         "blade": (0.0, 0.8, 0.5)},
        {"at": 0.21, **ARMS, "hand_r": (-34.0, 48.0, 124.0), "blade": (-0.2, 1.0, 0.0)},
        {"at": 0.3, **ARMS, "hand_r": (6.0, 50.0, 126.0), "blade": (0.2, 1.0, 0.0)},
        {"at": 0.38, "pelvis": (0.0, -3.0, -5.0), "chest_turn": -10.0, "lean": -2.0, **ARMS, "hand_r": (-16.0, 38.0, 142.0), "blade": (0.0, 0.7, 0.7),
         "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.46, "pelvis": (0.0, 6.0, -8.0), "chest_turn": 6.0, "lean": 8.0, **ARMS, "hand_r": (-12.0, 70.0, 134.0), "hand_l": (36.0, 4.0, 98.0),
         "blade": (0.0, 1.0, 0.0), "foot_r": (0.0, 12.0, 0.0)},
        {"at": 0.62, "pelvis": (0.0, 6.0, -8.0), "chest_turn": 7.0, "lean": 8.0, **ARMS, "hand_r": (-12.0, 70.0, 133.0), "hand_l": (36.0, 4.0, 98.0),
         "blade": (0.0, 1.0, 0.0), "foot_r": (0.0, 12.0, 0.0)},
        {"at": 0.9, **NOTHING, **AXE},
    ]},
    # Malefice: drawn back beside the ear, and flung from the wrist with half a step.
    "PM_Own_Wand_Fling": {"seconds": 0.8, "strike": 0.3, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.16, "pelvis": (-2.0, -7.0, -6.0), "hips_turn": -16.0, "chest_turn": -40.0, "lean": -5.0, **ARMS, "hand_r": (-32.0, 4.0, 162.0),
         "hand_l": (16.0, 44.0, 122.0), "blade": (0.0, -0.3, 1.0), "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.23, "foot_l": (2.0, 14.0, 7.0)},
        {"at": 0.3, "pelvis": (0.0, 13.0, -13.0), "hips_turn": 8.0, "chest_turn": 20.0, "lean": 14.0, **ARMS, "hand_r": (-6.0, 80.0, 126.0),
         "hand_l": (40.0, -4.0, 100.0), "blade": (0.0, 1.0, -0.1), "foot_l": (4.0, 28.0, 0.0)},
        {"at": 0.46, "pelvis": (0.0, 13.0, -14.0), "hips_turn": 9.0, "chest_turn": 23.0, "lean": 15.0, **ARMS, "hand_r": (-4.0, 79.0, 118.0),
         "hand_l": (40.0, -6.0, 100.0), "blade": (0.0, 1.0, -0.4), "foot_l": (4.0, 28.0, 0.0)},
        {"at": 0.62, "foot_l": (2.0, 13.0, 6.0)},
        {"at": 0.8, **NOTHING, **AXE},
    ]},
    # Anathema: both arms lifted slowly to the sky, and torn down.
    "PM_Own_Wand_Condemn": {"seconds": 1.3, "strike": 0.6, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.36, "pelvis": (0.0, -2.0, -2.0), "chest_turn": 0.0, "lean": -14.0, **ARMS, "hand_r": (-34.0, 18.0, 188.0), "hand_l": (34.0, 18.0, 188.0),
         "blade": (0.2, 0.1, 1.0), "foot_l": (4.0, 8.0, 0.0), "foot_r": (-6.0, -6.0, 0.0)},
        {"at": 0.49, "pelvis": (0.0, -3.0, -1.0), "chest_turn": 0.0, "lean": -18.0, **ARMS, "hand_r": (-34.0, 14.0, 190.0), "hand_l": (34.0, 14.0, 190.0),
         "blade": (0.2, 0.0, 1.0)},
        {"at": 0.6, "pelvis": (0.0, 4.0, -30.0), "chest_turn": 0.0, "lean": 34.0, **ARMS, "hand_r": (-30.0, 48.0, 84.0), "hand_l": (30.0, 48.0, 84.0),
         "blade": (0.0, 0.8, -0.6), "foot_l": (4.0, 8.0, 0.0), "foot_r": (-6.0, -6.0, 0.0)},
        {"at": 0.9, "pelvis": (0.0, 4.0, -32.0), "chest_turn": 0.0, "lean": 36.0, **ARMS, "hand_r": (-32.0, 46.0, 80.0), "hand_l": (32.0, 46.0, 80.0),
         "blade": (0.0, 0.8, -0.6), "foot_l": (4.0, 8.0, 0.0), "foot_r": (-6.0, -6.0, 0.0)},
        {"at": 1.3, **NOTHING, **AXE},
    ]},
    # Foul Wake: out of the smoke gliding backward, the wand sweeping across in front.
    "PM_Own_Wand_Slip": {"seconds": 0.8, "strike": 0.1, "comes_from_another": True, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **SLIPS},
        {"at": 0.1, "pelvis": (0.0, -10.0, -25.0), "hips_turn": -8.0, "chest_turn": -18.0, "lean": 20.0, **ARMS, "hand_r": (-28.0, 62.0, 110.0),
         "hand_l": (36.0, 18.0, 114.0), "blade": (-0.2, 1.0, 0.0), "foot_l": (6.0, 24.0, 0.0), "foot_r": (-6.0, -26.0, 0.0)},
        {"at": 0.26, "pelvis": (0.0, -10.0, -24.0), "hips_turn": 8.0, "chest_turn": 30.0, "lean": 18.0, **ARMS, "hand_r": (26.0, 52.0, 114.0),
         "hand_l": (42.0, -8.0, 108.0), "blade": (0.8, 0.6, 0.1), "foot_l": (6.0, 24.0, 0.0), "foot_r": (-6.0, -26.0, 0.0)},
        {"at": 0.4, "foot_l": (6.0, 24.0, 0.0), "foot_r": (-6.0, -26.0, 0.0)},
        {"at": 0.5, "foot_l": (4.0, 13.0, 7.0), "foot_r": (-6.0, -26.0, 0.0)},
        {"at": 0.6, "foot_l": (0.0, 0.0, 0.0), "foot_r": (-3.0, -14.0, 7.0)},
        {"at": 0.8, **NOTHING, **AXE},
    ]},
    # Whisper of Madness: the wand lifted to the lips, the head bent to it, and lowered toward the enemy.
    "PM_Own_Wand_Whisper": {"seconds": 1.1, "strike": 0.46, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.24, "pelvis": (0.0, 0.0, -4.0), "chest_turn": 4.0, "lean": 8.0, **ARMS, "hand_r": (-12.0, 24.0, 138.0), "hand_l": (10.0, 26.0, 124.0),
         "blade": (0.35, 0.3, 1.0)},
        {"at": 0.46, "pelvis": (0.0, 0.0, -6.0), "chest_turn": 4.0, "lean": 12.0, **ARMS, "hand_r": (-12.0, 26.0, 137.0), "hand_l": (10.0, 28.0, 123.0),
         "blade": (0.35, 0.4, 1.0)},
        {"at": 0.62, "pelvis": (0.0, 2.0, -6.0), "chest_turn": 0.0, "lean": 8.0, **ARMS, "hand_r": (-18.0, 58.0, 128.0), "hand_l": (28.0, 22.0, 108.0),
         "blade": (0.0, 1.0, 0.1)},
        {"at": 0.8, "pelvis": (0.0, 2.0, -6.0), "chest_turn": 0.0, "lean": 8.0, **ARMS, "hand_r": (-18.0, 58.0, 126.0), "hand_l": (28.0, 22.0, 108.0),
         "blade": (0.0, 1.0, 0.0)},
        {"at": 1.1, **NOTHING, **AXE},
    ]},

    # ------------------------------------------------------------------ THE WHIP: the arm goes far back, forward, AND IS STOPPED SHORT, which is what cracks it
    # Coil of Embers: the whip's hand led once over the head from right to left and laid down before the hip. Nothing below the hips, so that the user walks on.
    "PM_Own_Whip_Coil": {"seconds": 1.0, "strike": None, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.18, "chest_turn": -16.0, "lean": 0.0, **ARMS, "hand_r": (-54.0, 6.0, 158.0), "hand_l": (34.0, 14.0, 104.0), "blade": (-0.9, 0.0, 0.4)},
        {"at": 0.32, "chest_turn": 0.0, "lean": -4.0, **ARMS, "hand_r": (-22.0, 28.0, 186.0), "hand_l": (38.0, 8.0, 102.0), "blade": (0.0, 1.0, 0.2)},
        {"at": 0.46, "chest_turn": 16.0, "lean": 0.0, **ARMS, "hand_r": (8.0, 30.0, 172.0), "hand_l": (40.0, 0.0, 100.0), "blade": (1.0, 0.1, 0.1)},
        {"at": 0.62, "chest_turn": 14.0, "lean": 5.0, **ARMS, "hand_r": (8.0, 42.0, 120.0), "hand_l": (40.0, 2.0, 100.0), "blade": (0.7, 0.7, -0.1)},
        {"at": 0.76, "chest_turn": -10.0, "lean": 4.0, **ARMS, "hand_r": (-34.0, 28.0, 98.0), "hand_l": (32.0, 12.0, 100.0), "blade": (-0.5, 0.8, -0.1)},
        {"at": 1.0, **NOTHING, **AXE},
    ]},
    # Searing Lash: the whole arm swung far back, a long step, and the whip cracked with the whole body.
    "PM_Own_Whip_Lash": {"seconds": 1.1, "strike": 0.42, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.22, "pelvis": (-4.0, -13.0, -10.0), "hips_turn": -36.0, "chest_turn": -80.0, "lean": -8.0, **ARMS, "hand_r": (-40.0, -46.0, 152.0),
         "hand_l": (8.0, 54.0, 128.0), "blade": (-0.2, -1.0, 0.1), "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.32, "pelvis": (-3.0, -4.0, -12.0), "hips_turn": -22.0, "chest_turn": -54.0, "lean": 0.0, **ARMS, "hand_r": (-40.0, -20.0, 174.0),
         "hand_l": (24.0, 34.0, 118.0), "blade": (0.0, -0.8, 0.6), "foot_l": (4.0, 24.0, 9.0)},
        {"at": 0.42, "pelvis": (0.0, 22.0, -24.0), "hips_turn": 16.0, "chest_turn": 36.0, "lean": 24.0, **ARMS, "hand_r": (-2.0, 90.0, 118.0),
         "hand_l": (44.0, -18.0, 98.0), "blade": (0.0, 1.0, -0.1), "foot_l": (6.0, 46.0, 0.0), "foot_r": (-4.0, -4.0, 0.0)},
        {"at": 0.54, "pelvis": (0.0, 18.0, -23.0), "hips_turn": 12.0, "chest_turn": 26.0, "lean": 18.0, **ARMS, "hand_r": (-14.0, 70.0, 112.0),
         "hand_l": (44.0, -16.0, 98.0), "blade": (0.0, 1.0, 0.3), "foot_l": (6.0, 46.0, 0.0), "foot_r": (-4.0, -4.0, 0.0)},
        {"at": 0.72, "pelvis": (0.0, 18.0, -23.0), "hips_turn": 12.0, "chest_turn": 26.0, "lean": 18.0, **ARMS, "hand_r": (-16.0, 68.0, 108.0),
         "hand_l": (44.0, -16.0, 98.0), "blade": (0.0, 1.0, 0.1), "foot_l": (6.0, 46.0, 0.0), "foot_r": (-4.0, -4.0, 0.0)},
        {"at": 0.9, "foot_l": (3.0, 22.0, 8.0), "foot_r": (-2.0, -2.0, 1.0)},
        {"at": 1.1, **NOTHING, **AXE},
    ]},
    # The Gathering: once round on the spot with the arm out, and then a pull with both arms, down to the hips.
    "PM_Own_Whip_Gather": {"seconds": 1.4, "strike": 0.7, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.14, "pelvis": (-3.0, -5.0, -12.0), "hips_turn": -24.0, "chest_turn": -54.0, "lean": 6.0, **ARMS, "hand_r": (-58.0, -8.0, 132.0),
         "hand_l": (8.0, 38.0, 114.0), "blade": (-0.9, -0.3, 0.1), "spins": 0.0},
        {"at": 0.23, "foot_l": (4.0, 8.0, 9.0), "foot_r": (-4.0, -8.0, 1.0)},
        {"at": 0.32, "pelvis": (0.0, 0.0, -14.0), "hips_turn": 4.0, "chest_turn": 8.0, "lean": 6.0, **ARMS, "hand_r": (-30.0, 62.0, 136.0),
         "hand_l": (56.0, -6.0, 116.0), "blade": (-0.3, 1.0, 0.1), "foot_l": (4.0, 8.0, 1.0), "foot_r": (-4.0, -8.0, 9.0)},
        {"at": 0.42, "foot_l": (4.0, 8.0, 9.0), "foot_r": (-4.0, -8.0, 1.0)},
        {"at": 0.52, "pelvis": (0.0, 10.0, -12.0), "hips_turn": 8.0, "chest_turn": 12.0, "lean": 18.0, **ARMS, "hand_r": (-10.0, 80.0, 128.0),
         "hand_l": (8.0, 72.0, 122.0), "blade": (0.0, 1.0, 0.1), "foot_l": (6.0, 26.0, 0.0), "foot_r": (-6.0, -10.0, 0.0), "spins": 360.0},
        {"at": 0.7, "pelvis": (0.0, -14.0, -30.0), "hips_turn": -8.0, "chest_turn": -20.0, "lean": -8.0, **ARMS, "hand_r": (-32.0, 10.0, 98.0),
         "hand_l": (6.0, 24.0, 98.0), "blade": (0.0, 1.0, 0.1), "foot_l": (6.0, 26.0, 0.0), "foot_r": (-6.0, -10.0, 0.0), "spins": 360.0},
        {"at": 0.98, "pelvis": (0.0, -15.0, -32.0), "hips_turn": -9.0, "chest_turn": -22.0, "lean": -9.0, **ARMS, "hand_r": (-33.0, 8.0, 95.0),
         "hand_l": (5.0, 22.0, 95.0), "blade": (0.0, 1.0, 0.1), "foot_l": (6.0, 26.0, 0.0), "foot_r": (-6.0, -10.0, 0.0), "spins": 360.0},
        {"at": 1.18, "foot_l": (3.0, 12.0, 7.0), "foot_r": (-3.0, -5.0, 1.0)},
        {"at": 1.4, **NOTHING, **AXE, "spins": 360.0},
    ]},
    # Reel, 0.3 seconds: the whip thrown far ahead, and the body pulled after it by the arm.
    "PM_Own_Whip_Reel": {"seconds": 0.3, "strike": None, "goes_on": True, "drags": True, "lands_with": "PM_Own_Whip_Reel_End", "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.07, "pelvis": (0.0, 8.0, -14.0), "hips_turn": 14.0, "chest_turn": 30.0, "lean": 18.0, **ARMS, "hand_r": (-6.0, 82.0, 130.0),
         "hand_l": (40.0, -8.0, 100.0), "blade": (0.0, 1.0, 0.1), "foot_l": (2.0, 8.0, 3.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.13, **REELED},
        {"at": 0.21, **REELED},
        {"at": 0.3, **REELED_IN},
    ]},
    # And as it ends: the feet catch, and the body rises over them.
    "PM_Own_Whip_Reel_End": {"seconds": 0.8, "strike": 0.1, "comes_from_another": True, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **REELED, "foot_l": (4.0, 6.0, 4.0), "foot_r": (-4.0, -26.0, 6.0)},
        {"at": 0.1, **REELED_IN},
        {"at": 0.3, **REELED_IN, "pelvis": (0.0, 6.0, -30.0), "lean": 26.0},
        {"at": 0.54, "foot_l": (3.0, 14.0, 7.0), "foot_r": (-4.0, -4.0, 1.0)},
        {"at": 0.8, **NOTHING, **AXE},
    ]},
    # ITS SKILL ENCHANTMENT: the user stays, throws the whip and hauls the enemy in with both hands.
    "PM_Own_Whip_Haul": {"seconds": 0.9, "strike": 0.24, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.12, "pelvis": (0.0, 8.0, -10.0), "hips_turn": 8.0, "chest_turn": 14.0, "lean": 16.0, **ARMS, "hand_r": (-10.0, 80.0, 128.0),
         "hand_l": (10.0, 68.0, 120.0), "blade": (0.0, 1.0, 0.1), "foot_l": (6.0, 24.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 0.24, "pelvis": (0.0, -8.0, -24.0), "hips_turn": -6.0, "chest_turn": -12.0, "lean": -10.0, **ARMS, "hand_r": (-24.0, 34.0, 112.0),
         "hand_l": (6.0, 42.0, 108.0), "blade": (0.0, 1.0, 0.1), "foot_l": (6.0, 24.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 0.46, "pelvis": (0.0, -14.0, -28.0), "hips_turn": -14.0, "chest_turn": -34.0, "lean": -14.0, **ARMS, "hand_r": (-44.0, 0.0, 102.0),
         "hand_l": (0.0, 24.0, 104.0), "blade": (-0.1, 1.0, 0.1), "foot_l": (6.0, 24.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 0.7, "foot_l": (3.0, 11.0, 7.0), "foot_r": (-3.0, -4.0, 1.0)},
        {"at": 0.9, **NOTHING, **AXE},
    ]},
    # Tether: cracked twice, once at each of the two, to the right and to the left.
    "PM_Own_Whip_Twice": {"seconds": 1.1, "strike": 0.26, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.13, "pelvis": (-2.0, -5.0, -6.0), "hips_turn": -18.0, "chest_turn": -46.0, "lean": -4.0, **ARMS, "hand_r": (-46.0, -18.0, 154.0),
         "hand_l": (14.0, 38.0, 114.0), "blade": (-0.4, -0.9, 0.3), "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.2, "foot_l": (3.0, 10.0, 6.0)},
        {"at": 0.26, "pelvis": (0.0, 9.0, -12.0), "hips_turn": 0.0, "chest_turn": 2.0, "lean": 12.0, **ARMS, "hand_r": (-26.0, 72.0, 124.0),
         "hand_l": (38.0, 2.0, 104.0), "blade": (-0.2, 1.0, 0.0), "foot_l": (6.0, 22.0, 0.0), "foot_r": (-2.0, 0.0, 0.0)},
        {"at": 0.4, "pelvis": (0.0, 5.0, -10.0), "hips_turn": -2.0, "chest_turn": -4.0, "lean": 0.0, **ARMS, "hand_r": (-14.0, 24.0, 176.0),
         "hand_l": (36.0, 12.0, 106.0), "blade": (0.4, -0.7, 0.6), "foot_l": (6.0, 22.0, 0.0), "foot_r": (-2.0, 0.0, 0.0)},
        {"at": 0.52, "pelvis": (0.0, 12.0, -15.0), "hips_turn": 12.0, "chest_turn": 30.0, "lean": 16.0, **ARMS, "hand_r": (14.0, 76.0, 122.0),
         "hand_l": (44.0, -12.0, 102.0), "blade": (0.3, 1.0, 0.0), "foot_l": (6.0, 22.0, 0.0), "foot_r": (-2.0, 0.0, 0.0)},
        {"at": 0.66, "pelvis": (0.0, 9.0, -14.0), "hips_turn": 8.0, "chest_turn": 20.0, "lean": 12.0, **ARMS, "hand_r": (-2.0, 58.0, 116.0),
         "hand_l": (44.0, -10.0, 102.0), "blade": (0.1, 1.0, 0.3), "foot_l": (6.0, 22.0, 0.0), "foot_r": (-2.0, 0.0, 0.0)},
        {"at": 0.88, "foot_l": (3.0, 10.0, 6.0), "foot_r": (-1.0, 0.0, 1.0)},
        {"at": 1.1, **NOTHING, **AXE},
    ]},

    # ------------------------------------------------------------------ THE AURA, with any weapon in the hand
    # Conflagration: the free hand opened low, turned up and lifted, as one lifts a flame. Nothing below the hips, so that the user walks on.
    "PM_Own_Aura_Kindle": {"seconds": 0.8, "strike": None, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.18, "chest_turn": -6.0, "lean": 8.0, "by_key_l": 1.0, "hand_l": (30.0, 40.0, 92.0)},
        {"at": 0.4, "chest_turn": -10.0, "lean": -3.0, "by_key_l": 1.0, "hand_l": (34.0, 42.0, 142.0)},
        {"at": 0.54, "chest_turn": -10.0, "lean": -3.0, "by_key_l": 1.0, "hand_l": (36.0, 42.0, 144.0)},
        {"at": 0.8, **NOTHING, **AXE},
    ]},
}
