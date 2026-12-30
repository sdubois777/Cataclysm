"""The key poses of Death's Staff and Sword. As `own_movements_death.py`, which holds the Dagger, the Greataxe and the aura, and
`own_movements_death_2.py`, which holds the Greatsword and the Wand; the arithmetic and what each word means are in `own_movements.py`.

`docs/Skill_Looks.md`, section "Death", says for each skill what the body does; the first words over each clip are taken from there.
"""
from __future__ import annotations

import math

from own_movements import CARRIED, HELD, NOTHING, between

ARMS = {"by_key_r": 1.0, "by_key_l": 1.0}
#: The staff is carried as every long weapon is. The left hand is on it above the right one.
AT_REST = {**NOTHING, **CARRIED, "shaft_at": 36.0}

#: Bone Choir: bent over the staff, which stands upright on the floor before the feet, both hands on it.
BOWED = {"pelvis": (0.0, -6.0, -20.0), "hips_turn": 0.0, "chest_turn": 2.0, "lean": 34.0, **HELD, "hand_r": (-4.0, 38.0, 92.0), "blade": (0.0, 0.04, 1.0),
         "shaft_at": 24.0}
#: And up again: the head back, the staff held high in one hand, the other hand open beside it, both arms spread.
SINGS = {"pelvis": (0.0, 2.0, -2.0), "hips_turn": 0.0, "chest_turn": 0.0, "lean": -18.0, **ARMS, "on_shaft": 0.0, "hand_r": (-46.0, 22.0, 176.0),
         "hand_l": (46.0, 22.0, 178.0), "blade": (-0.1, 0.05, 1.0)}
#: A sword at rest, near the standing pose's.
SWORD = {"hand_r": (-30.0, 4.0, 95.0), "hand_l": (25.0, 15.0, 100.0), "blade": (0.0, 0.9, 0.45)}
#: Wraithwalk: nothing holds the body up. The feet hang, the staff trails behind from one hand.
LIMP = {"pelvis": (0.0, -4.0, 8.0), "hips_turn": 0.0, "chest_turn": -8.0, "lean": 26.0, **ARMS, "on_shaft": 0.0, "hand_r": (-34.0, -18.0, 92.0), "hand_l": (30.0, -6.0, 78.0),
        "blade": (-0.1, -0.95, -0.1), "foot_l": (2.0, -22.0, 22.0), "foot_r": (-2.0, -34.0, 28.0)}
#: Pale Stride's end: the front foot has landed, the sword has come up from below.
CUT_UP = {"pelvis": (0.0, 26.0, -18.0), "hips_turn": 6.0, "chest_turn": 12.0, "lean": 6.0, **ARMS, "hand_r": (-6.0, 88.0, 122.0), "hand_l": (40.0, 4.0, 104.0),
          "blade": (0.0, 0.85, 0.5), "foot_l": (3.0, 62.0, 0.0), "foot_r": (0.0, -12.0, 0.0)}

