"""The Void's own clips, from key poses as in `tools/own_movements.py`, which says what each figure means.

`tools/generate_own_movements.py` makes them. The page of the Void's looks (`docs/Skill_Looks.md`, "Void") says what each must show. A clip that
begins in another one's pose says `comes_from_another`, one that ends in the middle of a movement `goes_on`, and one that lifts or slides the
left foot too `both_feet`; a leap names the clip it `lands_with`. `tools/tests/test_own_movements.py` asks for these.
"""
from __future__ import annotations

from own_movements import CARRIED, HELD, NOTHING

ARMS = {"by_key_r": 1.0, "by_key_l": 1.0}
#: Where the hands hang with nothing done, near the standing pose's, so that the way into a movement is short.
BARE = {"hand_r": (-26.0, 8.0, 96.0), "hand_l": (26.0, 18.0, 96.0), "blade": (0.0, 1.0, 0.1)}
#: The handle of a whip points up and forward at rest.
WHIP = {"hand_r": (-28.0, 10.0, 98.0), "hand_l": (26.0, 16.0, 98.0), "blade": (-0.1, 0.8, 0.5)}

#: Pounce as it lands: on both hands and bent knees, the back level, the head up.
ALL_FOURS = {"pelvis": (0.0, -8.0, -52.0), "hips_turn": 0.0, "chest_turn": 0.0, "lean": 86.0, **ARMS, "hand_r": (-34.0, 58.0, 9.0),
             "hand_l": (34.0, 66.0, 9.0), "blade": (0.0, 1.0, -0.1), "foot_l": (10.0, 14.0, 0.0), "foot_r": (-12.0, -30.0, 0.0)}
#: Many Arms between two lashes: both hands up and apart, as a conductor holds them.
LED = {"pelvis": (0.0, 2.0, -10.0), "hips_turn": 0.0, "chest_turn": 0.0, "lean": -6.0, **ARMS, "hand_r": (-42.0, 24.0, 172.0),
       "hand_l": (42.0, 24.0, 172.0), "blade": (-0.2, 0.2, 1.0), "foot_l": (6.0, 8.0, 0.0), "foot_r": (-6.0, -6.0, 0.0)}
#: A staff is carried as every long weapon is, the left hand on it above the right one.
STAFF = {"hand_r": (-28.0, 18.0, 104.0), "hand_l": (25.0, 15.0, 100.0), "blade": (0.1, 0.6, 0.8), "shaft_at": 36.0}
#: Both hands on the staff.
ON_IT = {"by_key_r": 1.0, "on_shaft": 1.0}
#: Shard Rain: the staff upright in one hand beside the body, its foot off the floor so that the user can walk.
UPRIGHT = {**ARMS, "on_shaft": 0.0, "hand_r": (-36.0, 30.0, 122.0), "blade": (0.0, 0.05, 1.0)}
#: And the free hand back at the shoulder, where the next piece of glass has come up.
FETCHES = {**UPRIGHT, "pelvis": (0.0, -2.0, -4.0), "hips_turn": 0.0, "chest_turn": 22.0, "lean": -6.0, "hand_l": (34.0, 2.0, 150.0)}
#: Swallowed Light: the greatsword level before the chest, its flat to the front, the left hand under the blade.
SHOWN = {**NOTHING, **HELD, "shaft_at": 44.0, "foot_l": (6.0, 14.0, 0.0), "pelvis": (0.0, 2.0, -9.0), "hips_turn": -4.0, "chest_turn": -8.0, "lean": 4.0,
         "hand_r": (-30.0, 38.0, 130.0), "blade": (0.97, 0.24, 0.02)}
#: Collapse: the sword in the floor between wide feet, and the whole weight on it.
LEANS = {**NOTHING, **HELD, "pelvis": (0.0, 6.0, -44.0), "chest_turn": -10.0, "lean": 46.0, "hand_r": (-6.0, 46.0, 84.0), "blade": (0.0, 0.12, -1.0),
         "foot_l": (13.0, 10.0, 0.0), "foot_r": (-13.0, -8.0, 0.0)}
#: Fall Inward as it lands: on the right knee, the left hand on the floor, the sword held out behind.
ONE_KNEE = {**NOTHING, **ARMS, "pelvis": (0.0, -6.0, -53.0), "hips_turn": 8.0, "chest_turn": -16.0, "lean": 50.0, "hand_r": (-52.0, 0.0, 78.0), "hand_l": (16.0, 46.0, 9.0),
            "blade": (-0.72, -0.62, 0.3), "foot_l": (8.0, 26.0, 0.0), "foot_r": (-8.0, -36.0, 2.0)}

