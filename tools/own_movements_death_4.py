"""The key poses of Death's Fist and Whip. As `own_movements_death.py`, which holds the Dagger, the Greataxe and the aura, and the two files after it; the
arithmetic and what each word means are in `own_movements.py`.

`docs/Skill_Looks.md`, section "Death", says for each skill what the body does; the first words over each clip are taken from there. The two basic attacks
have the punches and the cracks that every fist and whip has.
"""
from __future__ import annotations

from own_movements import NOTHING
from own_movements_demonic import ARMS, BARE
from own_movements_void import WHIP

#: Severing Rush: bent far forward, both open hands low at the sides, a little behind.
RUNS_LOW = {"pelvis": (0.0, 8.0, -26.0), "hips_turn": 0.0, "chest_turn": 0.0, "lean": 52.0, **ARMS, "hand_r": (-50.0, 6.0, 64.0), "hand_l": (50.0, 6.0, 64.0),
            "blade": (-0.5, 0.7, -0.5)}
#: Last Toll's end: on both knees, the rope pulled down to the floor before them.
ON_BOTH_KNEES = {"pelvis": (0.0, -8.0, -50.0), "hips_turn": 0.0, "chest_turn": 0.0, "lean": 34.0, **ARMS, "hand_r": (-10.0, 40.0, 34.0), "hand_l": (12.0, 34.0, 34.0),
                 "blade": (0.0, 0.8, -0.5)}
#: Soul Herd: the air. The whip trails behind.
TRAILS = {"pelvis": (0.0, 4.0, 4.0), "hips_turn": -14.0, "chest_turn": -34.0, "lean": 20.0, **ARMS, "hand_r": (-52.0, -34.0, 132.0), "hand_l": (22.0, 50.0, 120.0),
          "blade": (-0.2, -0.95, 0.1)}
#: And as it lands: crouched, the arm flung out ahead. THE LEAP ENDS IN THIS and the landing goes on from it.
CRACKS_FLAT = {"pelvis": (0.0, 2.0, -48.0), "hips_turn": 0.0, "chest_turn": 10.0, "lean": 36.0, **ARMS, "hand_r": (-10.0, 78.0, 62.0), "hand_l": (44.0, -4.0, 74.0),
               "blade": (0.0, 1.0, 0.0), "foot_l": (6.0, 24.0, 0.0), "foot_r": (-6.0, -20.0, 0.0)}