CLIPS = {
    # ------------------------------------------------------------------ THE STAFF
    # Bone Choir: bows the head over the upright staff; lifts head and both arms as they rise. THE BURST IS AT THE DEEPEST OF THE BOW, and the arms go up with
    # the mages, who need a second to climb out.
    "PM_Own_Staff_Choir": {"seconds": 1.8, "strike": 0.56, "upright": True, "keys": [
        {"at": 0.0, **AT_REST},
        {"at": 0.22, "pelvis": (0.0, 0.0, -4.0), "chest_turn": 0.0, "lean": 4.0, **HELD, "hand_r": (-5.0, 38.0, 108.0), "blade": (0.0, 0.04, 1.0), "shaft_at": 24.0},
        {"at": 0.46, **BOWED, "lean": 30.0},
        {"at": 0.56, **BOWED},
        {"at": 0.72, **BOWED, "lean": 33.0},
        {"at": 1.08, **SINGS},
        {"at": 1.42, **SINGS, "lean": -15.0},
        {"at": 1.8, **AT_REST},
    ]},
    # Grasping Dead: sinks into the knees, the free hand to the floor, and rips it up with bent fingers. The arms shoot up as the hand does.
    "PM_Own_Staff_Grasp": {"seconds": 1.2, "strike": 0.5, "both_feet": True, "upright": True, "keys": [
        {"at": 0.0, **AT_REST},
        {"at": 0.16, "pelvis": (0.0, -4.0, -14.0), "chest_turn": 6.0, "lean": 14.0, **ARMS, "on_shaft": 0.0, "hand_r": (-34.0, 30.0, 110.0), "hand_l": (26.0, 34.0, 84.0),
         "blade": (-0.05, 0.05, 1.0), "foot_l": (0.0, 0.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.36, "pelvis": (0.0, -10.0, -48.0), "chest_turn": 18.0, "lean": 48.0, **ARMS, "on_shaft": 0.0, "hand_r": (-36.0, 34.0, 88.0), "hand_l": (12.0, 48.0, 8.0),
         "blade": (-0.05, 0.05, 1.0)},
        {"at": 0.44, "pelvis": (0.0, -10.0, -49.0), "lean": 49.0, "hand_l": (12.0, 44.0, 7.0), "hand_r": (-36.0, 34.0, 88.0), "blade": (-0.05, 0.05, 1.0)},
        {"at": 0.5, "pelvis": (0.0, -8.0, -44.0), "chest_turn": 14.0, "lean": 40.0, "hand_l": (14.0, 46.0, 30.0), "hand_r": (-36.0, 34.0, 90.0)},
        {"at": 0.66, "pelvis": (0.0, -4.0, -22.0), "chest_turn": 8.0, "lean": 8.0, **ARMS, "hand_l": (18.0, 48.0, 112.0), "hand_r": (-34.0, 32.0, 106.0),
         "blade": (-0.05, 0.05, 1.0)},
        {"at": 0.92, "pelvis": (0.0, -4.0, -18.0), "chest_turn": 8.0, "lean": 6.0, **ARMS, "hand_l": (18.0, 46.0, 116.0), "hand_r": (-34.0, 32.0, 106.0),
         "blade": (-0.05, 0.05, 1.0), "foot_l": (0.0, 0.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 1.2, **AT_REST},
    ]},
    # Marrow Lance: sets the staff slanting into the ground and shoves with the shoulder and the back leg.
    "PM_Own_Staff_Shove": {"seconds": 1.4, "strike": 0.56, "both_feet": True, "keys": [
        {"at": 0.0, **AT_REST},
        {"at": 0.12, "foot_l": (2.0, 12.0, 7.0)},
        # THE STAFF'S HEAD IS IN THE FLOOR AHEAD, its butt at the shoulder.
        {"at": 0.28, "pelvis": (0.0, -2.0, -22.0), "hips_turn": -12.0, "chest_turn": -22.0, "lean": 22.0, **HELD, "hand_r": (-22.0, 26.0, 104.0), "shaft_at": 24.0,
         "blade": (0.1, 0.72, -0.72), "foot_l": (4.0, 26.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.36, "foot_r": (-3.0, -14.0, 6.0)},
        {"at": 0.46, "pelvis": (0.0, -10.0, -30.0), "hips_turn": -14.0, "chest_turn": -26.0, "lean": 24.0, **HELD, "hand_r": (-22.0, 22.0, 93.0), "shaft_at": 24.0,
         "blade": (0.1, 0.74, -0.7), "foot_l": (4.0, 26.0, 0.0), "foot_r": (-6.0, -30.0, 0.0)},
        {"at": 0.56, "pelvis": (0.0, 14.0, -30.0), "hips_turn": -6.0, "chest_turn": -12.0, "lean": 42.0, **HELD, "hand_r": (-12.0, 44.0, 82.0), "shaft_at": 24.0,
         "blade": (0.08, 0.8, -0.62)},
        # AND KEEPS SHOVING for as long as the bones run.
        {"at": 0.86, "pelvis": (0.0, 18.0, -31.0), "hips_turn": -4.0, "chest_turn": -10.0, "lean": 45.0, **HELD, "hand_r": (-12.0, 47.0, 80.0), "shaft_at": 24.0,
         "blade": (0.08, 0.8, -0.62), "foot_l": (4.0, 26.0, 0.0), "foot_r": (-6.0, -30.0, 0.0)},
        {"at": 1.0, "foot_r": (-3.0, -14.0, 7.0), "foot_l": (4.0, 26.0, 0.0)},
        {"at": 1.12, "pelvis": (0.0, 6.0, -10.0), "lean": 10.0, **HELD, "hand_r": (-24.0, 28.0, 104.0), "shaft_at": 34.0, "blade": (0.1, 0.8, 0.2),
         "foot_r": (0.0, 0.0, 0.0), "foot_l": (4.0, 26.0, 0.0)},
        {"at": 1.26, "foot_l": (2.0, 12.0, 7.0)},
        {"at": 1.4, **AT_REST},
    ]},
    # Wraithwalk: goes limp, all at once.
    "PM_Own_Staff_Limp": {"seconds": 4 / 30, "strike": None, "goes_on": True, "upright": True, "lifts": 30.0, "keys": [
        {"at": 0.0, **AT_REST},
        {"at": 4 / 30, **LIMP},
    ]},
    # AND DRIFTS, the feet hanging and swaying, for as long as it goes (`Held`).
    "PM_Own_Staff_Drift": {"seconds": 1.0, "strike": None, "comes_from_another": True, "goes_on": True, "upright": True, "lifts": 34.0, "keys": [
        {"at": 0.0, **NOTHING, **LIMP},
        {"at": 0.25, **LIMP, "chest_turn": -14.0, "foot_l": (4.0, -28.0, 25.0), "foot_r": (0.0, -30.0, 25.0), "hand_l": (34.0, -10.0, 80.0)},
        {"at": 0.5, **LIMP, "pelvis": (0.0, -4.0, 12.0), "chest_turn": -6.0},
        {"at": 0.75, **LIMP, "chest_turn": -2.0, "foot_l": (0.0, -20.0, 20.0), "foot_r": (-4.0, -38.0, 30.0), "hand_l": (28.0, -2.0, 77.0)},
        {"at": 1.0, **NOTHING, **LIMP},
    ]},
    # AND LANDS WITH A STUMBLE: one foot catches the weight too late, the other has to come after.
    "PM_Own_Staff_Stumble": {"seconds": 0.9, "strike": None, "comes_from_another": True, "both_feet": True, "upright": True, "lifts": 30.0, "keys": [
        {"at": 0.0, **NOTHING, **LIMP},
        {"at": 0.12, "pelvis": (4.0, 14.0, -26.0), "chest_turn": 20.0, "lean": 40.0, **ARMS, "on_shaft": 0.0, "hand_r": (-44.0, -6.0, 96.0), "hand_l": (40.0, 34.0, 84.0),
         "blade": (-0.3, -0.7, 0.2), "foot_l": (6.0, 30.0, 0.0), "foot_r": (-2.0, -26.0, 12.0)},
        {"at": 0.3, "pelvis": (-2.0, 26.0, -20.0), "chest_turn": -10.0, "lean": 26.0, **ARMS, "on_shaft": 0.0, "hand_r": (-40.0, 26.0, 108.0), "hand_l": (42.0, 20.0, 96.0),
         "blade": (-0.1, 0.1, 0.95), "foot_l": (6.0, 30.0, 0.0), "foot_r": (-8.0, 44.0, 0.0)},
        {"at": 0.46, "pelvis": (0.0, 24.0, -14.0), "lean": 12.0, "foot_l": (6.0, 30.0, 0.0), "foot_r": (-8.0, 44.0, 0.0), "hand_r": (-34.0, 30.0, 108.0),
         "blade": (-0.05, 0.1, 1.0)},
        {"at": 0.6, "foot_r": (-4.0, 20.0, 7.0), "foot_l": (6.0, 30.0, 0.0)},
        {"at": 0.7, "foot_r": (0.0, 0.0, 0.0), "foot_l": (6.0, 30.0, 0.0)},
        {"at": 0.8, "foot_l": (3.0, 14.0, 6.0)},
        {"at": 0.9, **AT_REST},
    ]},
    # Grave Mouth: pushes the staff in like a spade, one foot on it, and levers the ground open.
    "PM_Own_Staff_Spade": {"seconds": 1.5, "strike": 0.7, "both_feet": True, "lifts": 36.0, "upright": True, "keys": [
        {"at": 0.0, **AT_REST},
        {"at": 0.2, "pelvis": (0.0, 0.0, -2.0), "chest_turn": 4.0, "lean": 6.0, **HELD, "hand_r": (-8.0, 34.0, 128.0), "shaft_at": -24.0, "blade": (0.0, 0.2, -1.0),
         "foot_r": (0.0, 0.0, 0.0), "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.32, "foot_r": (4.0, 26.0, 34.0), "pelvis": (2.0, 0.0, -2.0), "lean": 10.0, **HELD, "hand_r": (-8.0, 34.0, 124.0), "shaft_at": -24.0, "blade": (0.0, 0.2, -1.0)},
        # THE FOOT PRESSES IT IN,
        {"at": 0.48, "pelvis": (2.0, 10.0, -14.0), "lean": 26.0, **HELD, "hand_r": (-8.0, 40.0, 100.0), "shaft_at": -24.0, "blade": (0.0, 0.2, -1.0), "foot_r": (4.0, 28.0, 12.0)},
        {"at": 0.58, "pelvis": (2.0, 8.0, -14.0), "lean": 24.0, **HELD, "hand_r": (-8.0, 38.0, 100.0), "shaft_at": -24.0, "blade": (0.0, 0.2, -1.0), "foot_r": (4.0, 28.0, 12.0)},
        # AND BOTH ARMS PULL IT BACK AND DOWN.
        {"at": 0.7, "pelvis": (0.0, -8.0, -24.0), "chest_turn": 0.0, "lean": 2.0, **HELD, "hand_r": (-8.0, 24.0, 82.0), "shaft_at": -24.0, "blade": (0.0, 0.75, -0.7),
         "foot_r": (4.0, 28.0, 10.0)},
        {"at": 0.98, "pelvis": (0.0, -10.0, -26.0), "chest_turn": 0.0, "lean": 0.0, **HELD, "hand_r": (-8.0, 22.0, 78.0), "shaft_at": -24.0, "blade": (0.0, 0.8, -0.62),
         "foot_r": (4.0, 28.0, 10.0)},
        {"at": 1.16, "pelvis": (0.0, 0.0, -8.0), "lean": 4.0, **HELD, "hand_r": (-18.0, 26.0, 104.0), "shaft_at": -20.0, "blade": (0.0, 0.8, 0.1), "foot_r": (2.0, 14.0, 12.0)},
        {"at": 1.3, "foot_r": (0.0, 0.0, 0.0)},
        {"at": 1.5, **AT_REST},
    ]},
    # ------------------------------------------------------------------ THE SWORD
    # Cold Blood: grips the blade with the bare hand, once and hard, and walks on. From the hips up only.
    "PM_Own_Sword_Grip": {"seconds": 0.8, "strike": None, "keys": [
        {"at": 0.0, **NOTHING, **SWORD},
        {"at": 0.18, "pelvis": (0.0, 0.0, -2.0), "chest_turn": 6.0, "lean": 6.0, **ARMS, "hand_r": (-20.0, 34.0, 112.0), "hand_l": (12.0, 44.0, 122.0), "blade": (0.85, 0.3, 0.3)},
        {"at": 0.3, "pelvis": (0.0, 0.0, -4.0), "chest_turn": 2.0, "lean": 12.0, **ARMS, "hand_r": (-20.0, 32.0, 108.0), "hand_l": (6.0, 42.0, 118.0), "blade": (0.85, 0.3, 0.3)},
        {"at": 0.46, "pelvis": (0.0, 0.0, -4.0), "chest_turn": -2.0, "lean": 10.0, **ARMS, "hand_r": (-24.0, 32.0, 108.0), "hand_l": (6.0, 42.0, 118.0), "blade": (0.85, 0.3, 0.3)},
        # AND PULLS THE HAND OFF IT.
        {"at": 0.58, "chest_turn": 14.0, "lean": 2.0, **ARMS, "hand_r": (-24.0, 34.0, 110.0), "hand_l": (40.0, 26.0, 100.0), "blade": (0.4, 0.8, 0.4)},
        {"at": 0.8, **NOTHING, **SWORD},
    ]},
    # Mercy Stroke: stretches the free hand toward the enemy to measure, lifts the sword high, lets it fall.
    "PM_Own_Sword_Mercy": {"seconds": 1.6, "strike": 0.86, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **SWORD},
        {"at": 0.22, "pelvis": (0.0, 0.0, -4.0), "hips_turn": -20.0, "chest_turn": -46.0, "lean": 2.0, **ARMS, "hand_l": (-6.0, 66.0, 136.0), "hand_r": (-40.0, -8.0, 100.0),
         "blade": (-0.5, -0.5, -0.5), "foot_l": (0.0, 0.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        # IT MEASURES, and nothing moves.
        {"at": 0.4, "pelvis": (0.0, 0.0, -4.0), "hips_turn": -20.0, "chest_turn": -46.0, "lean": 2.0, **ARMS, "hand_l": (-6.0, 67.0, 137.0), "hand_r": (-40.0, -8.0, 101.0),
         "blade": (-0.5, -0.5, -0.5)},
        {"at": 0.62, "pelvis": (0.0, -3.0, 0.0), "hips_turn": -14.0, "chest_turn": -34.0, "lean": -8.0, **ARMS, "hand_l": (4.0, 58.0, 130.0), "hand_r": (-28.0, 4.0, 190.0),
         "blade": (-0.1, -0.35, 0.95)},
        {"at": 0.74, "pelvis": (0.0, -3.0, 0.0), "hips_turn": -14.0, "chest_turn": -34.0, "lean": -9.0, **ARMS, "hand_l": (8.0, 52.0, 126.0), "hand_r": (-28.0, 2.0, 192.0),
         "blade": (-0.1, -0.4, 0.92), "foot_l": (2.0, 10.0, 6.0)},
        {"at": 0.86, "through": True, "pelvis": (0.0, 12.0, -20.0), "hips_turn": 4.0, "chest_turn": 14.0, "lean": 24.0, **ARMS, "hand_l": (36.0, 0.0, 100.0),
         "hand_r": (-4.0, 74.0, 106.0), "blade": (0.1, 1.0, -0.1), "foot_l": (4.0, 26.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.96, "pelvis": (0.0, 13.0, -26.0), "hips_turn": 10.0, "chest_turn": 26.0, "lean": 34.0, **ARMS, "hand_l": (40.0, -8.0, 96.0), "hand_r": (10.0, 62.0, 62.0),
         "blade": (0.3, 0.85, -0.45)},
        # AND STAYS THERE, bent over it.
        {"at": 1.24, "pelvis": (0.0, 13.0, -25.0), "hips_turn": 10.0, "chest_turn": 26.0, "lean": 33.0, **ARMS, "hand_l": (40.0, -8.0, 96.0), "hand_r": (10.0, 62.0, 63.0),
         "blade": (0.3, 0.85, -0.42), "foot_l": (4.0, 26.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 1.42, "foot_l": (2.0, 12.0, 6.0)},
        {"at": 1.6, **NOTHING, **SWORD},
    ]},
    # AND WHEN A MINION DEALS IT the user only points the sword at the one that is to die.
    "PM_Own_Sword_Points": {"seconds": 1.0, "strike": 0.34, "keys": [
        {"at": 0.0, **NOTHING, **SWORD},
        {"at": 0.18, "pelvis": (0.0, -2.0, -2.0), "chest_turn": -18.0, "lean": -4.0, **ARMS, "hand_r": (-34.0, 22.0, 140.0), "hand_l": (24.0, 6.0, 98.0), "blade": (0.0, 0.5, 0.9)},
        {"at": 0.34, "pelvis": (0.0, 3.0, -4.0), "chest_turn": 22.0, "lean": 2.0, **ARMS, "hand_r": (-14.0, 74.0, 136.0), "hand_l": (28.0, -14.0, 96.0), "blade": (0.0, 1.0, 0.0)},
        {"at": 0.7, "pelvis": (0.0, 3.0, -4.0), "chest_turn": 22.0, "lean": 2.0, **ARMS, "hand_r": (-14.0, 74.0, 135.0), "hand_l": (28.0, -14.0, 96.0), "blade": (0.0, 1.0, 0.0)},
        {"at": 1.0, **NOTHING, **SWORD},
    ]},
    # Danse Macabre: arrives turning, cuts from behind, throws the free hand out for the next turn. ONE ARRIVAL EACH, a third of a second.
    "PM_Own_Sword_Dance_Right": {"seconds": 12 / 30, "strike": 0.08, "comes_from_another": True, "goes_on": True, "keys": [
        {"at": 0.0, **NOTHING, "pelvis": (0.0, 0.0, -8.0), "hips_turn": -34.0, "chest_turn": -70.0, "lean": 4.0, **ARMS, "hand_r": (-52.0, 6.0, 128.0),
         "hand_l": (34.0, 42.0, 138.0), "blade": (-0.8, 0.2, 0.3)},
        {"at": 0.08, "through": True, "pelvis": (0.0, 6.0, -12.0), "hips_turn": 0.0, "chest_turn": 6.0, "lean": 8.0, **ARMS, "hand_r": (-4.0, 74.0, 122.0),
         "hand_l": (40.0, 16.0, 118.0), "blade": (0.0, 1.0, 0.0)},
        {"at": 0.18, "pelvis": (0.0, 4.0, -6.0), "hips_turn": 26.0, "chest_turn": 60.0, "lean": -4.0, **ARMS, "hand_r": (44.0, 46.0, 110.0), "hand_l": (54.0, -34.0, 132.0),
         "blade": (0.9, 0.2, -0.1)},
        {"at": 12 / 30, "pelvis": (0.0, 0.0, -4.0), "hips_turn": 34.0, "chest_turn": 72.0, "lean": -6.0, **ARMS, "hand_r": (40.0, 36.0, 112.0), "hand_l": (44.0, -50.0, 140.0),
         "blade": (0.9, -0.1, 0.1)},
    ]},
    "PM_Own_Sword_Dance_Left": {"seconds": 12 / 30, "strike": 0.08, "comes_from_another": True, "goes_on": True, "keys": [
        {"at": 0.0, **NOTHING, "pelvis": (0.0, 0.0, -8.0), "hips_turn": 34.0, "chest_turn": 72.0, "lean": 4.0, **ARMS, "hand_r": (40.0, 36.0, 124.0), "hand_l": (44.0, -50.0, 140.0),
         "blade": (0.9, -0.1, 0.2)},
        {"at": 0.08, "through": True, "pelvis": (0.0, 6.0, -12.0), "hips_turn": 0.0, "chest_turn": -2.0, "lean": 8.0, **ARMS, "hand_r": (-8.0, 74.0, 120.0),
         "hand_l": (38.0, 6.0, 118.0), "blade": (0.0, 1.0, 0.0)},
        {"at": 0.18, "pelvis": (0.0, 4.0, -6.0), "hips_turn": -26.0, "chest_turn": -56.0, "lean": -4.0, **ARMS, "hand_r": (-62.0, 14.0, 116.0), "hand_l": (38.0, 42.0, 134.0),
         "blade": (-0.9, 0.2, 0.0)},
        {"at": 12 / 30, "pelvis": (0.0, 0.0, -4.0), "hips_turn": -34.0, "chest_turn": -70.0, "lean": -6.0, **ARMS, "hand_r": (-56.0, 2.0, 118.0), "hand_l": (34.0, 42.0, 138.0),
         "blade": (-0.8, -0.2, 0.2)},
    ]},
    # Pale Stride: one long stride. Pushes off, glides upright.
    "PM_Own_Sword_Glide": {"seconds": 0.3, "strike": None, "goes_on": True, "drags": True, "lifts": 24.0, "lands_with": "PM_Own_Sword_Cut_Up", "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **SWORD},
        {"at": 0.1, "pelvis": (0.0, 6.0, -8.0), "hips_turn": -10.0, "chest_turn": -26.0, "lean": 4.0, **ARMS, "hand_r": (-38.0, -14.0, 88.0), "hand_l": (22.0, 32.0, 106.0),
         "blade": (-0.2, -0.6, -0.5), "foot_l": (2.0, 40.0, 12.0), "foot_r": (0.0, -40.0, 14.0)},
        {"at": 0.2, "pelvis": (0.0, 10.0, -8.0), "hips_turn": -12.0, "chest_turn": -34.0, "lean": 0.0, **ARMS, "hand_r": (-40.0, -18.0, 84.0), "hand_l": (22.0, 34.0, 106.0),
         "blade": (-0.2, -0.5, -0.7), "foot_l": (3.0, 60.0, 10.0), "foot_r": (0.0, -46.0, 16.0)},
        {"at": 0.3, **CUT_UP},
    ]},
    # AND CUTS UPWARD AS THE FRONT FOOT LANDS.
    "PM_Own_Sword_Cut_Up": {"seconds": 0.9, "strike": 0.1, "comes_from_another": True, "both_feet": True, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, "pelvis": (0.0, 16.0, -18.0), "hips_turn": -8.0, "chest_turn": -20.0, "lean": 8.0, **ARMS, "hand_r": (-32.0, 30.0, 70.0), "hand_l": (28.0, 24.0, 104.0),
         "blade": (-0.1, 0.7, -0.7), "foot_l": (3.0, 62.0, 3.0), "foot_r": (0.0, -12.0, 4.0)},
        {"at": 0.1, **CUT_UP},
        {"at": 0.2, "pelvis": (0.0, 26.0, -12.0), "hips_turn": 10.0, "chest_turn": 26.0, "lean": -6.0, **ARMS, "hand_r": (6.0, 60.0, 178.0), "hand_l": (42.0, -4.0, 104.0),
         "blade": (0.15, 0.3, 0.95)},
        {"at": 0.42, "pelvis": (0.0, 25.0, -12.0), "hips_turn": 10.0, "chest_turn": 26.0, "lean": -5.0, **ARMS, "hand_r": (6.0, 58.0, 176.0), "hand_l": (42.0, -4.0, 104.0),
         "blade": (0.15, 0.3, 0.95), "foot_l": (3.0, 62.0, 0.0), "foot_r": (0.0, -12.0, 0.0)},
        {"at": 0.54, "foot_r": (0.0, 14.0, 8.0), "foot_l": (3.0, 62.0, 0.0)},
        {"at": 0.64, "foot_r": (0.0, 40.0, 0.0), "foot_l": (3.0, 62.0, 0.0)},
        {"at": 0.74, "foot_l": (2.0, 30.0, 7.0), "foot_r": (0.0, 40.0, 0.0)},
        {"at": 0.82, "foot_l": (0.0, 0.0, 0.0), "foot_r": (0.0, 18.0, 6.0)},
        {"at": 0.9, **NOTHING, **SWORD},
    ]},
    # Death Warrant: scratches one line into the floor with the sword's point, the head toward the enemy.
    "PM_Own_Sword_Scratch": {"seconds": 1.1, "strike": 0.5, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **SWORD},
        {"at": 0.12, "foot_l": (2.0, 9.0, 6.0)},
        {"at": 0.24, "pelvis": (0.0, 4.0, -22.0), "hips_turn": 8.0, "chest_turn": 26.0, "lean": 18.0, **ARMS, "hand_r": (6.0, 52.0, 68.0), "hand_l": (40.0, -4.0, 92.0),
         "blade": (0.3, 0.55, -0.8), "foot_l": (4.0, 20.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.5, "pelvis": (-2.0, 2.0, -24.0), "hips_turn": -10.0, "chest_turn": -30.0, "lean": 18.0, **ARMS, "hand_r": (-48.0, 36.0, 68.0), "hand_l": (28.0, 22.0, 96.0),
         "blade": (-0.35, 0.55, -0.8)},
        {"at": 0.62, "pelvis": (-2.0, 2.0, -16.0), "hips_turn": -10.0, "chest_turn": -34.0, "lean": 6.0, **ARMS, "hand_r": (-56.0, 24.0, 92.0), "hand_l": (26.0, 24.0, 98.0),
         "blade": (-0.6, 0.5, -0.3), "foot_l": (4.0, 20.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.82, "pelvis": (-1.0, 2.0, -12.0), "chest_turn": -28.0, "lean": 4.0, "hand_r": (-52.0, 22.0, 94.0), "blade": (-0.5, 0.6, -0.2), "foot_l": (4.0, 20.0, 0.0)},
        {"at": 0.96, "foot_l": (2.0, 9.0, 6.0)},
        {"at": 1.1, **NOTHING, **SWORD},
    ]},
}

#: THE TALL SKELETON THAT LEADS THE USER through Danse Macabre: so many times as tall, as `FCataclysmDeathBones::Taller` draws it, so every place in its clip is that
#: much smaller. IT WHIRLS ROUND THE USER with the hand it holds, and its own arm is so far away.
TALLER, ARM_CM, PER_SECOND = 1.15, 42.0, 60


def partner():
    """The keys of its clip, one for each picture: the user's cut from the right and then the one from the left, with its right hand at the user's left one."""
    cuts = [CLIPS[f"PM_Own_Sword_Dance_{side}"] for side in ("Right", "Left")]
    long = round(cuts[0]["seconds"] * PER_SECOND)

    def held(frame):
        """Where the user's free hand is, and where the skeleton stands."""
        cut, at = cuts[min(frame // long, 1)], frame if frame < 2 * long else frame - 1e-6
        x, y, z = between(cut["keys"], "hand_l", (at - long * min(frame // long, 1)) / PER_SECOND)
        out = math.hypot(x, y)
        return (x, y, z), out, (x * (1 + ARM_CM / out), y * (1 + ARM_CM / out))

    keys = []
    for frame in range(2 * long + 1):
        (x, y, z), _, stands = held(frame)
        (_, _, before), (_, _, then) = held(max(frame - 1, 0)), held(min(frame + 1, 2 * long))
        # IT FACES THE USER. What trails is said in its own directions: +X to its left, +Y before it.
        faces = math.atan2(-x, -y)
        went = [(b - a) * PER_SECOND / 2 / TALLER for a, b in zip(before, then, strict=True)]
        beside = went[0] * math.cos(faces) - went[1] * math.sin(faces)
        # ITS FEET ARE OFF THE FLOOR and lag behind the way it goes, so they glide nowhere.
        lags = max(-24.0, min(24.0, -0.05 * beside))
        turns = 360.0 / math.tau * faces
        keys.append({"at": frame / PER_SECOND, **NOTHING, **ARMS, "pelvis": (0.25 * lags, -2.0, 7.0), "hips_turn": 14.0, "chest_turn": 38.0, "lean": 3.0,
                     "hand_r": (0.0, ARM_CM / TALLER, z / TALLER), "hand_l": (54.0 + 0.3 * lags, -16.0, 134.0), "blade": (0.0, 1.0, 0.2),
                     "foot_l": (2.0 + lags, -10.0, 13.0), "foot_r": (-2.0 + 1.2 * lags, -22.0, 20.0),
                     # A TURN THAT DOES NOT JUMP by a whole one between two pictures.
                     "spins": turns if turns > 0.0 else turns + 360.0, "stands": (stands[0] / TALLER, stands[1] / TALLER, 0.0)})
    return {"seconds": 2 * long / PER_SECOND, "strike": None, "comes_from_another": True, "goes_on": True, "lifts": 30.0, "both_feet": True, "upright": True, "keys": keys}


CLIPS["PM_Own_Sword_Partner"] = partner()
