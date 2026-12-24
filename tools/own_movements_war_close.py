"""The clips of War's Axe and Fist, from key poses as in `tools/own_movements.py`, which says what each figure means.

`tools/generate_own_movements.py` makes them. `docs/Skill_Looks.md`, "War", says what each must show, and `tools/tests/test_own_movements.py` and
`tools/tests/test_war_close_movements.py` ask for what each promises. The one-handed axe is `Hatchet`, as in `own_movements_demonic.py`, whose chop
and cut War's basic attack uses; the Fist's uses the punch and the hook of `own_movements_void.py`.
"""
from __future__ import annotations

from own_movements import NOTHING
from own_movements_demonic import ARMS, AXE, BARE

#: Skull Splitter drawn back: the body bent backward, the axe hanging down behind the heels.
BENT = {"pelvis": (0.0, 10.0, -16.0), "hips_turn": -6.0, "chest_turn": -16.0, "lean": -46.0, **ARMS, "hand_r": (-22.0, -58.0, 118.0),
        "hand_l": (26.0, 34.0, 140.0), "blade": (0.05, -0.35, -0.94), "foot_l": (4.0, 14.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)}
#: And fallen: a long lunge, the right knee at the floor, the axe down between the feet.
SPLIT = {"pelvis": (0.0, 16.0, -53.0), "hips_turn": 6.0, "chest_turn": 18.0, "lean": 46.0, **ARMS, "hand_r": (2.0, 76.0, 44.0),
         "hand_l": (42.0, -2.0, 70.0), "blade": (0.05, 0.93, -0.36), "foot_l": (8.0, 48.0, 0.0), "foot_r": (-8.0, -34.0, 0.0)}
#: Headlong Charge: head first, the axe dragged through the floor behind the right side.
DRAGS = {"pelvis": (0.0, 4.0, -26.0), "hips_turn": -8.0, "chest_turn": -14.0, "lean": 62.0, **ARMS, "hand_r": (-44.0, 6.0, 52.0),
         "hand_l": (34.0, 40.0, 74.0), "blade": (-0.25, -0.66, -0.7)}
#: Bull Rush: the RIGHT shoulder first and the left fist near the floor. Cinder Rush has the left shoulder first and both fists at the ribs.
POUNDS = {"pelvis": (0.0, 4.0, -30.0), "hips_turn": 14.0, "chest_turn": 50.0, "lean": 54.0, **ARMS, "hand_r": (-4.0, 44.0, 84.0),
          "hand_l": (44.0, 6.0, 34.0), "blade": (0.5, 0.5, 0.4)}
#: Unchained Fury: torn apart, the fists low and far out, the chest thrown forward. Living Pyre has the arms high and the head back.
TORN_APART = {"pelvis": (0.0, 6.0, -18.0), "hips_turn": 0.0, "chest_turn": 0.0, "lean": -8.0, **ARMS, "hand_r": (-68.0, -6.0, 92.0),
              "hand_l": (68.0, -6.0, 92.0), "blade": (-0.7, 0.2, -0.5), "foot_l": (14.0, 8.0, 0.0), "foot_r": (-14.0, -6.0, 0.0)}

