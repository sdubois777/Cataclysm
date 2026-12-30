"""The key poses of Death's Greatsword and Wand. As `own_movements_death.py`, which holds the Dagger, the Greataxe and the aura; the arithmetic and what
each word means are in `own_movements.py`.

`docs/Skill_Looks.md`, section "Death", says for each skill what the body does; the first words over each clip are taken from there. Death moves slowly
into the blow and is still after it.
"""
from __future__ import annotations

from own_movements import CARRIED, HELD, NOTHING

ARMS = {"by_key_r": 1.0, "by_key_l": 1.0}
#: A wand at rest, near the standing pose's, so that the way into a movement is short.
WAND = {"hand_r": (-30.0, 2.0, 95.0), "hand_l": (25.0, 15.0, 100.0), "blade": (0.0, 1.0, 0.3)}

#: THE GREATSWORD'S POINT is about this far from the right hand, so it hangs free above the floor from a hand that is higher than that, and is in it from a lower one.
SWORD_POINT_CM = 130.0

#: Barrow Guard: the point in the floor, one knee down behind the sword, both hands on the hilt before the bent head.
KNEELS = {"pelvis": (0.0, -12.0, -50.0), "hips_turn": 0.0, "chest_turn": 4.0, "lean": 30.0, **HELD, "hand_r": (-6.0, 36.0, 98.0), "blade": (0.0, 0.12, -1.0),
          "foot_l": (6.0, 16.0, 0.0), "foot_r": (-6.0, -34.0, 2.0)}
#: Barrow Leap's landing: both heels stamped down side by side, deep in the knees, the sword trailing low behind.
STAMPS = {"pelvis": (0.0, -8.0, -44.0), "hips_turn": -10.0, "chest_turn": -24.0, "lean": 34.0, **HELD, "hand_r": (-40.0, 8.0, 74.0), "blade": (-0.55, -0.8, -0.2),
          "foot_l": (8.0, 6.0, 0.0), "foot_r": (-8.0, 2.0, 0.0)}
#: Requiem's end: on one knee, the head bent, the wand's hand before the belly.
SUNK = {"pelvis": (0.0, -12.0, -52.0), "hips_turn": 0.0, "chest_turn": 6.0, "lean": 32.0, **ARMS, "hand_r": (-10.0, 38.0, 78.0), "hand_l": (12.0, 36.0, 82.0),
        "blade": (0.2, 0.7, -0.6), "foot_l": (6.0, 16.0, 0.0), "foot_r": (-6.0, -34.0, 2.0)}
#: As the shade lies in the grave: both arms crossed over the chest, the wand along the shoulder.
CROSSED = {**ARMS, "hand_r": (12.0, 20.0, 130.0), "hand_l": (-12.0, 23.0, 126.0), "blade": (0.6, 0.0, 0.8)}
#: Restless Spirits: leaning back against what pulls at the shoulders, the wand's hand low and tight.
LEANS_BACK = {"pelvis": (0.0, -12.0, -14.0), "hips_turn": 0.0, "chest_turn": 0.0, "lean": -18.0, **ARMS, "hand_r": (-34.0, 22.0, 104.0),
              "hand_l": (34.0, 22.0, 104.0), "blade": (-0.1, 0.9, 0.4)}