CLIPS = {
    # ------------------------------------------------------------------ THE FIST
    # Hemlock: crushes something between the palms, rubs it over the knuckles, and walks on. From the hips up only.
    "PM_Own_Fist_Crush": {"seconds": 1.2, "strike": 0.34, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.2, "chest_turn": 0.0, "lean": 2.0, **ARMS, "hand_r": (-22.0, 34.0, 120.0), "hand_l": (22.0, 34.0, 122.0), "blade": (0.2, 0.8, 0.5)},
        {"at": 0.34, "chest_turn": -4.0, "lean": 14.0, **ARMS, "hand_r": (-6.0, 34.0, 112.0), "hand_l": (7.0, 34.0, 116.0), "blade": (0.5, 0.8, 0.2)},
        {"at": 0.5, "chest_turn": 6.0, "lean": 15.0, **ARMS, "hand_r": (-2.0, 30.0, 108.0), "hand_l": (8.0, 38.0, 118.0), "blade": (0.6, 0.7, 0.1)},
        {"at": 0.64, "chest_turn": -8.0, "lean": 14.0, **ARMS, "hand_r": (-12.0, 40.0, 116.0), "hand_l": (3.0, 30.0, 110.0), "blade": (0.4, 0.9, 0.1)},
        {"at": 0.78, "chest_turn": 6.0, "lean": 13.0, **ARMS, "hand_r": (-3.0, 30.0, 108.0), "hand_l": (9.0, 39.0, 117.0), "blade": (0.6, 0.7, 0.1)},
        {"at": 0.92, "chest_turn": 0.0, "lean": 4.0, **ARMS, "hand_r": (-24.0, 34.0, 108.0), "hand_l": (24.0, 34.0, 108.0), "blade": (0.0, 1.0, 0.2)},
        {"at": 1.2, **NOTHING, **BARE},
    ]},
    # Gravetouch: steps close, lays the flat palm on the chest and leans the whole weight in. THE PALM COMES SLOWLY and then does not leave.
    "PM_Own_Fist_Lay": {"seconds": 1.2, "strike": 0.46, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.2, "pelvis": (-2.0, -6.0, -6.0), "hips_turn": -16.0, "chest_turn": -34.0, "lean": 0.0, **ARMS, "hand_r": (-38.0, -4.0, 126.0), "hand_l": (16.0, 36.0, 112.0),
         "blade": (-0.1, 0.5, 0.9), "foot_l": (0.0, 0.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.32, "foot_l": (3.0, 26.0, 8.0)},
        {"at": 0.4, "pelvis": (0.0, 18.0, -10.0), "hips_turn": 6.0, "chest_turn": 12.0, "lean": 10.0, **ARMS, "hand_r": (-4.0, 66.0, 134.0), "hand_l": (30.0, 12.0, 102.0),
         "blade": (0.0, 0.35, 0.95), "foot_l": (6.0, 46.0, 0.0)},
        {"at": 0.46, "pelvis": (0.0, 24.0, -14.0), "hips_turn": 14.0, "chest_turn": 30.0, "lean": 20.0, **ARMS, "hand_r": (0.0, 88.0, 132.0), "hand_l": (32.0, 4.0, 98.0),
         "blade": (0.0, 0.3, 0.95), "foot_l": (6.0, 46.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.72, "pelvis": (0.0, 32.0, -20.0), "hips_turn": 18.0, "chest_turn": 38.0, "lean": 30.0, **ARMS, "hand_r": (2.0, 94.0, 126.0), "hand_l": (32.0, 2.0, 96.0),
         "blade": (0.0, 0.3, 0.95), "foot_l": (6.0, 46.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.8, "pelvis": (0.0, 31.0, -19.0), "lean": 28.0, "hand_r": (1.0, 90.0, 126.0)},
        {"at": 1.0, "foot_l": (3.0, 22.0, 7.0)},
        {"at": 1.2, **NOTHING, **BARE},
    ]},
    # Quietus: draws the open hand slowly down before the face, as one closes a dead man's eyes, and shuts it hard.
    "PM_Own_Fist_Quiet": {"seconds": 1.5, "strike": 0.82, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.26, "pelvis": (0.0, 0.0, -2.0), "chest_turn": -6.0, "lean": -6.0, **ARMS, "hand_r": (-12.0, 44.0, 176.0), "hand_l": (30.0, 6.0, 92.0), "blade": (0.2, 0.2, 1.0)},
        {"at": 0.42, "pelvis": (0.0, 2.0, -3.0), "lean": -4.0, **ARMS, "hand_r": (-8.0, 48.0, 170.0), "hand_l": (30.0, 6.0, 92.0), "blade": (0.2, 0.2, 1.0)},
        {"at": 0.76, "pelvis": (0.0, 6.0, -10.0), "chest_turn": 2.0, "lean": 10.0, **ARMS, "hand_r": (-5.0, 50.0, 132.0), "hand_l": (32.0, 4.0, 90.0), "blade": (0.2, 0.4, 0.9)},
        {"at": 0.82, "pelvis": (0.0, 4.0, -16.0), "chest_turn": 6.0, "lean": 18.0, **ARMS, "hand_r": (-8.0, 40.0, 110.0), "hand_l": (34.0, 0.0, 90.0), "blade": (0.3, 1.0, 0.1)},
        {"at": 1.16, "pelvis": (0.0, 4.0, -16.0), "chest_turn": 6.0, "lean": 19.0, **ARMS, "hand_r": (-8.0, 40.0, 108.0), "hand_l": (34.0, 0.0, 90.0), "blade": (0.3, 1.0, 0.1)},
        {"at": 1.5, **NOTHING, **BARE},
    ]},
    # Severing Rush: runs bent far forward, both open hands low at the sides. THE WHOLE RUN, two strides, over and over (`Held`): its last pose is its first.
    "PM_Own_Fist_Sever": {"seconds": 0.4, "strike": None, "comes_from_another": True, "goes_on": True, "lifts": 40.0, "keys": [
        {"at": 0.0, **NOTHING, **RUNS_LOW, "chest_turn": -9.0, "foot_l": (0.0, 48.0, 4.0), "foot_r": (0.0, -42.0, 14.0)},
        {"at": 0.1, "pelvis": (0.0, 8.0, -30.0), "foot_l": (0.0, 4.0, 0.0), "foot_r": (0.0, 0.0, 30.0)},
        {"at": 0.2, "pelvis": (0.0, 8.0, -26.0), "chest_turn": 9.0, "foot_l": (0.0, -42.0, 14.0), "foot_r": (0.0, 48.0, 4.0)},
        {"at": 0.3, "pelvis": (0.0, 8.0, -30.0), "foot_l": (0.0, 0.0, 30.0), "foot_r": (0.0, 4.0, 0.0)},
        {"at": 0.4, **NOTHING, **RUNS_LOW, "chest_turn": -9.0, "foot_l": (0.0, 48.0, 4.0), "foot_r": (0.0, -42.0, 14.0)},
    ]},
    # AND CROSSES THEM AT THE END, dead still for a moment.
    "PM_Own_Fist_Sever_End": {"seconds": 0.8, "strike": 0.1, "comes_from_another": True, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **RUNS_LOW, "foot_l": (4.0, 30.0, 4.0), "foot_r": (-4.0, -26.0, 6.0)},
        {"at": 0.1, "pelvis": (0.0, 6.0, -30.0), "lean": 34.0, **ARMS, "hand_r": (20.0, 50.0, 104.0), "hand_l": (-20.0, 44.0, 98.0), "blade": (0.8, 0.4, 0.2),
         "foot_l": (5.0, 34.0, 0.0), "foot_r": (-5.0, -22.0, 0.0)},
        {"at": 0.36, "pelvis": (0.0, 6.0, -31.0), "lean": 33.0, **ARMS, "hand_r": (21.0, 48.0, 102.0), "hand_l": (-21.0, 42.0, 96.0), "blade": (0.8, 0.4, 0.2),
         "foot_l": (5.0, 34.0, 0.0), "foot_r": (-5.0, -22.0, 0.0)},
        {"at": 0.5, "pelvis": (0.0, 3.0, -16.0), "lean": 18.0, "foot_l": (3.0, 16.0, 7.0), "foot_r": (-5.0, -22.0, 0.0)},
        {"at": 0.62, "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.7, "foot_r": (-3.0, -10.0, 6.0)},
        {"at": 0.8, **NOTHING, **BARE},
    ]},
    # Nightshade: takes the vial from the belt and flicks it out underhand, from the wrist.
    "PM_Own_Fist_Flick": {"seconds": 0.8, "strike": 0.34, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.14, "pelvis": (0.0, -2.0, -5.0), "chest_turn": -18.0, "lean": 8.0, **ARMS, "hand_r": (-24.0, -2.0, 84.0), "hand_l": (24.0, 26.0, 104.0), "blade": (0.1, 0.3, -0.9)},
        {"at": 0.24, "pelvis": (-2.0, -6.0, -9.0), "hips_turn": -14.0, "chest_turn": -36.0, "lean": 8.0, **ARMS, "hand_r": (-36.0, -26.0, 82.0), "hand_l": (18.0, 38.0, 112.0),
         "blade": (-0.1, -0.5, -0.8), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.34, "pelvis": (0.0, 10.0, -10.0), "hips_turn": 8.0, "chest_turn": 18.0, "lean": 10.0, **ARMS, "hand_r": (-16.0, 74.0, 118.0), "hand_l": (36.0, 2.0, 104.0),
         "blade": (0.0, 0.8, 0.6)},
        {"at": 0.44, "pelvis": (0.0, 9.0, -9.0), "hips_turn": 8.0, "chest_turn": 18.0, "lean": 6.0, **ARMS, "hand_r": (-14.0, 70.0, 138.0), "hand_l": (36.0, 2.0, 104.0),
         "blade": (0.0, 0.4, 0.9)},
        {"at": 0.8, **NOTHING, **BARE},
    ]},

    # ------------------------------------------------------------------ THE WHIP
    # Death Grip: winds a rope round the free forearm and pulls the knot tight, walking. From the hips up only.
    "PM_Own_Whip_Knot": {"seconds": 1.2, "strike": 0.84, "keys": [
        {"at": 0.0, **NOTHING, **WHIP},
        {"at": 0.18, "chest_turn": 6.0, "lean": 10.0, **ARMS, "hand_r": (4.0, 38.0, 124.0), "hand_l": (14.0, 38.0, 108.0), "blade": (0.5, 0.7, 0.5)},
        {"at": 0.32, "chest_turn": 10.0, "lean": 12.0, **ARMS, "hand_r": (22.0, 44.0, 112.0), "hand_l": (13.0, 38.0, 109.0), "blade": (0.9, 0.3, 0.0)},
        {"at": 0.44, "chest_turn": 4.0, "lean": 12.0, **ARMS, "hand_r": (12.0, 28.0, 92.0), "hand_l": (14.0, 38.0, 108.0), "blade": (0.5, 0.4, -0.7)},
        {"at": 0.56, "chest_turn": 10.0, "lean": 12.0, **ARMS, "hand_r": (22.0, 42.0, 118.0), "hand_l": (14.0, 38.0, 110.0), "blade": (0.9, 0.3, 0.2)},
        {"at": 0.7, "chest_turn": 2.0, "lean": 10.0, **ARMS, "hand_r": (4.0, 34.0, 114.0), "hand_l": (16.0, 38.0, 110.0), "blade": (0.3, 0.8, 0.4)},
        # PULLED TIGHT: the hands jerk apart.
        {"at": 0.84, "chest_turn": -14.0, "lean": 2.0, **ARMS, "hand_r": (-38.0, 24.0, 118.0), "hand_l": (30.0, 40.0, 114.0), "blade": (-0.6, 0.7, 0.3)},
        {"at": 0.96, "chest_turn": -13.0, "lean": 2.0, **ARMS, "hand_r": (-37.0, 24.0, 117.0), "hand_l": (30.0, 40.0, 113.0), "blade": (-0.6, 0.7, 0.3)},
        {"at": 1.2, **NOTHING, **WHIP},
    ]},
    # Soul Lash: sweeps the lash slowly back, whips it forward underhand, and yanks with both hands and the back.
    "PM_Own_Whip_Rib": {"seconds": 1.2, "strike": 0.44, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **WHIP},
        {"at": 0.28, "pelvis": (-4.0, -12.0, -16.0), "hips_turn": -30.0, "chest_turn": -70.0, "lean": 12.0, **ARMS, "hand_r": (-46.0, -46.0, 82.0), "hand_l": (12.0, 46.0, 112.0),
         "blade": (-0.2, -1.0, -0.2), "foot_l": (0.0, 0.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.36, "foot_l": (4.0, 24.0, 8.0)},
        {"at": 0.44, "pelvis": (0.0, 20.0, -22.0), "hips_turn": 12.0, "chest_turn": 26.0, "lean": 22.0, **ARMS, "hand_r": (-8.0, 86.0, 104.0), "hand_l": (34.0, 10.0, 100.0),
         "blade": (0.0, 1.0, 0.05), "foot_l": (6.0, 42.0, 0.0)},
        {"at": 0.54, "pelvis": (0.0, 18.0, -22.0), "hips_turn": 10.0, "chest_turn": 20.0, "lean": 20.0, **ARMS, "hand_r": (-4.0, 80.0, 112.0), "hand_l": (6.0, 66.0, 108.0),
         "blade": (0.0, 1.0, 0.1), "foot_l": (6.0, 42.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        # THE YANK, with the whole back.
        {"at": 0.68, "pelvis": (0.0, -12.0, -26.0), "hips_turn": -10.0, "chest_turn": -26.0, "lean": -14.0, **ARMS, "hand_r": (-30.0, 14.0, 100.0), "hand_l": (-6.0, 24.0, 98.0),
         "blade": (0.0, 1.0, 0.1), "foot_l": (6.0, 42.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.86, "pelvis": (0.0, -12.0, -26.0), "lean": -13.0, "foot_l": (6.0, 42.0, 0.0)},
        {"at": 1.02, "foot_l": (3.0, 20.0, 7.0)},
        {"at": 1.2, **NOTHING, **WHIP},
    ]},
    # Last Toll: turns once on the toes, the whip whirled overhead, and drops to both knees; the noose shuts with them.
    "PM_Own_Whip_Toll": {"seconds": 1.7, "strike": 0.66, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **WHIP},
        {"at": 0.16, "pelvis": (-2.0, -4.0, -12.0), "hips_turn": -20.0, "chest_turn": -44.0, "lean": 6.0, **ARMS, "hand_r": (-52.0, -10.0, 140.0), "hand_l": (14.0, 36.0, 112.0),
         "blade": (-0.9, -0.3, 0.2), "spins": 0.0},
        {"at": 0.26, "pelvis": (0.0, 0.0, 6.0), "foot_l": (3.0, 6.0, 8.0), "foot_r": (-3.0, -6.0, 7.0)},
        {"at": 0.36, "pelvis": (0.0, 0.0, 7.0), "hips_turn": 0.0, "chest_turn": 0.0, "lean": -4.0, **ARMS, "hand_r": (-26.0, 24.0, 192.0), "hand_l": (48.0, 4.0, 122.0),
         "blade": (-0.5, 0.8, 0.2), "foot_l": (3.0, 6.0, 7.0), "foot_r": (-3.0, -6.0, 8.0)},
        {"at": 0.54, "pelvis": (0.0, 0.0, 4.0), "hips_turn": 4.0, "chest_turn": 8.0, "lean": 4.0, **ARMS, "hand_r": (-14.0, 44.0, 184.0), "hand_l": (24.0, 40.0, 150.0),
         "blade": (0.0, 1.0, 0.3), "foot_l": (4.0, 8.0, 7.0), "foot_r": (-4.0, -8.0, 7.0), "spins": 360.0},
        {"at": 0.66, **ON_BOTH_KNEES, "foot_l": (6.0, -14.0, 3.0), "foot_r": (-6.0, -18.0, 3.0), "spins": 360.0},
        {"at": 1.14, **ON_BOTH_KNEES, "lean": 37.0, "foot_l": (6.0, -14.0, 3.0), "foot_r": (-6.0, -18.0, 3.0), "spins": 360.0},
        {"at": 1.4, "pelvis": (0.0, -4.0, -26.0), "lean": 20.0, "hand_r": (-24.0, 28.0, 78.0), "hand_l": (22.0, 28.0, 80.0), "foot_l": (4.0, -4.0, 7.0), "foot_r": (-4.0, -10.0, 2.0)},
        {"at": 1.7, **NOTHING, **WHIP, "spins": 360.0},
    ]},
    # Soul Herd: leaps with the whip trailing.
    "PM_Own_Whip_Herd": {"seconds": 0.3, "strike": None, "goes_on": True, "lifts": 50.0, "lands_with": "PM_Own_Whip_Herd_End", "keys": [
        {"at": 0.0, **NOTHING, **WHIP},
        {"at": 0.08, "pelvis": (0.0, 2.0, 0.0), "hips_turn": -8.0, "chest_turn": -20.0, "lean": 16.0, **ARMS, "hand_r": (-46.0, -14.0, 116.0), "hand_l": (24.0, 42.0, 116.0),
         "blade": (-0.3, -0.7, 0.1), "foot_l": (0.0, 18.0, 22.0), "foot_r": (0.0, -24.0, 14.0)},
        {"at": 0.18, **TRAILS, "foot_l": (2.0, 26.0, 34.0), "foot_r": (-2.0, -30.0, 26.0)},
        {"at": 0.23, **TRAILS, "pelvis": (0.0, 4.0, -8.0), "foot_l": (4.0, 25.0, 16.0), "foot_r": (-4.0, -24.0, 18.0)},
        {"at": 0.3, **CRACKS_FLAT},
    ]},
    # AND LANDS CROUCHING and cracks it flat all round. THE CRACK IS THERE AS THE FEET ARE.
    "PM_Own_Whip_Herd_End": {"seconds": 1.0, "strike": 0.1, "comes_from_another": True, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **CRACKS_FLAT},
        {"at": 0.1, **CRACKS_FLAT},
        {"at": 0.24, "pelvis": (0.0, 0.0, -50.0), "hips_turn": 24.0, "chest_turn": 74.0, "lean": 32.0, **ARMS, "hand_r": (60.0, 26.0, 66.0), "hand_l": (44.0, -26.0, 78.0),
         "blade": (1.0, 0.1, 0.0), "foot_l": (6.0, 24.0, 0.0), "foot_r": (-6.0, -20.0, 0.0)},
        # AND HAULS THEM IN.
        {"at": 0.42, "pelvis": (0.0, -8.0, -42.0), "hips_turn": -4.0, "chest_turn": -10.0, "lean": 10.0, **ARMS, "hand_r": (-22.0, 26.0, 84.0), "hand_l": (8.0, 30.0, 84.0),
         "blade": (0.2, 0.9, 0.1), "foot_l": (6.0, 24.0, 0.0), "foot_r": (-6.0, -20.0, 0.0)},
        {"at": 0.62, "pelvis": (0.0, -4.0, -24.0), "lean": 10.0, "foot_l": (3.0, 12.0, 7.0), "foot_r": (-6.0, -20.0, 0.0)},
        {"at": 0.76, "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.86, "foot_r": (-3.0, -10.0, 6.0)},
        {"at": 1.0, **NOTHING, **WHIP},
    ]},
    # Gallows Chain: throws the chain sidearm, catches it in both hands and heaves once with the whole back.
    "PM_Own_Whip_Heave": {"seconds": 1.2, "strike": 0.32, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **WHIP},
        {"at": 0.18, "pelvis": (-5.0, -8.0, -16.0), "hips_turn": -30.0, "chest_turn": -72.0, "lean": 14.0, **ARMS, "hand_r": (-70.0, -16.0, 104.0), "hand_l": (8.0, 42.0, 114.0),
         "blade": (-0.9, -0.4, 0.0), "foot_l": (0.0, 0.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.25, "foot_l": (4.0, 22.0, 8.0)},
        {"at": 0.32, "through": True, "pelvis": (0.0, 16.0, -20.0), "hips_turn": 10.0, "chest_turn": 20.0, "lean": 20.0, **ARMS, "hand_r": (-12.0, 84.0, 116.0),
         "hand_l": (40.0, 4.0, 102.0), "blade": (0.0, 1.0, 0.0), "foot_l": (6.0, 38.0, 0.0)},
        {"at": 0.46, "pelvis": (0.0, 14.0, -20.0), "hips_turn": 8.0, "chest_turn": 14.0, "lean": 18.0, **ARMS, "hand_r": (-6.0, 74.0, 112.0), "hand_l": (6.0, 58.0, 108.0),
         "blade": (0.0, 1.0, 0.0), "foot_l": (6.0, 38.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.62, "pelvis": (0.0, -16.0, -32.0), "hips_turn": -12.0, "chest_turn": -30.0, "lean": -18.0, **ARMS, "hand_r": (-32.0, 10.0, 96.0), "hand_l": (-8.0, 20.0, 94.0),
         "blade": (0.0, 1.0, 0.1), "foot_l": (6.0, 38.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.84, "pelvis": (0.0, -16.0, -32.0), "lean": -17.0, "foot_l": (6.0, 38.0, 0.0)},
        {"at": 1.02, "foot_l": (3.0, 18.0, 7.0)},
        {"at": 1.2, **NOTHING, **WHIP},
    ]},
}