CLIPS = {
    # ------------------------------------------------------------------ THE FIST: IT EATS
    # Basic attack, one: a straight punch from the hip, the whole right side behind it, and the fist back at once.
    "PM_Own_Fist_Punch": {"seconds": 0.7, "strike": 0.2, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.1, "pelvis": (-2.0, -5.0, -7.0), "hips_turn": -20.0, "chest_turn": -44.0, "lean": 6.0, **ARMS, "hand_r": (-34.0, -12.0, 116.0),
         "hand_l": (12.0, 40.0, 138.0), "blade": (0.1, 1.0, 0.1), "foot_l": (0.0, 0.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.15, "foot_l": (3.0, 18.0, 6.0)},
        {"at": 0.2, "pelvis": (0.0, 18.0, -16.0), "hips_turn": 18.0, "chest_turn": 42.0, "lean": 14.0, **ARMS, "hand_r": (2.0, 92.0, 128.0),
         "hand_l": (34.0, 14.0, 126.0), "blade": (0.0, 1.0, 0.0), "foot_l": (5.0, 32.0, 0.0), "foot_r": (-4.0, -4.0, 0.0)},
        {"at": 0.29, "pelvis": (0.0, 18.0, -16.0), "hips_turn": 18.0, "chest_turn": 40.0, "lean": 14.0, **ARMS, "hand_r": (2.0, 88.0, 127.0),
         "hand_l": (34.0, 14.0, 126.0), "blade": (0.0, 1.0, 0.0), "foot_l": (5.0, 32.0, 0.0), "foot_r": (-4.0, -4.0, 0.0)},
        {"at": 0.5, "foot_l": (3.0, 18.0, 6.0)},
        {"at": 0.7, **NOTHING, **BARE},
    ]},
    # Basic attack, two: a short hook with the other hand, from the left at the height of the jaw.
    "PM_Own_Fist_Hook": {"seconds": 0.7, "strike": 0.22, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.11, "pelvis": (4.0, -3.0, -12.0), "hips_turn": 20.0, "chest_turn": 46.0, "lean": 8.0, **ARMS, "hand_l": (52.0, 4.0, 118.0),
         "hand_r": (-14.0, 38.0, 134.0), "blade": (0.2, 0.7, 0.7), "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.17, "foot_l": (0.0, 6.0, 5.0)},
        {"at": 0.22, "through": True, "pelvis": (0.0, 9.0, -11.0), "hips_turn": -10.0, "chest_turn": -14.0, "lean": 10.0, **ARMS, "hand_l": (16.0, 66.0, 138.0),
         "hand_r": (-28.0, 12.0, 126.0), "blade": (0.1, 0.8, 0.6), "foot_l": (0.0, 14.0, 0.0)},
        {"at": 0.32, "pelvis": (-3.0, 9.0, -11.0), "hips_turn": -22.0, "chest_turn": -46.0, "lean": 8.0, **ARMS, "hand_l": (-32.0, 48.0, 140.0),
         "hand_r": (-32.0, 2.0, 122.0), "blade": (0.1, 0.8, 0.6), "foot_l": (0.0, 14.0, 0.0)},
        {"at": 0.5, "foot_l": (0.0, 7.0, 5.0)},
        {"at": 0.7, **NOTHING, **BARE},
    ]},
    # Appetite: both hands are brought together before the chest and opened outward, palms ahead. Nothing below the hips.
    "PM_Own_Fist_Spread": {"seconds": 0.9, "strike": None, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.2, "lean": 14.0, **ARMS, "hand_r": (-8.0, 32.0, 118.0), "hand_l": (8.0, 32.0, 118.0), "blade": (0.6, 0.6, 0.4)},
        {"at": 0.4, "lean": -8.0, **ARMS, "hand_r": (-58.0, 28.0, 136.0), "hand_l": (58.0, 28.0, 136.0), "blade": (-0.5, 0.5, 0.9)},
        {"at": 0.62, "lean": -10.0, **ARMS, "hand_r": (-61.0, 26.0, 138.0), "hand_l": (61.0, 26.0, 138.0), "blade": (-0.5, 0.5, 0.9)},
        {"at": 0.9, **NOTHING, **BARE},
    ]},
    # Beckon: an open hand far out, held there while the arm of the Void has hold, then the elbow torn back behind the ribs.
    "PM_Own_Fist_Pull": {"seconds": 1.1, "strike": 0.34, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.2, "pelvis": (0.0, 14.0, -12.0), "hips_turn": 18.0, "chest_turn": 40.0, "lean": 16.0, **ARMS, "hand_r": (0.0, 82.0, 136.0),
         "hand_l": (36.0, -8.0, 108.0), "blade": (0.0, 1.0, 0.1), "foot_l": (4.0, 26.0, 0.0)},
        {"at": 0.34, "pelvis": (0.0, 16.0, -14.0), "hips_turn": 20.0, "chest_turn": 44.0, "lean": 18.0, **ARMS, "hand_r": (2.0, 86.0, 134.0),
         "hand_l": (36.0, -10.0, 108.0), "blade": (0.0, 1.0, 0.1), "foot_l": (4.0, 26.0, 0.0)},
        {"at": 0.5, "pelvis": (-4.0, -14.0, -22.0), "hips_turn": -30.0, "chest_turn": -64.0, "lean": -8.0, **ARMS, "hand_r": (-34.0, -16.0, 108.0),
         "hand_l": (14.0, 44.0, 126.0), "blade": (0.1, 1.0, 0.0), "foot_l": (4.0, 26.0, 0.0)},
        {"at": 0.68, "pelvis": (-4.0, -15.0, -23.0), "hips_turn": -31.0, "chest_turn": -66.0, "lean": -9.0, **ARMS, "hand_r": (-34.0, -18.0, 107.0),
         "hand_l": (14.0, 44.0, 126.0), "blade": (0.1, 1.0, 0.0), "foot_l": (4.0, 26.0, 0.0)},
        {"at": 1.1, **NOTHING, **BARE},
    ]},
    # Swallow: the right hand high and out, the left low and out, pulled apart like jaws, and clapped shut in front with a step into it. ASLANT, not one
    # above the other: the game looks down from above and would not show that.
    "PM_Own_Fist_Jaws": {"seconds": 1.2, "strike": 0.5, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.14, "pelvis": (0.0, -4.0, -8.0), "lean": 12.0, **ARMS, "hand_r": (-6.0, 34.0, 122.0), "hand_l": (6.0, 34.0, 112.0), "blade": (0.0, 1.0, 0.2)},
        {"at": 0.34, "pelvis": (0.0, -10.0, -14.0), "hips_turn": -8.0, "chest_turn": -16.0, "lean": -14.0, **ARMS, "hand_r": (-50.0, 22.0, 178.0),
         "hand_l": (50.0, 34.0, 88.0), "blade": (0.0, 0.5, 0.9), "foot_l": (4.0, 0.0, 0.0)},
        {"at": 0.4, "pelvis": (0.0, -10.0, -14.0), "hips_turn": -8.0, "chest_turn": -16.0, "lean": -15.0, **ARMS, "hand_r": (-52.0, 20.0, 179.0),
         "hand_l": (52.0, 33.0, 87.0), "blade": (0.0, 0.5, 0.9), "foot_l": (4.0, 14.0, 7.0)},
        {"at": 0.5, "pelvis": (0.0, 18.0, -24.0), "hips_turn": 4.0, "chest_turn": 6.0, "lean": 28.0, **ARMS, "hand_r": (-4.0, 96.0, 112.0),
         "hand_l": (4.0, 96.0, 99.0), "blade": (0.0, 1.0, -0.1), "foot_l": (6.0, 38.0, 0.0)},
        {"at": 0.76, "pelvis": (0.0, 19.0, -26.0), "hips_turn": 4.0, "chest_turn": 6.0, "lean": 31.0, **ARMS, "hand_r": (-4.0, 93.0, 107.0),
         "hand_l": (4.0, 93.0, 95.0), "blade": (0.0, 1.0, -0.1), "foot_l": (6.0, 38.0, 0.0)},
        {"at": 0.96, "foot_l": (5.0, 20.0, 7.0)},
        {"at": 1.2, **NOTHING, **BARE},
    ]},
    # Pounce through the air: gathered up, then both hands ahead and the legs trailing. A leap takes 0.3 seconds.
    "PM_Own_Fist_Leap": {"seconds": 0.3, "strike": None, "both_feet": True, "goes_on": True, "lands_with": "PM_Own_Fist_Land", "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.08, "pelvis": (0.0, 0.0, -14.0), "lean": 36.0, **ARMS, "hand_r": (-22.0, 34.0, 112.0), "hand_l": (22.0, 34.0, 112.0),
         "blade": (0.0, 1.0, 0.2), "foot_l": (0.0, 6.0, 14.0), "foot_r": (0.0, -10.0, 12.0)},
        {"at": 0.2, "pelvis": (0.0, 0.0, -10.0), "lean": 62.0, **ARMS, "hand_r": (-18.0, 92.0, 112.0), "hand_l": (18.0, 94.0, 112.0),
         "blade": (0.0, 1.0, 0.1), "foot_l": (2.0, -24.0, 36.0), "foot_r": (-2.0, -34.0, 40.0)},
        {"at": 0.3, **ALL_FOURS},
    ]},
    # And its landing, on all fours, sinking in once before standing up. The clip is played from its strike.
    "PM_Own_Fist_Land": {"seconds": 0.9, "strike": 0.1, "both_feet": True, "comes_from_another": True, "keys": [
        {"at": 0.0, **NOTHING, "pelvis": (0.0, 0.0, -10.0), "lean": 62.0, **ARMS, "hand_r": (-18.0, 92.0, 112.0), "hand_l": (18.0, 94.0, 112.0),
         "blade": (0.0, 1.0, 0.1)},
        {"at": 0.1, **ALL_FOURS},
        {"at": 0.2, **ALL_FOURS, "pelvis": (0.0, -10.0, -57.0), "lean": 90.0},
        {"at": 0.4, **ALL_FOURS, "pelvis": (0.0, -9.0, -53.0), "lean": 87.0},
        {"at": 0.9, **NOTHING, **BARE},
    ]},
    # Rip Away: the fingers hooked into the enemy close by, and torn out sideways with the whole back.
    "PM_Own_Fist_Tear": {"seconds": 1.0, "strike": 0.32, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.12, "pelvis": (0.0, -3.0, -8.0), "hips_turn": -14.0, "chest_turn": -34.0, "lean": 2.0, **ARMS, "hand_r": (-34.0, 2.0, 132.0),
         "hand_l": (20.0, 40.0, 126.0), "blade": (0.2, 1.0, -0.2), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.18, "foot_r": (0.0, 10.0, 6.0)},
        {"at": 0.24, "pelvis": (0.0, 16.0, -18.0), "hips_turn": 18.0, "chest_turn": 38.0, "lean": 24.0, **ARMS, "hand_r": (6.0, 72.0, 112.0),
         "hand_l": (24.0, 48.0, 124.0), "blade": (0.4, 0.9, -0.2), "foot_r": (-2.0, 26.0, 0.0)},
        {"at": 0.32, "pelvis": (0.0, 15.0, -20.0), "hips_turn": 14.0, "chest_turn": 30.0, "lean": 24.0, **ARMS, "hand_r": (2.0, 70.0, 111.0),
         "hand_l": (26.0, 48.0, 124.0), "blade": (0.4, 0.9, -0.1), "foot_r": (-2.0, 26.0, 0.0)},
        {"at": 0.46, "pelvis": (-4.0, 6.0, -16.0), "hips_turn": -26.0, "chest_turn": -62.0, "lean": 2.0, **ARMS, "hand_r": (-66.0, 12.0, 142.0),
         "hand_l": (16.0, 50.0, 122.0), "blade": (-0.6, 0.5, 0.6), "foot_r": (-2.0, 26.0, 0.0)},
        {"at": 0.62, "pelvis": (-4.0, 5.0, -16.0), "hips_turn": -27.0, "chest_turn": -65.0, "lean": 0.0, **ARMS, "hand_r": (-67.0, 8.0, 144.0),
         "hand_l": (16.0, 48.0, 121.0), "blade": (-0.6, 0.5, 0.6), "foot_r": (-2.0, 26.0, 0.0)},
        {"at": 0.8, "foot_r": (0.0, 12.0, 6.0)},
        {"at": 1.0, **NOTHING, **BARE},
    ]},
    # A strike widened to half a circle: the forearm swept across at the height of the chest, from far right to far left.
    "PM_Own_Fist_Sweep": {"seconds": 0.8, "strike": 0.3, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.15, "pelvis": (-3.0, -4.0, -12.0), "hips_turn": -28.0, "chest_turn": -66.0, "lean": 6.0, **ARMS, "hand_r": (-62.0, -4.0, 126.0),
         "hand_l": (6.0, 40.0, 126.0), "blade": (-0.8, 0.4, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.22, "foot_r": (0.0, 10.0, 6.0)},
        {"at": 0.3, "through": True, "pelvis": (0.0, 10.0, -16.0), "hips_turn": 4.0, "chest_turn": 12.0, "lean": 14.0, **ARMS, "hand_r": (-4.0, 74.0, 122.0),
         "hand_l": (36.0, 6.0, 116.0), "blade": (0.0, 1.0, 0.0), "foot_r": (0.0, 22.0, 0.0)},
        {"at": 0.44, "pelvis": (3.0, 10.0, -14.0), "hips_turn": 28.0, "chest_turn": 64.0, "lean": 10.0, **ARMS, "hand_r": (50.0, 44.0, 126.0),
         "hand_l": (44.0, -22.0, 112.0), "blade": (0.8, 0.5, 0.0), "foot_r": (0.0, 22.0, 0.0)},
        {"at": 0.62, "foot_r": (0.0, 10.0, 6.0)},
        {"at": 0.8, **NOTHING, **BARE},
    ]},
    # And to a whole one: once round on the spot, low, both arms out.
    "PM_Own_Fist_Round": {"seconds": 0.9, "strike": 0.3, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.12, "pelvis": (-3.0, -4.0, -16.0), "hips_turn": -26.0, "chest_turn": -58.0, "lean": 10.0, **ARMS, "hand_r": (-54.0, 0.0, 118.0),
         "hand_l": (8.0, 40.0, 120.0), "blade": (-0.8, 0.5, 0.0), "spins": 0.0},
        {"at": 0.2, "foot_l": (4.0, 8.0, 9.0), "foot_r": (-4.0, -8.0, 1.0)},
        {"at": 0.3, "pelvis": (0.0, 0.0, -20.0), "hips_turn": 8.0, "chest_turn": 16.0, "lean": 12.0, **ARMS, "hand_r": (-22.0, 68.0, 116.0),
         "hand_l": (62.0, -4.0, 116.0), "blade": (-0.2, 1.0, 0.0), "foot_l": (4.0, 8.0, 1.0), "foot_r": (-4.0, -8.0, 9.0)},
        {"at": 0.42, "foot_l": (4.0, 8.0, 9.0), "foot_r": (-4.0, -8.0, 1.0)},
        {"at": 0.5, "pelvis": (0.0, 0.0, -18.0), "hips_turn": 14.0, "chest_turn": 34.0, "lean": 8.0, **ARMS, "hand_r": (-6.0, 68.0, 118.0),
         "hand_l": (58.0, -10.0, 116.0), "blade": (0.0, 1.0, 0.0), "foot_l": (4.0, 8.0, 0.0), "foot_r": (-4.0, -8.0, 0.0), "spins": 360.0},
        {"at": 0.9, **NOTHING, **BARE, "spins": 360.0},
    ]},

    # ------------------------------------------------------------------ THE WHIP: THE LASH IS AN ARM
    # Basic attack, one: cracked over the head. THE HAND STOPS SHORT at the height of the shoulder, because that is what makes a lash crack.
    "PM_Own_Whip_Over": {"seconds": 0.8, "strike": 0.3, "keys": [
        {"at": 0.0, **NOTHING, **WHIP},
        {"at": 0.15, "pelvis": (-3.0, -8.0, -4.0), "hips_turn": -20.0, "chest_turn": -46.0, "lean": -12.0, **ARMS, "hand_r": (-32.0, -20.0, 184.0),
         "hand_l": (20.0, 42.0, 124.0), "blade": (-0.1, -0.7, 0.6), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.22, "foot_r": (0.0, 12.0, 6.0)},
        {"at": 0.3, "pelvis": (0.0, 14.0, -12.0), "hips_turn": 14.0, "chest_turn": 30.0, "lean": 18.0, **ARMS, "hand_r": (-10.0, 78.0, 138.0),
         "hand_l": (42.0, -6.0, 110.0), "blade": (0.0, 1.0, -0.1), "foot_r": (0.0, 28.0, 0.0)},
        {"at": 0.38, "pelvis": (0.0, 11.0, -11.0), "hips_turn": 12.0, "chest_turn": 26.0, "lean": 14.0, **ARMS, "hand_r": (-12.0, 68.0, 142.0),
         "hand_l": (42.0, -6.0, 110.0), "blade": (0.0, 1.0, 0.2), "foot_r": (0.0, 28.0, 0.0)},
        {"at": 0.58, "foot_r": (0.0, 12.0, 6.0)},
        {"at": 0.8, **NOTHING, **WHIP},
    ]},
    # Basic attack, two: from the right, low, at the height of the knees, with bent legs.
    "PM_Own_Whip_Side": {"seconds": 0.8, "strike": 0.3, "keys": [
        {"at": 0.0, **NOTHING, **WHIP},
        {"at": 0.15, "pelvis": (-4.0, -4.0, -20.0), "hips_turn": -30.0, "chest_turn": -68.0, "lean": 16.0, **ARMS, "hand_r": (-68.0, -10.0, 96.0),
         "hand_l": (8.0, 40.0, 112.0), "blade": (-0.9, -0.3, -0.1), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.22, "foot_r": (-2.0, 8.0, 6.0)},
        {"at": 0.3, "through": True, "pelvis": (0.0, 8.0, -28.0), "hips_turn": 6.0, "chest_turn": 14.0, "lean": 30.0, **ARMS, "hand_r": (-6.0, 72.0, 76.0),
         "hand_l": (42.0, 0.0, 94.0), "blade": (0.0, 1.0, -0.2), "foot_r": (-4.0, 18.0, 0.0)},
        {"at": 0.42, "pelvis": (4.0, 8.0, -24.0), "hips_turn": 28.0, "chest_turn": 62.0, "lean": 22.0, **ARMS, "hand_r": (48.0, 44.0, 90.0),
         "hand_l": (44.0, -24.0, 98.0), "blade": (0.9, 0.3, 0.0), "foot_r": (-4.0, 18.0, 0.0)},
        {"at": 0.6, "foot_r": (-2.0, 8.0, 6.0)},
        {"at": 0.8, **NOTHING, **WHIP},
    ]},
    # Grasping Dark: the lash is let down until the hand points at the floor, then the empty hand lifts slowly, and the arms come up with it.
    "PM_Own_Whip_Sink": {"seconds": 1.2, "strike": None, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **WHIP},
        {"at": 0.26, "pelvis": (0.0, 2.0, -20.0), "hips_turn": 6.0, "chest_turn": 18.0, "lean": 28.0, **ARMS, "hand_r": (-22.0, 46.0, 70.0),
         "hand_l": (32.0, 30.0, 76.0), "blade": (0.0, 0.3, -1.0), "foot_l": (6.0, 10.0, 0.0), "foot_r": (-4.0, -6.0, 0.0)},
        {"at": 0.4, "pelvis": (0.0, 2.0, -21.0), "hips_turn": 6.0, "chest_turn": 18.0, "lean": 29.0, **ARMS, "hand_r": (-22.0, 46.0, 68.0),
         "hand_l": (32.0, 32.0, 74.0), "blade": (0.0, 0.3, -1.0), "foot_l": (6.0, 10.0, 0.0), "foot_r": (-4.0, -6.0, 0.0)},
        {"at": 0.78, "pelvis": (0.0, 0.0, -8.0), "hips_turn": -6.0, "chest_turn": -20.0, "lean": -8.0, **ARMS, "hand_r": (-34.0, 30.0, 84.0),
         "hand_l": (30.0, 46.0, 172.0), "blade": (0.0, 0.4, -1.0), "foot_l": (6.0, 10.0, 0.0), "foot_r": (-4.0, -6.0, 0.0)},
        {"at": 0.92, "pelvis": (0.0, 0.0, -8.0), "hips_turn": -6.0, "chest_turn": -20.0, "lean": -9.0, **ARMS, "hand_r": (-34.0, 30.0, 84.0),
         "hand_l": (30.0, 45.0, 174.0), "blade": (0.0, 0.4, -1.0), "foot_l": (6.0, 10.0, 0.0), "foot_r": (-4.0, -6.0, 0.0)},
        {"at": 1.2, **NOTHING, **WHIP},
    ]},
    # Crack Together: a wide swing from the right at the height of the shoulder, and as it lands one short jerk of the handle back to the right.
    "PM_Own_Whip_Jerk": {"seconds": 1.1, "strike": 0.42, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **WHIP},
        {"at": 0.24, "pelvis": (-6.0, -8.0, -10.0), "hips_turn": -34.0, "chest_turn": -78.0, "lean": 0.0, **ARMS, "hand_r": (-68.0, -26.0, 146.0),
         "hand_l": (-4.0, 44.0, 126.0), "blade": (-0.7, -0.7, 0.2), "foot_l": (4.0, 0.0, 0.0)},
        {"at": 0.34, "foot_l": (5.0, 14.0, 7.0)},
        {"at": 0.42, "through": True, "pelvis": (0.0, 12.0, -18.0), "hips_turn": 8.0, "chest_turn": 18.0, "lean": 14.0, **ARMS, "hand_r": (-2.0, 78.0, 138.0),
         "hand_l": (42.0, 2.0, 116.0), "blade": (0.0, 1.0, 0.0), "foot_l": (6.0, 26.0, 0.0)},
        {"at": 0.5, "pelvis": (2.0, 12.0, -18.0), "hips_turn": 18.0, "chest_turn": 40.0, "lean": 14.0, **ARMS, "hand_r": (26.0, 68.0, 136.0),
         "hand_l": (44.0, -10.0, 112.0), "blade": (0.4, 0.9, 0.0), "foot_l": (6.0, 26.0, 0.0)},
        {"at": 0.62, "pelvis": (-6.0, 2.0, -20.0), "hips_turn": -22.0, "chest_turn": -50.0, "lean": 0.0, **ARMS, "hand_r": (-58.0, 24.0, 122.0),
         "hand_l": (20.0, 42.0, 120.0), "blade": (-0.4, 0.9, 0.1), "foot_l": (6.0, 26.0, 0.0)},
        {"at": 0.76, "pelvis": (-6.0, 1.0, -20.0), "hips_turn": -23.0, "chest_turn": -52.0, "lean": -1.0, **ARMS, "hand_r": (-59.0, 22.0, 121.0),
         "hand_l": (20.0, 42.0, 120.0), "blade": (-0.4, 0.9, 0.1), "foot_l": (6.0, 26.0, 0.0)},
        {"at": 1.1, **NOTHING, **WHIP},
    ]},
    # Many Arms begins: both hands thrown up, and the first lash beaten down with both.
    "PM_Own_Whip_Rise": {"seconds": 0.8, "strike": 0.3, "both_feet": True, "goes_on": True, "keys": [
        {"at": 0.0, **NOTHING, **WHIP},
        {"at": 0.18, **LED, "hand_r": (-36.0, 16.0, 186.0), "hand_l": (36.0, 16.0, 186.0), "lean": -12.0},
        {"at": 0.3, **LED, "pelvis": (0.0, 4.0, -22.0), "lean": 22.0, "hand_r": (-34.0, 62.0, 112.0), "hand_l": (34.0, 62.0, 112.0),
         "blade": (-0.1, 1.0, -0.2)},
        {"at": 0.42, **LED, "pelvis": (0.0, 4.0, -22.0), "lean": 22.0, "hand_r": (-34.0, 60.0, 108.0), "hand_l": (34.0, 60.0, 108.0),
         "blade": (-0.1, 1.0, -0.2)},
        {"at": 0.8, **LED},
    ]},
    # And each lash after it: one hand beats down while the other is swept up and out, in turn. The blow falls at the clip's 0.1.
    "PM_Own_Whip_Beat_Right": {"seconds": 0.6, "strike": 0.1, "both_feet": True, "comes_from_another": True, "goes_on": True, "keys": [
        {"at": 0.0, **NOTHING, **LED},
        {"at": 0.1, **LED, "pelvis": (0.0, 4.0, -18.0), "hips_turn": 10.0, "chest_turn": 30.0, "lean": 16.0, "hand_r": (-14.0, 70.0, 116.0),
         "hand_l": (54.0, -4.0, 178.0), "blade": (0.0, 1.0, -0.2)},
        {"at": 0.22, **LED, "pelvis": (0.0, 4.0, -19.0), "hips_turn": 12.0, "chest_turn": 34.0, "lean": 17.0, "hand_r": (-6.0, 66.0, 106.0),
         "hand_l": (55.0, -8.0, 176.0), "blade": (0.2, 0.9, -0.4)},
        {"at": 0.6, **LED},
    ]},
    "PM_Own_Whip_Beat_Left": {"seconds": 0.6, "strike": 0.1, "both_feet": True, "comes_from_another": True, "goes_on": True, "keys": [
        {"at": 0.0, **NOTHING, **LED},
        {"at": 0.1, **LED, "pelvis": (0.0, 4.0, -18.0), "hips_turn": -10.0, "chest_turn": -30.0, "lean": 16.0, "hand_l": (14.0, 70.0, 116.0),
         "hand_r": (-54.0, -4.0, 178.0), "blade": (-0.5, 0.0, 0.9)},
        {"at": 0.22, **LED, "pelvis": (0.0, 4.0, -19.0), "hips_turn": -12.0, "chest_turn": -34.0, "lean": 17.0, "hand_l": (6.0, 66.0, 106.0),
         "hand_r": (-55.0, -8.0, 176.0), "blade": (-0.5, 0.0, 0.9)},
        {"at": 0.6, **LED},
    ]},
    # Dragged Under arrives: set down with the arms still up, sinking into a crouch, one hand on the floor. The clip is played from its strike.
    "PM_Own_Whip_Arrive": {"seconds": 0.9, "strike": 0.1, "both_feet": True, "comes_from_another": True, "keys": [
        {"at": 0.0, **NOTHING, "pelvis": (0.0, 0.0, -6.0), "lean": -6.0, **ARMS, "hand_r": (-26.0, 10.0, 196.0), "hand_l": (26.0, 10.0, 196.0),
         "blade": (0.0, 0.1, 1.0), "foot_l": (4.0, 4.0, 0.0), "foot_r": (-4.0, -4.0, 0.0)},
        {"at": 0.1, "pelvis": (0.0, 0.0, -14.0), "lean": 4.0, **ARMS, "hand_r": (-30.0, 18.0, 184.0), "hand_l": (28.0, 22.0, 178.0), "blade": (0.0, 0.2, 1.0)},
        {"at": 0.3, "pelvis": (0.0, -8.0, -50.0), "hips_turn": -8.0, "chest_turn": -18.0, "lean": 44.0, **ARMS, "hand_r": (-52.0, 6.0, 92.0),
         "hand_l": (16.0, 54.0, 14.0), "blade": (-0.6, 0.4, 0.4), "foot_l": (6.0, 14.0, 0.0), "foot_r": (-6.0, -18.0, 0.0)},
        {"at": 0.5, "pelvis": (0.0, -8.0, -51.0), "hips_turn": -8.0, "chest_turn": -18.0, "lean": 45.0, **ARMS, "hand_r": (-52.0, 5.0, 91.0),
         "hand_l": (16.0, 54.0, 13.0), "blade": (-0.6, 0.4, 0.4), "foot_l": (6.0, 14.0, 0.0), "foot_r": (-6.0, -18.0, 0.0)},
        {"at": 0.9, **NOTHING, **WHIP},
    ]},
    # Snatch: the lash driven into the floor ahead with a long step, and the fist closed over it as the arms close far away.
    "PM_Own_Whip_Strike": {"seconds": 1.0, "strike": 0.34, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **WHIP},
        {"at": 0.17, "pelvis": (-2.0, -8.0, -4.0), "hips_turn": -16.0, "chest_turn": -38.0, "lean": -14.0, **ARMS, "hand_r": (-28.0, -8.0, 190.0),
         "hand_l": (16.0, 44.0, 132.0), "blade": (0.0, -0.6, 0.8), "foot_l": (4.0, 0.0, 0.0)},
        {"at": 0.26, "foot_l": (5.0, 22.0, 8.0)},
        {"at": 0.34, "pelvis": (0.0, 14.0, -34.0), "hips_turn": 14.0, "chest_turn": 30.0, "lean": 46.0, **ARMS, "hand_r": (-6.0, 76.0, 46.0),
         "hand_l": (46.0, -8.0, 88.0), "blade": (0.0, 0.7, -0.7), "foot_l": (6.0, 40.0, 0.0), "foot_r": (-4.0, -14.0, 0.0)},
        {"at": 0.56, "pelvis": (0.0, 14.0, -37.0), "hips_turn": 14.0, "chest_turn": 32.0, "lean": 49.0, **ARMS, "hand_r": (-6.0, 74.0, 40.0),
         "hand_l": (46.0, -8.0, 86.0), "blade": (0.0, 0.7, -0.7), "foot_l": (6.0, 40.0, 0.0), "foot_r": (-4.0, -14.0, 0.0)},
        {"at": 0.78, "foot_l": (5.0, 20.0, 7.0)},
        {"at": 1.0, **NOTHING, **WHIP},
    ]},
    # A strike widened to a whole circle: once round on the spot, the lash out level. Half a circle is `PM_Own_Whip_Side`.
    "PM_Own_Whip_Round": {"seconds": 1.0, "strike": 0.36, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **WHIP},
        {"at": 0.16, "pelvis": (-3.0, -4.0, -14.0), "hips_turn": -26.0, "chest_turn": -60.0, "lean": 8.0, **ARMS, "hand_r": (-64.0, -6.0, 128.0),
         "hand_l": (6.0, 40.0, 118.0), "blade": (-0.9, -0.2, 0.0), "spins": 0.0},
        {"at": 0.26, "foot_l": (4.0, 8.0, 9.0), "foot_r": (-4.0, -8.0, 1.0)},
        {"at": 0.36, "pelvis": (0.0, 0.0, -18.0), "hips_turn": 6.0, "chest_turn": 14.0, "lean": 10.0, **ARMS, "hand_r": (-20.0, 72.0, 124.0),
         "hand_l": (56.0, -6.0, 112.0), "blade": (-0.2, 1.0, 0.0), "foot_l": (4.0, 8.0, 1.0), "foot_r": (-4.0, -8.0, 9.0)},
        {"at": 0.48, "foot_l": (4.0, 8.0, 9.0), "foot_r": (-4.0, -8.0, 1.0)},
        {"at": 0.58, "pelvis": (0.0, 0.0, -16.0), "hips_turn": 14.0, "chest_turn": 34.0, "lean": 8.0, **ARMS, "hand_r": (-4.0, 70.0, 126.0),
         "hand_l": (54.0, -12.0, 112.0), "blade": (0.0, 1.0, 0.0), "foot_l": (4.0, 8.0, 0.0), "foot_r": (-4.0, -8.0, 0.0), "spins": 360.0},
        {"at": 1.0, **NOTHING, **WHIP, "spins": 360.0},
    ]},
    # ------------------------------------------------------------------ WITH ANY WEAPON
    # Feeding Dark, and Death's aura too: the empty hand is held out, and pressed slowly down toward the floor. The legs and the hand with the weapon
    # do nothing, so that one keeps walking.
    "PM_Own_Hand_Down": {"seconds": 0.9, "strike": None, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.22, "chest_turn": -16.0, "lean": 4.0, "by_key_l": 1.0, "hand_l": (40.0, 40.0, 132.0)},
        {"at": 0.56, "chest_turn": -24.0, "lean": 20.0, "by_key_l": 1.0, "hand_l": (36.0, 44.0, 76.0)},
        {"at": 0.68, "chest_turn": -24.0, "lean": 21.0, "by_key_l": 1.0, "hand_l": (36.0, 44.0, 74.0)},
        {"at": 0.9, **NOTHING, **BARE},
    ]},
    # ------------------------------------------------------------------ THE STAFF: IT BENDS THE PLACE ITSELF
    # Gravity Well: the staff's head is set to the floor ahead and drawn round once, as in a thick soup; the hips go round against it.
    "PM_Own_Staff_Stir": {"seconds": 1.1, "strike": 0.42, "keys": [
        {"at": 0.0, **NOTHING, **STAFF},
        {"at": 0.2, "pelvis": (-3.0, 4.0, -22.0), "hips_turn": -8.0, "chest_turn": -14.0, "lean": 26.0, **ON_IT, "hand_r": (-30.0, 28.0, 112.0),
         "blade": (0.1, 0.75, -0.66), "shaft_at": 20.0, "foot_l": (6.0, 20.0, 0.0), "foot_r": (-6.0, -6.0, 0.0)},
        {"at": 0.31, "through": True, "pelvis": (4.0, 6.0, -26.0), "hips_turn": 2.0, "chest_turn": 4.0, "lean": 32.0, **ON_IT, "hand_r": (-14.0, 38.0, 106.0),
         "blade": (-0.22, 0.78, -0.6), "shaft_at": 20.0, "foot_l": (6.0, 20.0, 0.0), "foot_r": (-6.0, -6.0, 0.0)},
        {"at": 0.42, "through": True, "pelvis": (5.0, 2.0, -26.0), "hips_turn": 10.0, "chest_turn": 20.0, "lean": 30.0, **ON_IT, "hand_r": (6.0, 34.0, 106.0),
         "blade": (0.12, 0.72, -0.7), "shaft_at": 20.0, "foot_l": (6.0, 20.0, 0.0), "foot_r": (-6.0, -6.0, 0.0)},
        {"at": 0.56, "through": True, "pelvis": (0.0, 0.0, -24.0), "hips_turn": 2.0, "chest_turn": 6.0, "lean": 27.0, **ON_IT, "hand_r": (-10.0, 24.0, 110.0),
         "blade": (0.26, 0.6, -0.76), "shaft_at": 20.0, "foot_l": (6.0, 20.0, 0.0), "foot_r": (-6.0, -6.0, 0.0)},
        {"at": 0.7, "pelvis": (-2.0, 3.0, -20.0), "hips_turn": -6.0, "chest_turn": -10.0, "lean": 24.0, **ON_IT, "hand_r": (-26.0, 28.0, 114.0),
         "blade": (0.1, 0.75, -0.6), "shaft_at": 20.0, "foot_l": (6.0, 20.0, 0.0), "foot_r": (-6.0, -6.0, 0.0)},
        {"at": 0.9, "foot_l": (4.0, 10.0, 6.0), "foot_r": (-3.0, -3.0, 0.0)},
        {"at": 1.1, **NOTHING, **STAFF},
    ]},
    # Crush: the staff upright in one hand and the free hand held against it, far apart, are pressed together before the chest, slowly, against a weight. The
    # whole body sinks under it, and the ball far away is as large as what is left between the hands.
    "PM_Own_Staff_Press": {"seconds": 1.6, "strike": 0.8, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **STAFF},
        {"at": 0.24, **UPRIGHT, "pelvis": (0.0, -3.0, -6.0), "chest_turn": 0.0, "lean": -8.0, "hand_r": (-48.0, 40.0, 128.0), "hand_l": (48.0, 42.0, 134.0),
         "foot_l": (6.0, 12.0, 0.0), "foot_r": (-6.0, -6.0, 0.0)},
        {"at": 0.56, **UPRIGHT, "pelvis": (0.0, 1.0, -14.0), "chest_turn": 0.0, "lean": 6.0, "hand_r": (-30.0, 50.0, 122.0), "hand_l": (28.0, 52.0, 126.0),
         "foot_l": (6.0, 12.0, 0.0), "foot_r": (-6.0, -6.0, 0.0)},
        {"at": 0.8, **UPRIGHT, "pelvis": (0.0, 5.0, -28.0), "chest_turn": 0.0, "lean": 24.0, "hand_r": (-8.0, 52.0, 104.0), "hand_l": (6.0, 54.0, 106.0),
         "foot_l": (6.0, 12.0, 0.0), "foot_r": (-6.0, -6.0, 0.0)},
        {"at": 1.12, **UPRIGHT, "pelvis": (0.0, 5.0, -30.0), "chest_turn": 0.0, "lean": 26.0, "hand_r": (-8.0, 51.0, 100.0), "hand_l": (6.0, 53.0, 102.0),
         "foot_l": (6.0, 12.0, 0.0), "foot_r": (-6.0, -6.0, 0.0)},
        {"at": 1.36, "foot_l": (4.0, 6.0, 6.0), "foot_r": (-3.0, -3.0, 0.0)},
        {"at": 1.6, **NOTHING, **STAFF},
    ]},
    # No Way Out: both arms spread as wide as they go, the chest open, as the walls rise; then clapped together ahead with a step, and held.
    "PM_Own_Staff_Clap": {"seconds": 1.4, "strike": 0.6, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **STAFF},
        {"at": 0.22, **UPRIGHT, "pelvis": (0.0, -4.0, -8.0), "chest_turn": 0.0, "lean": -6.0, "hand_r": (-62.0, 26.0, 116.0), "hand_l": (62.0, 26.0, 116.0),
         "foot_l": (4.0, 0.0, 0.0), "foot_r": (-8.0, -6.0, 0.0)},
        {"at": 0.46, **UPRIGHT, "pelvis": (0.0, -6.0, -4.0), "chest_turn": 0.0, "lean": -20.0, "hand_r": (-70.0, 10.0, 158.0), "hand_l": (70.0, 10.0, 160.0),
         "foot_l": (4.0, 2.0, 0.0), "foot_r": (-8.0, -6.0, 0.0)},
        {"at": 0.54, "foot_l": (5.0, 16.0, 8.0)},
        {"at": 0.6, **UPRIGHT, "pelvis": (0.0, 12.0, -20.0), "chest_turn": 0.0, "lean": 20.0, "hand_r": (-8.0, 68.0, 128.0), "hand_l": (6.0, 70.0, 130.0),
         "foot_l": (6.0, 30.0, 0.0), "foot_r": (-8.0, -10.0, 0.0)},
        {"at": 0.98, **UPRIGHT, "pelvis": (0.0, 12.0, -24.0), "chest_turn": 0.0, "lean": 25.0, "hand_r": (-8.0, 65.0, 116.0), "hand_l": (6.0, 67.0, 118.0),
         "foot_l": (6.0, 30.0, 0.0), "foot_r": (-8.0, -10.0, 0.0)},
        {"at": 1.18, "foot_l": (4.0, 14.0, 7.0), "foot_r": (-4.0, -5.0, 0.0)},
        {"at": 1.4, **NOTHING, **STAFF},
    ]},
    # Fold Space: across already, the long step is still being made. The front foot comes down far ahead, the staff is held level across the body with both
    # hands, and the back foot is drawn up after it.
    "PM_Own_Staff_Step": {"seconds": 0.8, "strike": 0.1, "both_feet": True, "upright": True, "comes_from_another": True, "keys": [
        {"at": 0.0, **NOTHING, "pelvis": (0.0, 2.0, -10.0), "chest_turn": 6.0, "lean": 4.0, **ON_IT, "hand_r": (-34.0, 34.0, 116.0), "blade": (1.0, 0.12, 0.02),
         "shaft_at": 50.0, "foot_l": (4.0, 40.0, 9.0), "foot_r": (-4.0, -26.0, 0.0)},
        {"at": 0.1, "pelvis": (0.0, 12.0, -24.0), "chest_turn": 4.0, "lean": 10.0, **ON_IT, "hand_r": (-34.0, 44.0, 112.0), "blade": (1.0, 0.1, 0.0),
         "shaft_at": 50.0, "foot_l": (5.0, 46.0, 0.0), "foot_r": (-4.0, -32.0, 4.0)},
        {"at": 0.32, "pelvis": (0.0, 14.0, -26.0), "chest_turn": 4.0, "lean": 11.0, **ON_IT, "hand_r": (-34.0, 44.0, 110.0), "blade": (1.0, 0.1, 0.0),
         "shaft_at": 50.0, "foot_l": (5.0, 46.0, 0.0), "foot_r": (-4.0, -32.0, 4.0)},
        {"at": 0.56, "foot_l": (4.0, 20.0, 0.0), "foot_r": (-3.0, -8.0, 8.0)},
        {"at": 0.8, **NOTHING, **STAFF},
    ]},
    # Shard Rain: the staff is set upright, and the free hand sends the first piece off. IT STAYS UPRIGHT from throw to throw, so the two that follow begin and
    # end in this pose. From the hips up only, because the user walks on.
    "PM_Own_Staff_Rain": {"seconds": 0.8, "strike": 0.2, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **STAFF},
        {"at": 0.11, **FETCHES},
        {"at": 0.2, **UPRIGHT, "pelvis": (0.0, 3.0, -6.0), "chest_turn": -24.0, "lean": 7.0, "hand_l": (12.0, 70.0, 142.0)},
        {"at": 0.36, **UPRIGHT, "pelvis": (0.0, 3.0, -6.0), "chest_turn": -26.0, "lean": 8.0, "hand_l": (8.0, 72.0, 134.0)},
        {"at": 0.8, **NOTHING, **STAFF},
    ]},
    # And for each that follows: flung over the shoulder, straight ahead, and then swept out from the hip with the back of the hand.
    "PM_Own_Staff_Send_Over": {"seconds": 0.5, "strike": 0.1, "upright": True, "comes_from_another": True, "goes_on": True, "keys": [
        {"at": 0.0, **NOTHING, **FETCHES},
        {"at": 0.1, "through": True, **UPRIGHT, "pelvis": (0.0, 2.0, -5.0), "chest_turn": -20.0, "lean": 6.0, "hand_l": (14.0, 68.0, 150.0)},
        {"at": 0.2, **UPRIGHT, "pelvis": (0.0, 2.0, -6.0), "chest_turn": -28.0, "lean": 9.0, "hand_l": (4.0, 66.0, 118.0)},
        {"at": 0.5, **NOTHING, **FETCHES},
    ]},
    "PM_Own_Staff_Send_Out": {"seconds": 0.5, "strike": 0.1, "upright": True, "comes_from_another": True, "goes_on": True, "keys": [
        {"at": 0.0, **NOTHING, **UPRIGHT, "pelvis": (0.0, 0.0, -5.0), "chest_turn": -26.0, "lean": 6.0, "hand_l": (-4.0, 42.0, 116.0)},
        {"at": 0.1, "through": True, **UPRIGHT, "pelvis": (0.0, 2.0, -5.0), "chest_turn": -4.0, "lean": 4.0, "hand_l": (26.0, 66.0, 136.0)},
        {"at": 0.2, **UPRIGHT, "pelvis": (0.0, 1.0, -5.0), "chest_turn": 14.0, "lean": 0.0, "hand_l": (52.0, 46.0, 146.0)},
        {"at": 0.5, **NOTHING, **UPRIGHT, "pelvis": (0.0, 0.0, -5.0), "chest_turn": -26.0, "lean": 6.0, "hand_l": (-4.0, 42.0, 116.0)},
    ]},

    # ------------------------------------------------------------------ THE GREATSWORD: IT CUTS AND CRUSHES WHAT IS THERE
    # Swallowed Light: the blade is laid flat before the chest, the left hand under it, and lifted a little as its eyes open.
    "PM_Own_Greatsword_Flat": {"seconds": 1.3, "strike": None, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.13, "foot_l": (3.0, 7.0, 6.0)},
        {"at": 0.27, **SHOWN},
        {"at": 0.5, **SHOWN, "pelvis": (0.0, 1.0, -7.0), "chest_turn": -4.0, "lean": -6.0, "hand_r": (-30.0, 38.0, 138.0)},
        {"at": 0.9, **SHOWN, "pelvis": (0.0, 1.0, -8.0), "chest_turn": -2.0, "lean": -7.0, "hand_r": (-30.0, 38.0, 139.0)},
        {"at": 1.06, "foot_l": (3.0, 7.0, 6.0)},
        {"at": 1.3, **NOTHING, **CARRIED},
    ]},
    # Erasure: out of the right hip, level and low, half round and further; the hips go first and the knees stay bent. It ends far to the left.
    "PM_Own_Greatsword_Sweep": {"seconds": 1.2, "strike": 0.4, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.11, "foot_l": (3.0, 13.0, 7.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.22, "pelvis": (-5.0, -8.0, -20.0), "hips_turn": -28.0, "chest_turn": -70.0, "lean": 16.0, **HELD, "hand_r": (-48.0, -6.0, 96.0),
         "blade": (-0.5, -0.87, -0.02), "foot_l": (6.0, 26.0, 0.0)},
        {"at": 0.31, "pelvis": (-2.0, 3.0, -23.0), "hips_turn": -4.0, "chest_turn": -38.0, "lean": 20.0, **HELD, "hand_r": (-42.0, 30.0, 95.0),
         "blade": (-0.92, 0.38, -0.02)},
        {"at": 0.4, "through": True, "pelvis": (0.0, 12.0, -25.0), "hips_turn": 14.0, "chest_turn": 16.0, "lean": 22.0, **HELD, "hand_r": (-2.0, 60.0, 95.0),
         "blade": (0.05, 1.0, -0.03), "foot_l": (6.0, 26.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.52, "pelvis": (5.0, 14.0, -23.0), "hips_turn": 32.0, "chest_turn": 74.0, "lean": 18.0, **HELD, "hand_r": (44.0, 36.0, 97.0),
         "blade": (0.97, -0.12, 0.0), "foot_l": (6.0, 26.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.78, "pelvis": (5.0, 14.0, -22.0), "hips_turn": 33.0, "chest_turn": 78.0, "lean": 16.0, **HELD, "hand_r": (45.0, 32.0, 98.0),
         "blade": (0.95, -0.26, 0.02), "foot_l": (6.0, 26.0, 0.0)},
        {"at": 0.98, "foot_l": (3.0, 13.0, 7.0)},
        {"at": 1.2, **NOTHING, **CARRIED},
    ]},
    # Collapse: the sword goes up, point down, and into the floor; the body stays bent over it with its whole weight and turns the hilt as everybody is dragged in.
    "PM_Own_Greatsword_Drive": {"seconds": 2.0, "strike": 0.5, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.08, "foot_l": (6.0, 5.0, 7.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.16, "foot_l": (13.0, 10.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.23, "foot_r": (-6.0, -4.0, 7.0)},
        {"at": 0.3, "pelvis": (0.0, -4.0, 0.0), "chest_turn": -6.0, "lean": -14.0, **HELD, "hand_r": (-6.0, 32.0, 170.0), "blade": (0.0, 0.28, -1.0),
         "foot_l": (13.0, 10.0, 0.0), "foot_r": (-13.0, -8.0, 0.0)},
        {"at": 0.5, **LEANS},
        {"at": 0.86, **LEANS, "pelvis": (0.0, 8.0, -48.0), "chest_turn": 16.0, "lean": 52.0, "hand_r": (-6.0, 46.0, 78.0)},
        {"at": 1.34, **LEANS, "pelvis": (0.0, 7.0, -46.0), "chest_turn": 13.0, "lean": 49.0, "hand_r": (-6.0, 46.0, 80.0)},
        {"at": 1.56, "pelvis": (0.0, 2.0, -18.0), "chest_turn": 2.0, "lean": 12.0, **HELD, "hand_r": (-8.0, 42.0, 114.0), "blade": (0.0, 0.5, -0.85),
         "foot_l": (13.0, 10.0, 0.0), "foot_r": (-13.0, -8.0, 0.0)},
        {"at": 1.64, "foot_l": (6.0, 5.0, 7.0), "foot_r": (-13.0, -8.0, 0.0)},
        {"at": 1.74, "foot_l": (0.0, 0.0, 0.0), "foot_r": (-13.0, -8.0, 0.0)},
        {"at": 1.86, "foot_r": (-6.0, -4.0, 7.0)},
        {"at": 2.0, **NOTHING, **CARRIED},
    ]},
    # Fall Inward's way through the air: drawn together as small as a body goes, the knees at the chest, the sword along the side. It ends in the pose its landing strikes in.
    "PM_Own_Greatsword_Curl": {"seconds": 0.3, "strike": None, "goes_on": True, "lands_with": "PM_Own_Greatsword_Kneel", "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.1, "pelvis": (0.0, 0.0, -6.0), "chest_turn": -8.0, "lean": 44.0, **ARMS, "hand_r": (-34.0, 22.0, 92.0), "hand_l": (14.0, 40.0, 84.0),
         "blade": (-0.25, -0.95, 0.15), "foot_l": (2.0, 12.0, 38.0), "foot_r": (-2.0, 2.0, 38.0)},
        {"at": 0.2, "pelvis": (0.0, 0.0, 0.0), "chest_turn": -12.0, "lean": 62.0, **ARMS, "hand_r": (-38.0, 22.0, 96.0), "hand_l": (12.0, 44.0, 78.0),
         "blade": (-0.35, -0.9, 0.2), "foot_l": (4.0, 16.0, 44.0), "foot_r": (-4.0, -4.0, 42.0)},
        {"at": 0.3, **ONE_KNEE},
    ]},
    # And its landing: one knee and one hand on the floor, which gives; then up over the front foot.
    "PM_Own_Greatsword_Kneel": {"seconds": 1.0, "strike": 0.1, "comes_from_another": True, "upright": True, "keys": [
        {"at": 0.0, **ONE_KNEE},
        {"at": 0.1, **ONE_KNEE},
        {"at": 0.19, **ONE_KNEE, "pelvis": (0.0, -6.0, -57.0), "lean": 56.0, "hand_r": (-52.0, -2.0, 82.0)},
        {"at": 0.44, **ONE_KNEE, "pelvis": (0.0, -6.0, -55.0), "lean": 52.0},
        {"at": 0.6, "pelvis": (0.0, 8.0, -24.0), "chest_turn": -14.0, "lean": 20.0, **ARMS, "hand_r": (-42.0, 12.0, 92.0), "hand_l": (22.0, 34.0, 84.0),
         "blade": (-0.5, 0.2, 0.6), "foot_l": (8.0, 26.0, 0.0), "foot_r": (-6.0, -26.0, 5.0)},
        {"at": 0.74, "foot_l": (8.0, 26.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.87, "foot_l": (4.0, 13.0, 7.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 1.0, **NOTHING, **CARRIED},
    ]},
    # Dark Star: a heavy ball is rolled off the flat of the blade, from low behind the right hip forward and up, as coal leaves a shovel. The body follows it.
    "PM_Own_Greatsword_Roll": {"seconds": 1.1, "strike": 0.42, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.11, "foot_l": (3.0, 11.0, 7.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.23, "pelvis": (-4.0, -8.0, -34.0), "hips_turn": -22.0, "chest_turn": -54.0, "lean": 28.0, **HELD, "hand_r": (-46.0, -2.0, 76.0),
         "blade": (-0.45, -0.85, -0.25), "foot_l": (6.0, 24.0, 0.0)},
        {"at": 0.34, "pelvis": (-2.0, 6.0, -32.0), "hips_turn": 0.0, "chest_turn": -18.0, "lean": 28.0, **HELD, "hand_r": (-26.0, 44.0, 78.0),
         "blade": (-0.25, 0.9, -0.34)},
        {"at": 0.42, "through": True, "pelvis": (0.0, 15.0, -20.0), "hips_turn": 10.0, "chest_turn": 12.0, "lean": 18.0, **HELD, "hand_r": (-6.0, 64.0, 108.0),
         "blade": (0.0, 1.0, 0.1), "foot_l": (6.0, 24.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.56, "pelvis": (2.0, 15.0, -7.0), "hips_turn": 14.0, "chest_turn": 20.0, "lean": -4.0, **HELD, "hand_r": (0.0, 52.0, 148.0),
         "blade": (0.08, 0.72, 0.7), "foot_l": (6.0, 24.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.74, "pelvis": (2.0, 15.0, -7.0), "hips_turn": 14.0, "chest_turn": 20.0, "lean": -5.0, **HELD, "hand_r": (0.0, 50.0, 149.0),
         "blade": (0.08, 0.68, 0.74), "foot_l": (6.0, 24.0, 0.0)},
        {"at": 0.92, "foot_l": (3.0, 12.0, 7.0)},
        {"at": 1.1, **NOTHING, **CARRIED},
    ]},
}