CLIPS = {
    # ------------------------------------------------------------------ THE GREATSWORD
    # Grave Muster: raises the greatsword upright with both hands, takes one heavy step, lays it on the shoulder.
    "PM_Own_Greatsword_Muster": {"seconds": 1.4, "strike": None, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.34, "pelvis": (0.0, -3.0, -2.0), "chest_turn": 2.0, "lean": -6.0, **HELD, "hand_r": (-6.0, 36.0, 142.0), "blade": (0.0, 0.05, 1.0),
         "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.48, "foot_l": (2.0, 18.0, 9.0)},
        # THE STEP IS HEAVY: the whole weight falls on it.
        {"at": 0.6, "pelvis": (0.0, 18.0, -20.0), "chest_turn": 4.0, "lean": 12.0, **HELD, "hand_r": (-6.0, 48.0, 124.0), "blade": (0.0, 0.1, 1.0),
         "foot_l": (4.0, 38.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.76, "pelvis": (0.0, 18.0, -18.0), "chest_turn": 0.0, "lean": 8.0, **HELD, "hand_r": (-8.0, 46.0, 126.0), "blade": (0.0, 0.0, 1.0),
         "foot_r": (0.0, 0.0, 0.0)},
        {"at": 1.0, "pelvis": (-1.0, 14.0, -10.0), "chest_turn": -10.0, "lean": 0.0, **HELD, "hand_r": (-22.0, 36.0, 118.0), "blade": (-0.25, -0.7, 0.7),
         "foot_l": (4.0, 38.0, 0.0)},
        {"at": 1.12, "pelvis": (-1.0, 12.0, -9.0), "chest_turn": -10.0, **HELD, "hand_r": (-22.0, 36.0, 118.0), "blade": (-0.25, -0.7, 0.7), "foot_l": (4.0, 38.0, 0.0)},
        {"at": 1.26, "foot_l": (2.0, 18.0, 8.0)},
        {"at": 1.4, **NOTHING, **CARRIED},
    ]},
    # Gravebell: lets the sword hang, sways it back once, swings it through and is carried along.
    "PM_Own_Greatsword_Toll": {"seconds": 1.5, "strike": 0.62, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        # IT HANGS, straight down before the body.
        {"at": 0.18, "pelvis": (0.0, -2.0, -4.0), "chest_turn": 0.0, "lean": 14.0, **HELD, "hand_r": (-6.0, 40.0, 134.0), "blade": (0.0, 0.1, -1.0),
         "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.28, "foot_l": (3.0, 14.0, 6.0)},
        {"at": 0.42, "pelvis": (-4.0, -10.0, -12.0), "hips_turn": -26.0, "chest_turn": -58.0, "lean": 12.0, **HELD, "hand_r": (-46.0, 0.0, 104.0),
         "blade": (-0.6, -0.7, -0.35), "foot_l": (6.0, 26.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.5, "pelvis": (-4.0, -10.0, -13.0), "chest_turn": -60.0, "hand_r": (-47.0, -2.0, 105.0), "blade": (-0.6, -0.75, -0.3)},
        {"at": 0.62, "through": True, "pelvis": (0.0, 12.0, -20.0), "hips_turn": 6.0, "chest_turn": 10.0, "lean": 20.0, **HELD, "hand_r": (-4.0, 66.0, 98.0),
         "blade": (0.0, 1.0, -0.12), "foot_l": (6.0, 26.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        # AND THE BELL'S WEIGHT PULLS THE BODY ON: the rear foot is dragged round after it.
        {"at": 0.74, "pelvis": (6.0, 24.0, -16.0), "hips_turn": 34.0, "chest_turn": 74.0, "lean": 12.0, **HELD, "hand_r": (44.0, 42.0, 112.0),
         "blade": (0.9, 0.2, 0.2), "foot_r": (0.0, 24.0, 7.0)},
        {"at": 0.86, "pelvis": (6.0, 30.0, -14.0), "hips_turn": 36.0, "chest_turn": 82.0, "lean": 8.0, **HELD, "hand_r": (48.0, 40.0, 118.0),
         "blade": (0.95, -0.1, 0.35), "foot_l": (6.0, 26.0, 0.0), "foot_r": (2.0, 46.0, 0.0)},
        {"at": 1.04, "pelvis": (4.0, 28.0, -14.0), "hips_turn": 34.0, "chest_turn": 78.0, "lean": 8.0, **HELD, "hand_r": (46.0, 42.0, 114.0),
         "blade": (0.95, 0.0, 0.25), "foot_l": (6.0, 26.0, 0.0), "foot_r": (2.0, 46.0, 0.0)},
        {"at": 1.16, "foot_l": (3.0, 13.0, 6.0), "foot_r": (2.0, 46.0, 0.0)},
        {"at": 1.28, "foot_l": (0.0, 0.0, 0.0)},
        {"at": 1.39, "foot_r": (1.0, 23.0, 7.0)},
        {"at": 1.5, **NOTHING, **CARRIED},
    ]},
    # Barrow Guard: plants the sword, kneels behind it, stands up together with the guards. The lids burst off as the point goes in.
    "PM_Own_Greatsword_Barrow": {"seconds": 2.0, "strike": 0.5, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.16, "foot_l": (3.0, 8.0, 6.0)},
        {"at": 0.28, "pelvis": (0.0, -2.0, 0.0), "lean": -10.0, **HELD, "hand_r": (-6.0, 34.0, 166.0), "blade": (0.0, 0.25, -1.0), "foot_l": (6.0, 16.0, 0.0),
         "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.38, "foot_r": (-3.0, -17.0, 8.0)},
        {"at": 0.5, **KNEELS},
        {"at": 1.15, **KNEELS, "lean": 34.0},
        # UP AGAIN, as slowly as they climb out.
        {"at": 1.4, "pelvis": (0.0, -4.0, -20.0), "lean": 12.0, **HELD, "hand_r": (-6.0, 38.0, 102.0), "blade": (0.0, 0.1, -1.0), "foot_l": (6.0, 16.0, 0.0),
         "foot_r": (-6.0, -34.0, 2.0)},
        {"at": 1.55, "foot_r": (-3.0, -17.0, 8.0)},
        {"at": 1.68, "pelvis": (0.0, 0.0, -4.0), "lean": 0.0, **HELD, "hand_r": (-10.0, 38.0, 118.0), "blade": (0.1, 0.9, 0.1), "foot_r": (0.0, 0.0, 0.0),
         "foot_l": (6.0, 16.0, 0.0)},
        {"at": 1.84, "foot_l": (3.0, 8.0, 6.0)},
        {"at": 2.0, **NOTHING, **CARRIED},
    ]},
    # Barrow Leap's way through the air: the sword trailing low, the knees high. It ends in the pose its landing strikes in.
    "PM_Own_Greatsword_Knees": {"seconds": 0.3, "strike": None, "goes_on": True, "lands_with": "PM_Own_Greatsword_Stamp", "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.1, "pelvis": (0.0, 0.0, -6.0), "chest_turn": -18.0, "lean": 4.0, **HELD, "hand_r": (-40.0, 8.0, 86.0), "blade": (-0.4, -0.8, -0.1),
         "foot_l": (4.0, 10.0, 30.0), "foot_r": (-4.0, 0.0, 30.0)},
        {"at": 0.2, "pelvis": (0.0, 0.0, 0.0), "chest_turn": -26.0, "lean": 18.0, **HELD, "hand_r": (-42.0, 4.0, 90.0), "blade": (-0.5, -0.8, -0.1),
         "foot_l": (6.0, 18.0, 44.0), "foot_r": (-6.0, 12.0, 44.0)},
        {"at": 0.3, **STAMPS},
    ]},
    # Barrow Leap, as the user comes down: stamps with both heels, and stays down while the slab breaks.
    "PM_Own_Greatsword_Stamp": {"seconds": 1.0, "strike": 0.1, "comes_from_another": True, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **STAMPS},
        {"at": 0.1, **STAMPS},
        {"at": 0.18, **STAMPS, "pelvis": (0.0, -8.0, -50.0), "lean": 38.0},
        {"at": 0.46, **STAMPS, "pelvis": (0.0, -8.0, -48.0), "lean": 36.0},
        {"at": 0.68, "pelvis": (0.0, -4.0, -16.0), "chest_turn": -8.0, "lean": 10.0, **HELD, "hand_r": (-32.0, 22.0, 96.0), "blade": (-0.3, 0.5, -0.6),
         "foot_l": (8.0, 6.0, 0.0), "foot_r": (-8.0, 2.0, 0.0)},
        {"at": 0.76, "foot_l": (4.0, 3.0, 5.0), "foot_r": (-8.0, 2.0, 0.0)},
        {"at": 0.86, "foot_l": (0.0, 0.0, 0.0), "foot_r": (-8.0, 2.0, 0.0)},
        {"at": 0.94, "foot_r": (-4.0, 1.0, 5.0)},
        {"at": 1.0, **NOTHING, **CARRIED},
    ]},
    # Wailing Host: drags the sword's point through the floor and flings black earth toward the place.
    "PM_Own_Greatsword_Drag": {"seconds": 1.2, "strike": 0.46, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.1, "foot_l": (2.0, 12.0, 7.0)},
        {"at": 0.2, "pelvis": (-4.0, -6.0, -24.0), "hips_turn": -22.0, "chest_turn": -56.0, "lean": 28.0, **HELD, "hand_r": (-48.0, 4.0, 80.0),
         "blade": (-0.45, -0.55, -0.7), "foot_l": (4.0, 26.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        # ITS POINT IS IN THE FLOOR on the whole way round to the front.
        {"at": 0.36, "pelvis": (0.0, 4.0, -26.0), "hips_turn": 0.0, "chest_turn": -14.0, "lean": 34.0, **HELD, "hand_r": (-26.0, 46.0, 80.0), "blade": (-0.2, 0.75, -0.72)},
        {"at": 0.46, "through": True, "pelvis": (0.0, 10.0, -20.0), "hips_turn": 6.0, "chest_turn": 6.0, "lean": 22.0, **HELD, "hand_r": (-6.0, 64.0, 90.0),
         "blade": (0.0, 1.0, -0.3), "foot_l": (4.0, 26.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.58, "pelvis": (0.0, 12.0, -8.0), "hips_turn": 10.0, "chest_turn": 22.0, "lean": -4.0, **HELD, "hand_r": (4.0, 52.0, 142.0),
         "blade": (0.2, 0.6, 0.8), "foot_l": (4.0, 26.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.8, "pelvis": (0.0, 12.0, -9.0), "hips_turn": 10.0, "chest_turn": 22.0, "lean": -3.0, **HELD, "hand_r": (4.0, 52.0, 140.0),
         "blade": (0.2, 0.65, 0.75), "foot_l": (4.0, 26.0, 0.0)},
        {"at": 1.02, "foot_l": (2.0, 13.0, 7.0)},
        {"at": 1.2, **NOTHING, **CARRIED},
    ]},

    # ------------------------------------------------------------------ THE WAND
    # Soul Snare: throws a small loop with the wand, then draws it tight to the hip.
    "PM_Own_Wand_Snare": {"seconds": 1.0, "strike": 0.34, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **WAND},
        {"at": 0.12, "pelvis": (0.0, -3.0, -4.0), "chest_turn": -26.0, "lean": -2.0, **ARMS, "hand_r": (-44.0, 8.0, 150.0), "hand_l": (22.0, 30.0, 110.0),
         "blade": (-0.6, -0.2, 0.8), "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.2, "hand_r": (-26.0, 22.0, 172.0), "blade": (0.2, 0.3, 1.0), "foot_l": (2.0, 9.0, 6.0)},
        {"at": 0.34, "pelvis": (0.0, 9.0, -9.0), "hips_turn": 4.0, "chest_turn": 14.0, "lean": 12.0, **ARMS, "hand_r": (-10.0, 76.0, 126.0),
         "hand_l": (36.0, 2.0, 102.0), "blade": (0.0, 1.0, 0.0), "foot_l": (4.0, 20.0, 0.0)},
        {"at": 0.44, **ARMS, "hand_r": (-10.0, 76.0, 124.0), "blade": (0.0, 1.0, -0.1)},
        # AND THE PULL, short and hard.
        {"at": 0.58, "pelvis": (-2.0, -8.0, -14.0), "hips_turn": -14.0, "chest_turn": -36.0, "lean": -4.0, **ARMS, "hand_r": (-36.0, 4.0, 92.0),
         "hand_l": (14.0, 42.0, 112.0), "blade": (0.1, 1.0, 0.2), "foot_l": (4.0, 20.0, 0.0)},
        {"at": 0.76, "pelvis": (-2.0, -8.0, -13.0), "hips_turn": -14.0, "chest_turn": -34.0, "lean": -4.0, **ARMS, "hand_r": (-36.0, 4.0, 92.0),
         "hand_l": (16.0, 40.0, 110.0), "blade": (0.1, 1.0, 0.2), "foot_l": (4.0, 20.0, 0.0)},
        {"at": 0.88, "foot_l": (2.0, 10.0, 6.0)},
        {"at": 1.0, **NOTHING, **WAND},
    ]},
    # Hungering Soul: holds the jerking wand back with both hands, lets go, sways half a step back.
    "PM_Own_Wand_Hunger": {"seconds": 1.2, "strike": 0.5, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **WAND},
        {"at": 0.14, "pelvis": (0.0, -5.0, -12.0), "chest_turn": 0.0, "lean": 6.0, **ARMS, "hand_r": (-8.0, 40.0, 116.0), "hand_l": (4.0, 34.0, 110.0),
         "blade": (0.0, 1.0, 0.2), "foot_l": (0.0, 0.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        # IT JERKS THREE TIMES toward the enemy, and the arms are pulled along with it.
        {"at": 0.2, "lean": 12.0, "hand_r": (-4.0, 58.0, 124.0), "hand_l": (6.0, 50.0, 116.0), "blade": (0.15, 1.0, 0.1)},
        {"at": 0.26, "pelvis": (0.0, -9.0, -16.0), "lean": 0.0, "hand_r": (-10.0, 36.0, 114.0), "hand_l": (2.0, 30.0, 108.0), "blade": (-0.1, 1.0, 0.3)},
        {"at": 0.32, "lean": 12.0, "hand_r": (-14.0, 60.0, 112.0), "hand_l": (-2.0, 52.0, 106.0), "blade": (-0.2, 1.0, 0.0)},
        {"at": 0.4, "pelvis": (0.0, -12.0, -20.0), "chest_turn": -8.0, "lean": -4.0, **ARMS, "hand_r": (-14.0, 28.0, 112.0), "hand_l": (0.0, 24.0, 106.0),
         "blade": (0.0, 1.0, 0.3)},
        {"at": 0.5, "pelvis": (0.0, 2.0, -12.0), "chest_turn": 2.0, "lean": 10.0, **ARMS, "hand_r": (-10.0, 76.0, 124.0), "hand_l": (20.0, 36.0, 112.0),
         "blade": (0.0, 1.0, 0.1), "foot_l": (0.0, 0.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.58, "foot_r": (-3.0, -13.0, 7.0)},
        {"at": 0.68, "pelvis": (0.0, -14.0, -8.0), "chest_turn": -14.0, "lean": -12.0, **ARMS, "hand_r": (-32.0, 50.0, 146.0), "hand_l": (36.0, 22.0, 116.0),
         "blade": (-0.2, 0.6, 0.8), "foot_r": (-6.0, -26.0, 0.0)},
        {"at": 0.88, "pelvis": (0.0, -13.0, -9.0), "chest_turn": -12.0, "lean": -9.0, **ARMS, "hand_r": (-32.0, 46.0, 138.0), "hand_l": (36.0, 20.0, 112.0),
         "blade": (-0.2, 0.7, 0.7), "foot_r": (-6.0, -26.0, 0.0)},
        {"at": 1.04, "foot_r": (-3.0, -13.0, 7.0)},
        {"at": 1.2, **NOTHING, **WAND},
    ]},
    # Requiem: wand on the heart, sings with the head back, then sinks onto one knee. The wave goes out as the breath does.
    "PM_Own_Wand_Requiem": {"seconds": 2.0, "strike": 0.72, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **WAND},
        {"at": 0.26, "pelvis": (0.0, 0.0, -2.0), "chest_turn": 4.0, "lean": 10.0, **ARMS, "hand_r": (4.0, 21.0, 130.0), "hand_l": (12.0, 24.0, 122.0),
         "blade": (0.7, 0.1, 0.6)},
        # THE BREATH IS DRAWN with the head down, and goes out with it back.
        {"at": 0.5, "pelvis": (0.0, -3.0, -4.0), "chest_turn": 4.0, "lean": 14.0, **ARMS, "hand_r": (4.0, 21.0, 128.0), "hand_l": (12.0, 24.0, 120.0),
         "blade": (0.7, 0.1, 0.6), "foot_l": (0.0, 0.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.72, "pelvis": (0.0, 3.0, -2.0), "chest_turn": 2.0, "lean": -24.0, **ARMS, "hand_r": (4.0, 20.0, 134.0), "hand_l": (48.0, 20.0, 116.0),
         "blade": (0.7, 0.0, 0.6)},
        {"at": 1.06, "pelvis": (0.0, 3.0, -2.0), "chest_turn": 2.0, "lean": -26.0, **ARMS, "hand_r": (4.0, 19.0, 134.0), "hand_l": (52.0, 16.0, 120.0),
         "blade": (0.7, 0.0, 0.6), "foot_l": (0.0, 0.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 1.13, "foot_l": (3.0, 8.0, 6.0)},
        {"at": 1.2, "foot_l": (6.0, 16.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 1.29, "foot_r": (-3.0, -17.0, 8.0)},
        {"at": 1.4, **SUNK},
        {"at": 1.6, **SUNK, "lean": 35.0},
        {"at": 1.76, "pelvis": (0.0, -4.0, -18.0), "lean": 12.0, "foot_l": (6.0, 16.0, 0.0), "foot_r": (-3.0, -17.0, 8.0)},
        {"at": 1.84, "foot_l": (6.0, 16.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 1.92, "foot_l": (3.0, 8.0, 6.0)},
        {"at": 2.0, **NOTHING, **WAND},
    ]},
    # Grave Return, as the shade is left: steps out of it, forward and to the side, and looks back for a moment.
    "PM_Own_Wand_Step_Out": {"seconds": 0.9, "strike": None, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **WAND},
        {"at": 0.14, "pelvis": (0.0, -2.0, -4.0), "chest_turn": 0.0, "lean": 4.0, **CROSSED, "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.24, "foot_l": (4.0, 18.0, 9.0)},
        {"at": 0.36, "pelvis": (0.0, 18.0, -14.0), "hips_turn": 0.0, "chest_turn": 10.0, "lean": 16.0, **ARMS, "hand_r": (-42.0, 24.0, 108.0),
         "hand_l": (44.0, 22.0, 110.0), "blade": (-0.5, 0.8, -0.1), "foot_l": (6.0, 36.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.52, "pelvis": (0.0, 16.0, -12.0), "hips_turn": -8.0, "chest_turn": -30.0, "lean": 4.0, **ARMS, "hand_r": (-46.0, 8.0, 104.0),
         "hand_l": (34.0, 34.0, 112.0), "blade": (-0.8, 0.4, -0.2), "foot_l": (6.0, 36.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.62, "foot_l": (6.0, 36.0, 0.0)},
        {"at": 0.75, "foot_l": (3.0, 18.0, 7.0)},
        {"at": 0.9, **NOTHING, **WAND},
    ]},
    # AND AS THE USER RETURNS: rises there upright with the arms crossed, out of bent knees, and throws them open as the earth bursts.
    "PM_Own_Wand_Rise": {"seconds": 0.9, "strike": None, "comes_from_another": True, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, "pelvis": (0.0, 0.0, -48.0), "lean": 24.0, **CROSSED, "hand_r": (12.0, 32.0, 80.0), "hand_l": (-12.0, 35.0, 76.0)},
        {"at": 0.2, "pelvis": (0.0, 0.0, 0.0), "lean": -4.0, **CROSSED},
        {"at": 0.3, "pelvis": (0.0, 0.0, 0.0), "lean": -8.0, **ARMS, "hand_r": (-58.0, 14.0, 122.0), "hand_l": (58.0, 14.0, 122.0), "blade": (-0.8, 0.4, 0.1)},
        {"at": 0.54, "pelvis": (0.0, 0.0, -2.0), "lean": -6.0, **ARMS, "hand_r": (-56.0, 14.0, 116.0), "hand_l": (56.0, 14.0, 116.0), "blade": (-0.8, 0.4, 0.0)},
        {"at": 0.9, **NOTHING, **WAND},
    ]},
    # Restless Spirits: leans back against the pull.
    "PM_Own_Wand_Hold_Back": {"seconds": 0.8, "strike": 0.24, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **WAND},
        {"at": 0.12, "pelvis": (0.0, 4.0, -8.0), "lean": 10.0, **ARMS, "hand_r": (-32.0, 26.0, 108.0), "hand_l": (32.0, 26.0, 108.0), "blade": (0.0, 1.0, 0.2),
         "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.18, "foot_r": (-3.0, -10.0, 6.0)},
        {"at": 0.24, **LEANS_BACK, "foot_r": (-6.0, -20.0, 0.0)},
        {"at": 0.48, **LEANS_BACK, "lean": -16.0, "foot_r": (-6.0, -20.0, 0.0)},
        {"at": 0.62, "foot_r": (-3.0, -10.0, 6.0)},
        {"at": 0.8, **NOTHING, **WAND},
    ]},
    # AND FOR EACH THAT RIPS LOOSE a shoulder jerks forward and is pulled back: the right one, then the left one. From the hips up only, so that the user walks on.
    "PM_Own_Wand_Jerk_Right": {"seconds": 0.5, "strike": 0.1, "keys": [
        {"at": 0.0, **NOTHING, **WAND},
        {"at": 0.1, "pelvis": (0.0, 0.0, -4.0), "chest_turn": 34.0, "lean": 8.0, **ARMS, "hand_r": (-22.0, 44.0, 112.0), "hand_l": (36.0, 2.0, 102.0),
         "blade": (0.1, 1.0, 0.1)},
        {"at": 0.24, "pelvis": (0.0, 0.0, -5.0), "chest_turn": -10.0, "lean": -12.0, **ARMS, "hand_r": (-36.0, 12.0, 104.0), "hand_l": (32.0, 22.0, 106.0),
         "blade": (-0.1, 1.0, 0.4)},
        {"at": 0.5, **NOTHING, **WAND},
    ]},
    "PM_Own_Wand_Jerk_Left": {"seconds": 0.5, "strike": 0.1, "keys": [
        {"at": 0.0, **NOTHING, **WAND},
        {"at": 0.1, "pelvis": (0.0, 0.0, -4.0), "chest_turn": -34.0, "lean": 8.0, **ARMS, "hand_r": (-38.0, 0.0, 102.0), "hand_l": (20.0, 46.0, 112.0),
         "blade": (-0.1, 1.0, 0.2)},
        {"at": 0.24, "pelvis": (0.0, 0.0, -5.0), "chest_turn": 10.0, "lean": -12.0, **ARMS, "hand_r": (-34.0, 18.0, 106.0), "hand_l": (36.0, 12.0, 104.0),
         "blade": (0.0, 1.0, 0.4)},
        {"at": 0.5, **NOTHING, **WAND},
    ]},
}