CLIPS = {
    # ------------------------------------------------------------------------------------------------------------------------------ THE AXE
    # Battle Rage: one stamp, the flat of the axe struck on the thigh, and the body thrown forward.
    "PM_Own_Hatchet_Thigh": {"seconds": 1.1, "strike": None, "lifts": 34.0, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.16, "pelvis": (-4.0, -4.0, 0.0), "lean": -10.0, **ARMS, "hand_r": (-46.0, 8.0, 122.0), "hand_l": (40.0, 18.0, 112.0),
         "blade": (-0.2, 0.4, 0.9), "foot_l": (6.0, 14.0, 30.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.27, "pelvis": (2.0, 2.0, -20.0), "lean": 16.0, "foot_l": (8.0, 16.0, 0.0)},
        {"at": 0.42, "pelvis": (0.0, 0.0, -14.0), "chest_turn": -18.0, "lean": 4.0, **ARMS, "hand_r": (-62.0, 14.0, 128.0),
         "hand_l": (38.0, 20.0, 98.0), "blade": (-0.5, 0.5, 0.7)},
        {"at": 0.53, "pelvis": (0.0, 0.0, -18.0), "chest_turn": 4.0, "lean": 20.0, "hand_r": (-30.0, 24.0, 78.0), "blade": (0.15, 0.95, -0.3)},
        {"at": 0.62, "chest_turn": -4.0, "lean": 17.0, "hand_r": (-40.0, 26.0, 86.0), "blade": (0.0, 0.95, 0.1)},
        {"at": 0.8, "pelvis": (0.0, 10.0, -18.0), "chest_turn": -10.0, "lean": 30.0, "hand_r": (-44.0, 26.0, 92.0), "hand_l": (40.0, 36.0, 92.0),
         "blade": (-0.1, 0.9, 0.3), "foot_l": (8.0, 16.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 1.1, **NOTHING, **AXE},
    ]},
    # Cleaving Blow: down with both feet off the floor, a moment in which the axe has hooked, and then ripped back to the hip.
    "PM_Own_Hatchet_Rips": {"seconds": 1.2, "strike": 0.38, "lifts": 24.0, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.18, "pelvis": (0.0, -6.0, -26.0), "hips_turn": -12.0, "chest_turn": -26.0, "lean": 6.0, **ARMS, "hand_r": (-34.0, -12.0, 150.0),
         "hand_l": (18.0, 40.0, 116.0), "blade": (-0.1, -0.8, 0.5), "foot_l": (2.0, 8.0, 0.0), "foot_r": (-2.0, -6.0, 0.0)},
        {"at": 0.29, "pelvis": (0.0, 6.0, 14.0), "hips_turn": -4.0, "chest_turn": -12.0, "lean": -14.0, **ARMS, "hand_r": (-16.0, 6.0, 206.0),
         "hand_l": (20.0, 34.0, 150.0), "blade": (0.0, -0.7, 0.7), "foot_l": (4.0, 16.0, 20.0), "foot_r": (-4.0, -8.0, 22.0)},
        {"at": 0.38, "through": True, "pelvis": (0.0, 16.0, -6.0), "hips_turn": 8.0, "chest_turn": 18.0, "lean": 34.0, **ARMS, "hand_r": (0.0, 74.0, 118.0),
         "hand_l": (38.0, 8.0, 112.0), "blade": (0.05, 1.0, -0.15), "foot_l": (6.0, 28.0, 6.0), "foot_r": (-6.0, -8.0, 8.0)},
        {"at": 0.46, "pelvis": (0.0, 16.0, -30.0), "hips_turn": 10.0, "chest_turn": 24.0, "lean": 40.0, **ARMS, "hand_r": (4.0, 70.0, 90.0),
         "hand_l": (40.0, 2.0, 96.0), "blade": (0.1, 0.95, -0.3), "foot_l": (6.0, 30.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 0.6, "pelvis": (0.0, 12.0, -32.0), "chest_turn": 20.0, "lean": 36.0, "hand_r": (2.0, 66.0, 90.0), "blade": (0.1, 0.98, -0.2)},
        {"at": 0.72, "pelvis": (-4.0, -12.0, -22.0), "hips_turn": -30.0, "chest_turn": -70.0, "lean": -2.0, **ARMS, "hand_r": (-48.0, -22.0, 96.0),
         "hand_l": (8.0, 46.0, 118.0), "blade": (-0.1, 0.9, 0.4), "foot_l": (6.0, 30.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 0.9, "pelvis": (-4.0, -10.0, -18.0), "chest_turn": -62.0, "foot_l": (6.0, 30.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 1.05, "foot_l": (3.0, 14.0, 7.0)},
        {"at": 1.2, **NOTHING, **AXE},
    ]},
    # Skull Splitter, one: bent back until the axe hangs behind the heels. It is there after three tenths of its half second.
    "PM_Own_Hatchet_Bends": {"seconds": 0.5, "strike": None, "both_feet": True, "goes_on": True, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.14, "pelvis": (0.0, 0.0, -10.0), "chest_turn": -14.0, "lean": 2.0, **ARMS, "hand_r": (-34.0, 14.0, 168.0), "hand_l": (22.0, 34.0, 126.0),
         "blade": (-0.1, -0.5, 0.85), "foot_l": (2.0, 8.0, 6.0), "foot_r": (-4.0, -4.0, 0.0)},
        {"at": 0.3, **BENT},
        {"at": 0.5, **BENT},
    ]},
    # Held there, for as long as the wind-up lasts: the axe swings a little under the hand.
    "PM_Own_Hatchet_Bent": {"seconds": 0.6, "strike": None, "comes_from_another": True, "goes_on": True, "keys": [
        {"at": 0.0, **NOTHING, **BENT},
        {"at": 0.3, **NOTHING, **BENT, "pelvis": (0.0, 11.0, -18.0), "lean": -49.0, "blade": (0.0, -0.2, -0.98)},
        {"at": 0.6, **NOTHING, **BENT},
    ]},
    # Skull Splitter, two: a lunge, everything down at once, and onto one knee.
    "PM_Own_Hatchet_Splits": {"seconds": 1.3, "strike": 0.16, "comes_from_another": True, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **BENT},
        {"at": 0.08, "pelvis": (0.0, 12.0, -14.0), "lean": -6.0, **ARMS, "hand_r": (-12.0, 14.0, 194.0), "hand_l": (30.0, 24.0, 134.0),
         "blade": (0.0, -0.5, 0.86), "foot_l": (6.0, 32.0, 8.0), "foot_r": (-7.0, -20.0, 0.0)},
        {"at": 0.16, **SPLIT},
        {"at": 0.62, **SPLIT, "pelvis": (0.0, 16.0, -56.0), "lean": 50.0, "hand_r": (2.0, 75.0, 40.0)},
        {"at": 0.98, "pelvis": (0.0, 8.0, -24.0), "lean": 22.0, "foot_l": (5.0, 26.0, 6.0), "foot_r": (-5.0, -18.0, 0.0)},
        {"at": 1.3, **NOTHING, **AXE},
    ]},
    # WITH ITS ENCHANTMENT, across everyone in front: from behind the right shoulder slanting down past the left hip.
    "PM_Own_Hatchet_Slants": {"seconds": 1.3, "strike": 0.16, "comes_from_another": True, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **BENT},
        {"at": 0.08, "pelvis": (-2.0, 10.0, -14.0), "hips_turn": -20.0, "chest_turn": -52.0, "lean": 0.0, **ARMS, "hand_r": (-62.0, 6.0, 160.0),
         "hand_l": (14.0, 36.0, 128.0), "blade": (-0.8, -0.2, 0.6), "foot_l": (6.0, 32.0, 8.0), "foot_r": (-7.0, -20.0, 0.0)},
        {"at": 0.16, "through": True, "pelvis": (0.0, 16.0, -40.0), "hips_turn": 4.0, "chest_turn": 8.0, "lean": 34.0, **ARMS, "hand_r": (-8.0, 80.0, 92.0),
         "hand_l": (42.0, 0.0, 90.0), "blade": (0.1, 0.98, -0.15), "foot_l": (8.0, 48.0, 0.0), "foot_r": (-8.0, -34.0, 0.0)},
        {"at": 0.27, "pelvis": (4.0, 16.0, -53.0), "hips_turn": 24.0, "chest_turn": 66.0, "lean": 40.0, **ARMS, "hand_r": (50.0, 48.0, 48.0),
         "hand_l": (44.0, -22.0, 78.0), "blade": (0.85, 0.2, -0.45), "foot_l": (8.0, 48.0, 0.0), "foot_r": (-8.0, -34.0, 0.0)},
        {"at": 0.62, "pelvis": (4.0, 16.0, -54.0), "chest_turn": 68.0, "lean": 42.0, "hand_r": (50.0, 46.0, 46.0), "foot_l": (8.0, 48.0, 0.0), "foot_r": (-8.0, -34.0, 0.0)},
        {"at": 0.98, "pelvis": (0.0, 8.0, -24.0), "lean": 20.0, "foot_l": (5.0, 26.0, 6.0), "foot_r": (-5.0, -18.0, 0.0)},
        {"at": 1.3, **NOTHING, **AXE},
    ]},
    # Headlong Charge: THE WHOLE RUN, two strides, over and over (`Held`): its last pose is its first.
    "PM_Own_Hatchet_Drags": {"seconds": 0.4, "strike": None, "comes_from_another": True, "goes_on": True, "lifts": 44.0, "keys": [
        {"at": 0.0, **NOTHING, **DRAGS, "foot_l": (0.0, 48.0, 5.0), "foot_r": (0.0, -44.0, 18.0)},
        {"at": 0.1, "pelvis": (0.0, 4.0, -31.0), "hand_r": (-44.0, 6.0, 50.0), "foot_l": (0.0, 4.0, 0.0), "foot_r": (0.0, 0.0, 34.0)},
        {"at": 0.2, "pelvis": (0.0, 4.0, -26.0), "chest_turn": -6.0, "hand_r": (-44.0, 6.0, 52.0), "foot_l": (0.0, -44.0, 18.0), "foot_r": (0.0, 48.0, 5.0)},
        {"at": 0.3, "pelvis": (0.0, 4.0, -31.0), "hand_r": (-44.0, 6.0, 50.0), "foot_l": (0.0, 0.0, 34.0), "foot_r": (0.0, 4.0, 0.0)},
        {"at": 0.4, **NOTHING, **DRAGS, "foot_l": (0.0, 48.0, 5.0), "foot_r": (0.0, -44.0, 18.0)},
    ]},
    # And as it ends: the axe torn up out of the floor and through whoever stands there, up over the shoulder.
    "PM_Own_Hatchet_Hacks": {"seconds": 0.8, "strike": 0.12, "comes_from_another": True, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **DRAGS, "foot_l": (4.0, 40.0, 0.0), "foot_r": (-4.0, -26.0, 0.0)},
        {"at": 0.12, "through": True, "pelvis": (0.0, 14.0, -20.0), "hips_turn": 8.0, "chest_turn": 16.0, "lean": 20.0, **ARMS, "hand_r": (-10.0, 76.0, 98.0),
         "hand_l": (42.0, 6.0, 96.0), "blade": (0.0, 1.0, 0.1), "foot_l": (4.0, 40.0, 0.0), "foot_r": (-4.0, -26.0, 0.0)},
        {"at": 0.23, "pelvis": (0.0, 12.0, -6.0), "hips_turn": 14.0, "chest_turn": 34.0, "lean": -14.0, **ARMS, "hand_r": (14.0, 44.0, 190.0),
         "hand_l": (44.0, -14.0, 96.0), "blade": (0.3, 0.1, 0.95), "foot_l": (4.0, 40.0, 0.0), "foot_r": (-4.0, -26.0, 0.0)},
        {"at": 0.42, "pelvis": (0.0, 10.0, -8.0), "lean": -10.0, "hand_r": (10.0, 38.0, 180.0), "foot_l": (4.0, 40.0, 0.0), "foot_r": (-4.0, -26.0, 0.0)},
        {"at": 0.6, "foot_l": (2.0, 20.0, 7.0), "foot_r": (-2.0, -12.0, 0.0)},
        {"at": 0.8, **NOTHING, **AXE},
    ]},
    # Thrown Axe: a step to the side and a backhand from the left hip. The left hand then hands over the next axe from behind the belt.
    "PM_Own_Hatchet_Flicks": {"seconds": 1.0, "strike": 0.34, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **AXE},
        {"at": 0.1, "foot_r": (-14.0, 4.0, 8.0)},
        {"at": 0.18, "pelvis": (-12.0, -2.0, -22.0), "hips_turn": 26.0, "chest_turn": 66.0, "lean": 16.0, **ARMS, "hand_r": (40.0, 16.0, 88.0),
         "hand_l": (38.0, -14.0, 116.0), "blade": (0.7, -0.6, 0.1), "foot_r": (-26.0, 6.0, 0.0), "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.34, "through": True, "pelvis": (-14.0, 8.0, -20.0), "hips_turn": -2.0, "chest_turn": -4.0, "lean": 16.0, **ARMS, "hand_r": (-16.0, 82.0, 112.0),
         "hand_l": (40.0, 10.0, 104.0), "blade": (-0.1, 1.0, 0.0), "foot_r": (-26.0, 6.0, 0.0), "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.45, "pelvis": (-14.0, 6.0, -18.0), "hips_turn": -20.0, "chest_turn": -52.0, "lean": 10.0, **ARMS, "hand_r": (-78.0, 32.0, 126.0),
         "hand_l": (16.0, 38.0, 106.0), "blade": (-0.95, 0.3, 0.2), "foot_r": (-26.0, 6.0, 0.0), "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.62, "pelvis": (-10.0, 0.0, -12.0), "hips_turn": 6.0, "chest_turn": 14.0, "lean": 8.0, **ARMS, "hand_r": (-24.0, 34.0, 104.0),
         "hand_l": (24.0, -18.0, 94.0), "blade": (-0.3, 0.8, 0.5), "foot_r": (-26.0, 6.0, 0.0), "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.78, "pelvis": (-4.0, 0.0, -8.0), "chest_turn": 0.0, "hand_r": (-14.0, 40.0, 106.0), "hand_l": (4.0, 38.0, 100.0), "blade": (0.0, 0.9, 0.5),
         "foot_r": (-13.0, 3.0, 8.0)},
        {"at": 1.0, **NOTHING, **AXE},
    ]},
    # BATTLE RAGE ENDED WITH A BLOW, its skill enchantment: the left hand rips the strip off the arm while the axe comes down. The blow falls at the press.
    "PM_Own_Hatchet_Strips": {"seconds": 0.8, "strike": 0.1, "comes_from_another": True, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, "pelvis": (0.0, -4.0, -6.0), "chest_turn": -34.0, "lean": -4.0, **ARMS, "hand_r": (-26.0, 18.0, 158.0),
         "hand_l": (-14.0, 26.0, 142.0), "blade": (0.0, -0.5, 0.85)},
        {"at": 0.1, "through": True, "pelvis": (0.0, 14.0, -22.0), "hips_turn": 8.0, "chest_turn": 6.0, "lean": 30.0, **ARMS, "hand_r": (0.0, 74.0, 104.0),
         "hand_l": (52.0, 6.0, 132.0), "blade": (0.05, 0.98, -0.2), "foot_l": (4.0, 24.0, 0.0), "foot_r": (-2.0, 0.0, 0.0)},
        {"at": 0.22, "pelvis": (0.0, 14.0, -28.0), "chest_turn": 14.0, "lean": 36.0, "hand_r": (8.0, 64.0, 70.0), "hand_l": (66.0, -20.0, 124.0),
         "blade": (0.15, 0.85, -0.5), "foot_l": (4.0, 24.0, 0.0), "foot_r": (-2.0, 0.0, 0.0)},
        {"at": 0.42, "pelvis": (0.0, 12.0, -24.0), "lean": 30.0, "hand_l": (62.0, -14.0, 112.0), "foot_l": (4.0, 24.0, 0.0)},
        {"at": 0.6, "foot_l": (2.0, 12.0, 6.0)},
        {"at": 0.8, **NOTHING, **AXE},
    ]},

    # ----------------------------------------------------------------------------------------------------------------------------- THE FIST
    # Iron Skin: a long breath in, the shoulders drawn back until the bands creak, and down into a wide stance with the fists at the hips.
    "PM_Own_Fist_Breathes": {"seconds": 1.2, "strike": None, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.3, "pelvis": (0.0, 0.0, 2.0), "lean": -15.0, **ARMS, "hand_r": (-52.0, -14.0, 108.0), "hand_l": (52.0, -14.0, 108.0), "blade": (-0.4, 0.4, -0.5),
         "foot_l": (0.0, 0.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.42, "lean": -17.0, "foot_r": (-10.0, -2.0, 8.0)},
        {"at": 0.54, "pelvis": (0.0, 0.0, -24.0), "lean": 12.0, **ARMS, "hand_r": (-40.0, 18.0, 80.0), "hand_l": (40.0, 18.0, 80.0), "blade": (0.1, 0.9, -0.2),
         "foot_l": (6.0, 4.0, 0.0), "foot_r": (-20.0, -4.0, 0.0)},
        {"at": 0.86, "pelvis": (0.0, 0.0, -26.0), "lean": 14.0, "hand_r": (-41.0, 18.0, 78.0), "hand_l": (41.0, 18.0, 78.0), "foot_l": (6.0, 4.0, 0.0),
         "foot_r": (-20.0, -4.0, 0.0)},
        {"at": 1.02, "foot_r": (-10.0, -2.0, 7.0)},
        {"at": 1.2, **NOTHING, **BARE},
    ]},
    # Haymaker: wound up until the back faces the enemy, one hook with everything behind it, and one step stumbled after it.
    "PM_Own_Fist_Haymaker": {"seconds": 1.4, "strike": 0.54, "both_feet": True, "lifts": 14.0, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.32, "pelvis": (-6.0, -14.0, -20.0), "hips_turn": -48.0, "chest_turn": -138.0, "lean": 10.0, **ARMS, "hand_r": (-6.0, -68.0, 104.0),
         "hand_l": (-22.0, 30.0, 122.0), "blade": (0.2, -0.8, 0.1), "foot_l": (0.0, 0.0, 0.0), "foot_r": (-4.0, -10.0, 0.0)},
        {"at": 0.4, "pelvis": (-6.0, -14.0, -22.0), "chest_turn": -142.0, "foot_l": (4.0, 14.0, 9.0)},
        {"at": 0.54, "through": True, "pelvis": (0.0, 20.0, -20.0), "hips_turn": 14.0, "chest_turn": 34.0, "lean": 14.0, **ARMS, "hand_r": (0.0, 82.0, 142.0),
         "hand_l": (44.0, 0.0, 116.0), "blade": (0.4, 0.9, 0.0), "foot_l": (6.0, 36.0, 0.0), "foot_r": (-4.0, -10.0, 0.0)},
        {"at": 0.66, "pelvis": (4.0, 28.0, -18.0), "hips_turn": 40.0, "chest_turn": 104.0, "lean": 22.0, **ARMS, "hand_r": (66.0, 34.0, 126.0),
         "hand_l": (34.0, -34.0, 106.0), "blade": (0.9, -0.2, 0.0), "foot_l": (6.0, 36.0, 0.0), "foot_r": (-4.0, 6.0, 12.0)},
        # THE STEP IT DID NOT MEAN TO TAKE.
        {"at": 0.8, "pelvis": (0.0, 40.0, -28.0), "hips_turn": 30.0, "chest_turn": 74.0, "lean": 40.0, **ARMS, "hand_r": (52.0, 66.0, 86.0),
         "hand_l": (54.0, 4.0, 96.0), "foot_l": (6.0, 36.0, 0.0), "foot_r": (-10.0, 62.0, 0.0)},
        {"at": 1.02, "pelvis": (0.0, 30.0, -20.0), "hips_turn": 10.0, "chest_turn": 20.0, "lean": 22.0, "foot_l": (6.0, 36.0, 0.0), "foot_r": (-10.0, 62.0, 0.0)},
        {"at": 1.2, "foot_l": (3.0, 18.0, 0.0), "foot_r": (-5.0, 30.0, 10.0)},
        {"at": 1.4, **NOTHING, **BARE},
    ]},
    # Unchained Fury: bent low with the arms pressed in, shaking, and torn apart. ITS MARK IS WHERE THE CHAIN BURSTS; the buff waits for none.
    "PM_Own_Fist_Bursts": {"seconds": 1.3, "strike": None, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.18, "pelvis": (0.0, -8.0, -34.0), "lean": 52.0, **ARMS, "hand_r": (12.0, 34.0, 92.0), "hand_l": (-12.0, 30.0, 84.0), "blade": (0.7, 0.4, 0.2),
         "foot_l": (4.0, 4.0, 0.0), "foot_r": (-4.0, -4.0, 0.0)},
        {"at": 0.25, "pelvis": (1.5, -8.0, -35.0), "hand_r": (9.0, 35.0, 93.0), "hand_l": (-9.0, 31.0, 85.0)},
        {"at": 0.32, "pelvis": (-1.5, -8.0, -34.0), "hand_r": (12.0, 34.0, 91.0), "hand_l": (-12.0, 30.0, 83.0)},
        {"at": 0.4, "pelvis": (0.0, -8.0, -36.0), "lean": 56.0, "hand_r": (6.0, 36.0, 92.0), "hand_l": (-6.0, 32.0, 84.0), "foot_l": (4.0, 4.0, 0.0), "foot_r": (-4.0, -4.0, 0.0)},
        {"at": 0.47, "foot_l": (9.0, 6.0, 5.0), "foot_r": (-9.0, -5.0, 5.0)},
        {"at": 0.54, **TORN_APART},
        {"at": 0.9, **TORN_APART, "pelvis": (0.0, 7.0, -20.0), "lean": -5.0},
        {"at": 1.12, "foot_l": (7.0, 4.0, 6.0), "foot_r": (-7.0, -3.0, 5.0)},
        {"at": 1.3, **NOTHING, **BARE},
    ]},
    # AND WHILE IT LASTS its basic attack: wide swinging blows that begin far out at the side, right and left in turn.
    "PM_Own_Fist_Swings_Right": {"seconds": 0.7, "strike": 0.24, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.12, "pelvis": (-4.0, -6.0, -14.0), "hips_turn": -26.0, "chest_turn": -70.0, "lean": 8.0, **ARMS, "hand_r": (-72.0, -26.0, 126.0),
         "hand_l": (12.0, 44.0, 110.0), "blade": (-0.9, -0.2, 0.1), "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.18, "foot_l": (4.0, 16.0, 8.0)},
        {"at": 0.24, "through": True, "pelvis": (0.0, 16.0, -18.0), "hips_turn": 10.0, "chest_turn": 26.0, "lean": 20.0, **ARMS, "hand_r": (-4.0, 82.0, 124.0),
         "hand_l": (54.0, 0.0, 112.0), "blade": (0.5, 0.8, 0.0), "foot_l": (6.0, 30.0, 0.0), "foot_r": (-2.0, 0.0, 0.0)},
        {"at": 0.36, "pelvis": (4.0, 16.0, -18.0), "hips_turn": 26.0, "chest_turn": 76.0, "lean": 20.0, **ARMS, "hand_r": (58.0, 40.0, 100.0),
         "hand_l": (62.0, -30.0, 118.0), "blade": (0.9, -0.1, -0.1), "foot_l": (6.0, 30.0, 0.0), "foot_r": (-2.0, 0.0, 0.0)},
        {"at": 0.54, "foot_l": (3.0, 14.0, 7.0)},
        {"at": 0.7, **NOTHING, **BARE},
    ]},
    "PM_Own_Fist_Swings_Left": {"seconds": 0.7, "strike": 0.24, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.12, "pelvis": (4.0, -6.0, -14.0), "hips_turn": 26.0, "chest_turn": 70.0, "lean": 8.0, **ARMS, "hand_l": (72.0, -26.0, 126.0),
         "hand_r": (-12.0, 44.0, 110.0), "blade": (0.5, 0.6, 0.3), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.18, "foot_r": (-4.0, 16.0, 8.0)},
        {"at": 0.24, "through": True, "pelvis": (0.0, 16.0, -18.0), "hips_turn": -10.0, "chest_turn": -26.0, "lean": 20.0, **ARMS, "hand_l": (4.0, 82.0, 124.0),
         "hand_r": (-54.0, 0.0, 112.0), "blade": (-0.5, 0.6, 0.1), "foot_r": (-6.0, 30.0, 0.0), "foot_l": (2.0, 0.0, 0.0)},
        {"at": 0.36, "pelvis": (-4.0, 16.0, -18.0), "hips_turn": -26.0, "chest_turn": -76.0, "lean": 20.0, **ARMS, "hand_l": (-58.0, 40.0, 100.0),
         "hand_r": (-62.0, -30.0, 118.0), "blade": (-0.6, -0.4, 0.1), "foot_r": (-6.0, 30.0, 0.0), "foot_l": (2.0, 0.0, 0.0)},
        {"at": 0.54, "foot_r": (-3.0, 14.0, 7.0)},
        {"at": 0.7, **NOTHING, **BARE},
    ]},
    # Bull Rush: THE WHOLE RUN, two short pounding steps, over and over (`Held`).
    "PM_Own_Fist_Pounds": {"seconds": 0.4, "strike": None, "comes_from_another": True, "goes_on": True, "lifts": 40.0, "keys": [
        {"at": 0.0, **NOTHING, **POUNDS, "foot_l": (6.0, 30.0, 0.0), "foot_r": (-6.0, -22.0, 12.0)},
        {"at": 0.1, "pelvis": (0.0, 4.0, -23.0), "hand_l": (44.0, 6.0, 42.0), "foot_l": (6.0, 2.0, 0.0), "foot_r": (-6.0, 8.0, 34.0)},
        {"at": 0.2, "pelvis": (0.0, 4.0, -33.0), "chest_turn": 44.0, "hand_l": (44.0, 6.0, 32.0), "foot_l": (6.0, -22.0, 12.0), "foot_r": (-6.0, 30.0, 0.0)},
        {"at": 0.3, "pelvis": (0.0, 4.0, -23.0), "hand_l": (44.0, 6.0, 42.0), "foot_l": (6.0, 8.0, 34.0), "foot_r": (-6.0, 2.0, 0.0)},
        {"at": 0.4, **NOTHING, **POUNDS, "foot_l": (6.0, 30.0, 0.0), "foot_r": (-6.0, -22.0, 12.0)},
    ]},
    # And as it ends: both arms shoved forward and apart.
    "PM_Own_Fist_Parts": {"seconds": 0.8, "strike": None, "comes_from_another": True, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **POUNDS, "foot_l": (6.0, 30.0, 0.0), "foot_r": (-6.0, -18.0, 0.0)},
        {"at": 0.08, "pelvis": (0.0, 6.0, -24.0), "hips_turn": 0.0, "chest_turn": 0.0, "lean": 24.0, **ARMS, "hand_r": (-14.0, 44.0, 116.0),
         "hand_l": (14.0, 44.0, 116.0), "blade": (0.0, 0.6, 0.8), "foot_l": (6.0, 30.0, 0.0), "foot_r": (-6.0, -18.0, 0.0)},
        {"at": 0.18, "pelvis": (0.0, 16.0, -20.0), "lean": 22.0, "hand_r": (-46.0, 76.0, 118.0), "hand_l": (46.0, 76.0, 118.0), "blade": (-0.5, 0.6, 0.6)},
        {"at": 0.4, "pelvis": (0.0, 14.0, -20.0), "lean": 18.0, "hand_r": (-62.0, 54.0, 112.0), "hand_l": (62.0, 54.0, 112.0), "foot_l": (6.0, 30.0, 0.0),
         "foot_r": (-6.0, -18.0, 0.0)},
        {"at": 0.6, "foot_l": (3.0, 14.0, 7.0), "foot_r": (-3.0, -8.0, 0.0)},
        {"at": 0.8, **NOTHING, **BARE},
    ]},
    # BACK FROM THE WALL, its skill enchantment: the body rolls off the wall over the shoulder that met it, half round, and is running the other way.
    # THE CHARACTER FACES THE NEW WAY ALREADY as this begins, so the body begins turned half round.
    "PM_Own_Fist_Rolls": {"seconds": 0.3, "strike": None, "comes_from_another": True, "goes_on": True, "lifts": 40.0, "keys": [
        {"at": 0.0, **NOTHING, **POUNDS, "foot_l": (6.0, 20.0, 0.0), "foot_r": (-6.0, -18.0, 0.0), "spins": -180.0},
        {"at": 0.08, "pelvis": (0.0, -6.0, -36.0), "hips_turn": 0.0, "chest_turn": 10.0, "lean": 24.0, "hand_r": (-10.0, 34.0, 100.0), "hand_l": (22.0, 30.0, 84.0),
         "foot_l": (6.0, 8.0, 0.0), "foot_r": (-6.0, -8.0, 10.0)},
        {"at": 0.2, "pelvis": (0.0, 0.0, -34.0), "chest_turn": 30.0, "lean": 40.0, "hand_l": (40.0, 14.0, 50.0), "foot_l": (6.0, 16.0, 12.0), "foot_r": (-6.0, -14.0, 0.0),
         "spins": 0.0},
        {"at": 0.3, **POUNDS, "foot_l": (6.0, 30.0, 0.0), "foot_r": (-6.0, -22.0, 12.0), "spins": 0.0},
    ]},
    # Bolas: whirled once and a half beside the hip, one long step, and let go sidearm.
    "PM_Own_Fist_Bolas": {"seconds": 1.1, "strike": 0.5, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.08, "chest_turn": -12.0, "lean": 4.0, **ARMS, "hand_r": (-50.0, 22.0, 104.0), "hand_l": (22.0, 34.0, 108.0), "blade": (-0.3, 0.8, 0.5)},
        {"at": 0.15, "hand_r": (-54.0, 6.0, 118.0), "blade": (-0.4, -0.1, 0.9)},
        {"at": 0.21, "hand_r": (-52.0, -10.0, 102.0), "blade": (-0.4, -0.9, 0.0)},
        {"at": 0.27, "chest_turn": -26.0, "hand_r": (-52.0, 8.0, 88.0), "blade": (-0.3, 0.2, -0.9), "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.36, "pelvis": (-6.0, -10.0, -18.0), "hips_turn": -34.0, "chest_turn": -78.0, "lean": 10.0, **ARMS, "hand_r": (-62.0, -36.0, 104.0),
         "hand_l": (4.0, 50.0, 118.0), "blade": (-0.6, -0.8, 0.0), "foot_l": (4.0, 14.0, 9.0)},
        {"at": 0.5, "through": True, "pelvis": (0.0, 24.0, -26.0), "hips_turn": 10.0, "chest_turn": 18.0, "lean": 22.0, **ARMS, "hand_r": (-22.0, 86.0, 100.0),
         "hand_l": (42.0, 4.0, 104.0), "blade": (0.1, 1.0, 0.0), "foot_l": (6.0, 52.0, 0.0), "foot_r": (-2.0, -2.0, 0.0)},
        {"at": 0.64, "pelvis": (2.0, 26.0, -26.0), "hips_turn": 26.0, "chest_turn": 62.0, "lean": 24.0, **ARMS, "hand_r": (42.0, 62.0, 112.0),
         "hand_l": (46.0, -20.0, 98.0), "blade": (0.9, 0.3, 0.1), "foot_l": (6.0, 52.0, 0.0), "foot_r": (-2.0, -2.0, 0.0)},
        {"at": 0.88, "foot_l": (3.0, 24.0, 8.0)},
        {"at": 1.1, **NOTHING, **BARE},
    ]},
}
