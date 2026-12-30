"""The key poses of Death's Spear and Crossbow, the last two weapons. As `own_movements_death.py` and the three files after it; the arithmetic and what each
word means are in `own_movements.py`.

`docs/Skill_Looks.md`, section "Death", says for each skill what the body does; the first words over each clip are taken from there. The spear's basic attack
has the two thrusts that every spear has, and a spear swung all round has the greatsword's.
"""
from __future__ import annotations

from own_movements import NOTHING
from own_movements_demonic import ARMS, BARE, BOTH, LONG

#: Pale Rider: bent low over the horse's neck, the knees drawn up at its sides, the spear level under the arm. THE HORSE'S BACK IS 149 cm over the floor.
SITS = {"pelvis": (0.0, -2.0, 57.0), "hips_turn": 0.0, "chest_turn": -14.0, "lean": 46.0, **ARMS, "on_shaft": 0.0, "hand_r": (-34.0, 10.0, 159.0), "hand_l": (8.0, 54.0, 167.0),
        "blade": (0.1, 1.0, -0.06), "foot_l": (35.0, -6.0, 86.0), "foot_r": (-35.0, -6.0, 86.0)}
#: Pale Vault: the spear stabbed down before the feet. THE LEAP ENDS IN THIS and the landing goes on from it.
STABBED = {"pelvis": (0.0, 6.0, -40.0), "hips_turn": 10.0, "chest_turn": 20.0, "lean": 40.0, **BOTH, "on_shaft": 1.0, "hand_r": (-4.0, 46.0, 100.0), "blade": (0.05, 0.3, -1.0),
           "shaft_at": 28.0, "foot_l": (8.0, 30.0, 0.0), "foot_r": (-10.0, -20.0, 0.0)}
#: Coffin Nail: on the right knee, the crossbow laid over the left forearm.
KNEELS = {"pelvis": (0.0, -6.0, -46.0), "hips_turn": -14.0, "chest_turn": -34.0, "lean": 10.0, **ARMS, "hand_r": (-10.0, 36.0, 98.0), "hand_l": (8.0, 46.0, 90.0),
          "blade": (0.0, 1.0, 0.0), "foot_l": (6.0, 26.0, 0.0), "foot_r": (-8.0, -34.0, 6.0)}
#: None Spared: the feet stand still and wide, and only what is over the hips goes round.
STANDS_WIDE = {"pelvis": (0.0, 0.0, -16.0), "lean": 4.0, **ARMS, "foot_l": (12.0, 12.0, 0.0), "foot_r": (-12.0, -10.0, 0.0)}
#: Parting Shot: low and wide on landing, the shot from the hip.
FROM_THE_HIP = {"pelvis": (0.0, -6.0, -38.0), "hips_turn": -10.0, "chest_turn": -22.0, "lean": 20.0, **ARMS, "hand_r": (-24.0, 30.0, 82.0), "hand_l": (46.0, 6.0, 74.0),
                "blade": (0.05, 1.0, -0.04), "foot_l": (18.0, 26.0, 0.0), "foot_r": (-16.0, -26.0, 0.0)}

CLIPS = {
    # ------------------------------------------------------------------ THE SPEAR
    # Grim Reach: the shaft slides through both hands and is caught at its end, with a jerk.
    "PM_Own_Spear_Slide": {"seconds": 1.1, "strike": 0.5, "keys": [
        {"at": 0.0, **NOTHING, **LONG, "shaft_at": 46.0},
        {"at": 0.22, "pelvis": (0.0, 2.0, -8.0), "hips_turn": 0.0, "chest_turn": 6.0, "lean": 8.0, **BOTH, "hand_r": (-10.0, 42.0, 114.0), "blade": (0.1, 1.0, 0.1), "shaft_at": 4.0,
         "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.36, "foot_l": (4.0, 18.0, 7.0)},
        {"at": 0.5, "pelvis": (-3.0, -12.0, -18.0), "hips_turn": -26.0, "chest_turn": -56.0, "lean": 2.0, **BOTH, "hand_r": (-36.0, -20.0, 106.0), "blade": (0.25, 1.0, 0.04), "shaft_at": 50.0,
         "foot_l": (6.0, 34.0, 0.0)},
        {"at": 0.58, "pelvis": (-3.0, -4.0, -22.0), "chest_turn": -46.0, "lean": 12.0, "hand_r": (-34.0, -6.0, 102.0), "blade": (0.22, 1.0, -0.06)},
        {"at": 0.76, "pelvis": (-3.0, -8.0, -18.0), "chest_turn": -52.0, "lean": 5.0, "hand_r": (-36.0, -14.0, 106.0), "blade": (0.24, 1.0, 0.03), "foot_l": (6.0, 34.0, 0.0)},
        {"at": 0.94, "foot_l": (3.0, 16.0, 7.0)},
        {"at": 1.1, **NOTHING, **LONG, "shaft_at": 46.0},
    ]},
    # AND AS IT ENDS the vertebrae slide back: both hands close short behind the head.
    "PM_Own_Spear_Close": {"seconds": 0.7, "strike": None, "keys": [
        {"at": 0.0, **NOTHING, **LONG, "shaft_at": 46.0},
        {"at": 0.2, "pelvis": (-2.0, -4.0, -8.0), "hips_turn": -14.0, "chest_turn": -34.0, "lean": 4.0, **BOTH, "hand_r": (-34.0, -6.0, 110.0), "blade": (0.2, 1.0, 0.1), "shaft_at": 48.0},
        {"at": 0.36, "pelvis": (0.0, 2.0, -12.0), "hips_turn": 0.0, "chest_turn": 4.0, "lean": 14.0, **BOTH, "hand_r": (-10.0, 40.0, 112.0), "blade": (0.05, 1.0, 0.12), "shaft_at": 18.0},
        {"at": 0.48, "pelvis": (0.0, 2.0, -12.0), "lean": 14.0, "hand_r": (-10.0, 39.0, 111.0), "shaft_at": 18.0},
        {"at": 0.7, **NOTHING, **LONG, "shaft_at": 46.0},
    ]},
    # Reaping Arc: a wide step, both hands at the shaft's end, and mown from far right to far left while the body leans back against the weight.
    "PM_Own_Spear_Reap": {"seconds": 1.5, "strike": 0.7, "keys": [
        {"at": 0.0, **NOTHING, **LONG, "shaft_at": -19.0},
        {"at": 0.12, "foot_l": (8.0, 16.0, 8.0)},
        {"at": 0.22, "foot_l": (14.0, 32.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.3, "foot_r": (-5.0, -7.0, 6.0)},
        {"at": 0.36, "pelvis": (-8.0, -8.0, -20.0), "hips_turn": -34.0, "chest_turn": -78.0, "lean": 8.0, **BOTH, "hand_r": (-40.0, 4.0, 104.0), "blade": (-1.0, -0.1, 0.06), "shaft_at": -19.0,
         "foot_l": (14.0, 32.0, 0.0), "foot_r": (-10.0, -14.0, 0.0)},
        {"at": 0.5, "pelvis": (-8.0, -9.0, -22.0), "hips_turn": -36.0, "chest_turn": -82.0, "lean": 8.0, "hand_r": (-46.0, 2.0, 103.0), "blade": (-1.0, -0.25, 0.04)},
        # THE HANDS SWEEP WIDE ACROSS as the blade passes: more than 30 cm in the tenth of a second round the strike.
        {"at": 0.64, "hand_r": (-28.0, 38.0, 100.0)},
        {"at": 0.7, "through": True, "pelvis": (2.0, -6.0, -26.0), "hips_turn": 2.0, "chest_turn": 4.0, "lean": -8.0, **BOTH, "hand_r": (-4.0, 52.0, 98.0), "blade": (-0.05, 1.0, -0.05), "shaft_at": -19.0},
        {"at": 0.76, "hand_r": (20.0, 50.0, 98.0)},
        {"at": 0.94, "pelvis": (8.0, -12.0, -24.0), "hips_turn": 36.0, "chest_turn": 78.0, "lean": -14.0, **BOTH, "hand_r": (34.0, 38.0, 100.0), "blade": (1.0, 0.1, 0.05), "shaft_at": -19.0,
         "foot_l": (14.0, 32.0, 0.0), "foot_r": (-10.0, -14.0, 0.0)},
        {"at": 1.12, "pelvis": (7.0, -10.0, -22.0), "hips_turn": 34.0, "chest_turn": 74.0, "lean": -8.0, "foot_l": (14.0, 32.0, 0.0), "foot_r": (-10.0, -14.0, 0.0)},
        {"at": 1.22, "foot_l": (7.0, 16.0, 7.0)},
        {"at": 1.32, "foot_l": (0.0, 0.0, 0.0), "foot_r": (-10.0, -14.0, 0.0)},
        {"at": 1.41, "foot_r": (-5.0, -7.0, 6.0)},
        {"at": 1.5, **NOTHING, **LONG, "shaft_at": -19.0},
    ]},
    # Pale Rider: up onto the horse as it comes out of the floor (`SetsOff`),
    "PM_Own_Spear_Mount": {"seconds": 5 / 30, "upright": True, "strike": None, "goes_on": True, "lifts": 108.0, "keys": [
        {"at": 0.0, **NOTHING, **LONG, "shaft_at": 46.0},
        {"at": 0.08, "foot_l": (20.0, 0.0, 40.0), "foot_r": (-20.0, -8.0, 50.0), "lean": 20.0},
        {"at": 5 / 30, **NOTHING, **SITS},
    ]},
    # AND THE RIDE, one stride of the gallop over and over (`Held`): the body goes with the horse's back, which is 149 cm high (`FCataclysmDeathFar::SteedUnder`), and the head stays
    # level. ITS FIRST MOMENT IS 5 / 30 SECONDS INTO THE HORSE'S STRIDE, because the horse runs from the first moment of the mount.
    "PM_Own_Spear_Ride": {"seconds": 16 / 30, "upright": True, "strike": None, "comes_from_another": True, "goes_on": True, "lifts": 108.0, "keys": [
        {"at": 0.0, **NOTHING, **SITS},
        {"at": 4 / 30, "pelvis": (0.0, 2.0, 63.0), "lean": 52.0, "hand_l": (8.0, 60.0, 163.0), "hand_r": (-34.0, 12.0, 162.0), "foot_l": (35.0, -10.0, 90.0), "foot_r": (-35.0, -10.0, 90.0)},
        {"at": 9 / 30, "pelvis": (0.0, -5.0, 64.0), "lean": 41.0, "hand_l": (8.0, 48.0, 177.0), "hand_r": (-34.0, 8.0, 164.0), "foot_l": (35.0, -2.0, 92.0), "foot_r": (-35.0, -2.0, 92.0)},
        {"at": 16 / 30, **NOTHING, **SITS},
    ]},
    # And drops off it running: two strides that the body runs out, each shorter.
    "PM_Own_Spear_Dismount": {"seconds": 29 / 30, "upright": True, "strike": 0.16, "comes_from_another": True, "lifts": 108.0, "keys": [
        {"at": 0.0, **NOTHING, **SITS},
        {"at": 0.16, "pelvis": (0.0, 0.0, -14.0), "chest_turn": -10.0, "lean": 28.0, **ARMS, "hand_r": (-34.0, 14.0, 104.0), "hand_l": (34.0, 26.0, 112.0), "blade": (0.1, 1.0, 0.05),
         "foot_l": (4.0, 34.0, 0.0), "foot_r": (-4.0, -26.0, 14.0)},
        {"at": 0.28, "pelvis": (0.0, 6.0, -24.0), "chest_turn": 6.0, "lean": 32.0, "foot_l": (4.0, 34.0, 0.0), "foot_r": (-4.0, 10.0, 20.0)},
        {"at": 0.40, "pelvis": (0.0, 14.0, -22.0), "chest_turn": 10.0, "lean": 22.0, "hand_r": (-34.0, 22.0, 104.0), "hand_l": (36.0, 6.0, 106.0), "foot_l": (4.0, 34.0, 0.0), "foot_r": (-6.0, 48.0, 0.0)},
        {"at": 0.58, "pelvis": (0.0, 12.0, -16.0), "chest_turn": 0.0, "lean": 4.0, "hand_r": (-32.0, 20.0, 106.0), "hand_l": (30.0, 14.0, 102.0), "blade": (0.1, 0.8, 0.4),
         "foot_l": (4.0, 34.0, 0.0), "foot_r": (-6.0, 48.0, 0.0)},
        {"at": 0.72, "foot_l": (2.0, 16.0, 7.0), "foot_r": (-6.0, 48.0, 0.0)},
        {"at": 0.80, "foot_l": (0.0, 0.0, 0.0), "foot_r": (-4.0, 24.0, 8.0)},
        {"at": 29 / 30, **NOTHING, **LONG},
    ]},
    # Pale Vault: sideways over the planted spear, both legs flung out to one side,
    "PM_Own_Spear_Over": {"seconds": 0.3, "strike": None, "goes_on": True, "lands_with": "PM_Own_Spear_Stab", "lifts": 62.0, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **LONG, "shaft_at": 30.0},
        {"at": 0.1, "pelvis": (8.0, 4.0, 6.0), "hips_turn": -34.0, "chest_turn": -20.0, "lean": 28.0, **BOTH, "hand_r": (-10.0, 44.0, 132.0), "blade": (0.0, 0.25, -1.0), "shaft_at": 28.0,
         "foot_l": (44.0, -10.0, 54.0), "foot_r": (34.0, -28.0, 60.0)},
        {"at": 0.2, "pelvis": (6.0, 2.0, 8.0), "hips_turn": -14.0, "chest_turn": -8.0, "lean": 6.0, **BOTH, "hand_r": (-12.0, 28.0, 168.0), "blade": (0.0, 0.4, -0.9), "shaft_at": 28.0,
         "foot_l": (38.0, 20.0, 48.0), "foot_r": (18.0, -4.0, 56.0)},
        {"at": 0.3, **STABBED},
    ]},
    # and stabbed straight down; pulled out with a twist.
    "PM_Own_Spear_Stab": {"seconds": 0.9, "strike": 0.1, "comes_from_another": True, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, "pelvis": (0.0, 2.0, -10.0), "lean": 4.0, **BOTH, "hand_r": (-10.0, 30.0, 150.0), "blade": (0.0, 0.4, -0.9), "shaft_at": 28.0,
         "foot_l": (8.0, 26.0, 4.0), "foot_r": (-10.0, -16.0, 4.0)},
        {"at": 0.1, **STABBED},
        {"at": 0.34, **STABBED, "pelvis": (0.0, 6.0, -44.0), "lean": 44.0, "hand_r": (-4.0, 46.0, 95.0)},
        {"at": 0.52, "pelvis": (0.0, -2.0, -18.0), "hips_turn": -8.0, "chest_turn": -22.0, "lean": 4.0, **BOTH, "hand_r": (-18.0, 28.0, 124.0), "blade": (0.3, 0.8, 0.1), "shaft_at": 34.0,
         "foot_l": (8.0, 30.0, 0.0), "foot_r": (-10.0, -20.0, 0.0)},
        {"at": 0.62, "foot_l": (4.0, 15.0, 7.0)},
        {"at": 0.7, "foot_l": (0.0, 0.0, 0.0), "foot_r": (-10.0, -20.0, 0.0)},
        {"at": 0.79, "foot_r": (-5.0, -10.0, 7.0)},
        {"at": 0.9, **NOTHING, **LONG, "shaft_at": 46.0},
    ]},
    # Soul Lance: held level in the one hand beside the shoulder, and driven off with the palm of the other.
    "PM_Own_Spear_Palm": {"seconds": 1.0, "strike": 0.44, "both_feet": True, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **LONG},
        {"at": 0.24, "pelvis": (-2.0, -12.0, -12.0), "hips_turn": -30.0, "chest_turn": -62.0, "lean": -4.0, **ARMS, "hand_r": (-26.0, 8.0, 138.0), "hand_l": (4.0, -6.0, 132.0),
         "blade": (0.0, 1.0, 0.0), "foot_l": (0.0, 0.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.35, "hand_l": (0.0, -10.0, 134.0), "foot_l": (3.0, 24.0, 8.0)},
        {"at": 0.44, "through": True, "pelvis": (0.0, 18.0, -20.0), "hips_turn": -6.0, "chest_turn": -34.0, "lean": 18.0, **ARMS, "hand_r": (-22.0, 44.0, 132.0), "hand_l": (-4.0, 58.0, 132.0),
         "blade": (0.0, 1.0, 0.0), "foot_l": (6.0, 44.0, 0.0)},
        {"at": 0.54, "pelvis": (0.0, 26.0, -25.0), "hips_turn": -10.0, "chest_turn": -48.0, "lean": 24.0, **ARMS, "hand_r": (-42.0, 14.0, 118.0), "hand_l": (4.0, 90.0, 130.0),
         "blade": (-0.2, 1.0, 0.0), "foot_l": (6.0, 44.0, 0.0)},
        {"at": 0.7, "pelvis": (0.0, 25.0, -24.0), "chest_turn": -46.0, "lean": 22.0, "hand_l": (4.0, 86.0, 129.0), "foot_l": (6.0, 44.0, 0.0)},
        {"at": 0.84, "foot_l": (3.0, 20.0, 8.0)},
        {"at": 1.0, **NOTHING, **LONG},
    ]},

    # ------------------------------------------------------------------ THE CROSSBOW, one-handed
    # Basic attack, one: at arm's length, one shot, and the kick runs up the arm.
    "PM_Own_Bow_Reach": {"seconds": 0.7, "strike": 0.24, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.18, "pelvis": (0.0, 0.0, -8.0), "hips_turn": 14.0, "chest_turn": 34.0, "lean": 4.0, **ARMS, "hand_r": (-6.0, 62.0, 140.0), "hand_l": (34.0, -8.0, 100.0), "blade": (0.0, 1.0, 0.0)},
        {"at": 0.24, "pelvis": (0.0, 1.0, -9.0), "hips_turn": 14.0, "chest_turn": 36.0, "lean": 5.0, "hand_r": (-6.0, 64.0, 140.0), "blade": (0.0, 1.0, 0.0)},
        {"at": 0.31, "pelvis": (0.0, -4.0, -8.0), "chest_turn": 24.0, "lean": -6.0, "hand_r": (-10.0, 48.0, 152.0), "blade": (-0.05, 1.0, 0.35)},
        {"at": 0.46, "pelvis": (0.0, 0.0, -8.0), "chest_turn": 30.0, "lean": 3.0, "hand_r": (-8.0, 58.0, 138.0), "hand_l": (34.0, -6.0, 100.0), "blade": (0.0, 1.0, 0.02)},
        {"at": 0.7, **NOTHING, **BARE},
    ]},
    # Basic attack, two: from the chest, the other foot forward.
    "PM_Own_Bow_Chest": {"seconds": 0.7, "strike": 0.24, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.12, "foot_l": (4.0, 14.0, 8.0), "pelvis": (0.0, 2.0, -8.0)},
        {"at": 0.2, "pelvis": (0.0, 10.0, -16.0), "hips_turn": -20.0, "chest_turn": -42.0, "lean": 12.0, **ARMS, "hand_r": (-16.0, 34.0, 122.0), "hand_l": (6.0, 46.0, 112.0), "blade": (0.0, 1.0, 0.0),
         "foot_l": (6.0, 28.0, 0.0)},
        {"at": 0.24, "hand_r": (-16.0, 35.0, 122.0), "blade": (0.0, 1.0, 0.0), "lean": 13.0},
        {"at": 0.31, "pelvis": (0.0, 6.0, -15.0), "chest_turn": -52.0, "lean": 4.0, "hand_r": (-20.0, 20.0, 128.0), "hand_l": (4.0, 38.0, 114.0), "blade": (-0.05, 1.0, 0.2)},
        {"at": 0.44, "pelvis": (0.0, 8.0, -15.0), "chest_turn": -44.0, "lean": 9.0, "hand_r": (-17.0, 30.0, 122.0), "hand_l": (6.0, 44.0, 112.0), "blade": (0.0, 1.0, 0.02), "foot_l": (6.0, 28.0, 0.0)},
        {"at": 0.56, "foot_l": (3.0, 13.0, 7.0)},
        {"at": 0.7, **NOTHING, **BARE},
    ]},
    # Carrion Crows: the crossbow straight up over the head, one shot into the air, the face after it.
    "PM_Own_Bow_Sky": {"seconds": 1.1, "strike": 0.44, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.3, "pelvis": (0.0, 0.0, -6.0), "hips_turn": 6.0, "chest_turn": 18.0, "lean": -14.0, **ARMS, "hand_r": (-16.0, 14.0, 194.0), "hand_l": (40.0, -4.0, 92.0), "blade": (0.0, 0.15, 1.0)},
        {"at": 0.44, "pelvis": (0.0, 0.0, -4.0), "lean": -16.0, "hand_r": (-16.0, 14.0, 197.0), "blade": (0.0, 0.1, 1.0)},
        {"at": 0.52, "pelvis": (0.0, 0.0, -14.0), "lean": -10.0, "hand_r": (-18.0, 14.0, 176.0), "blade": (0.0, -0.1, 1.0)},
        {"at": 0.7, "pelvis": (0.0, 0.0, -8.0), "lean": -14.0, "hand_r": (-17.0, 14.0, 188.0), "hand_l": (40.0, -2.0, 92.0), "blade": (0.0, 0.1, 1.0)},
        {"at": 1.1, **NOTHING, **BARE},
    ]},
    # Coffin Nail: down on one knee, the crossbow over the forearm, and a kick that throws the shoulder back.
    "PM_Own_Bow_Kneel": {"seconds": 1.3, "strike": 0.56, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.16, "foot_r": (-5.0, -18.0, 9.0), "foot_l": (3.0, 12.0, 6.0), "pelvis": (0.0, -2.0, -14.0)},
        {"at": 0.36, **KNEELS},
        {"at": 0.56, **KNEELS, "lean": 13.0, "hand_r": (-10.0, 38.0, 98.0), "hand_l": (8.0, 48.0, 90.0)},
        {"at": 0.64, "pelvis": (0.0, -14.0, -42.0), "hips_turn": -22.0, "chest_turn": -62.0, "lean": -8.0, **ARMS, "hand_r": (-28.0, 12.0, 114.0), "hand_l": (10.0, 38.0, 100.0), "blade": (-0.1, 1.0, 0.4)},
        {"at": 0.84, "pelvis": (0.0, -8.0, -45.0), "hips_turn": -16.0, "chest_turn": -40.0, "lean": 6.0, "hand_r": (-14.0, 30.0, 100.0), "hand_l": (8.0, 44.0, 92.0), "blade": (0.0, 1.0, 0.04),
         "foot_l": (6.0, 26.0, 0.0), "foot_r": (-8.0, -34.0, 6.0)},
        {"at": 1.1, "foot_l": (3.0, 12.0, 6.0), "foot_r": (-4.0, -16.0, 9.0), "pelvis": (0.0, -2.0, -14.0)},
        {"at": 1.3, **NOTHING, **BARE},
    ]},
    # None Spared: the arm straight out, and only the hips go: far right, far left and back, a bolt at each eighth of a second.
    "PM_Own_Bow_Spare": {"seconds": 2.2, "strike": 0.3, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.12, "foot_l": (6.0, 6.0, 5.0), "foot_r": (-6.0, -5.0, 5.0)},
        {"at": 0.3, **STANDS_WIDE, "hips_turn": -20.0, "chest_turn": -40.0, "hand_r": (-52.0, 42.0, 138.0), "hand_l": (22.0, 20.0, 100.0), "blade": (-0.75, 0.7, 0.0)},
        {"at": 0.7, "pelvis": (2.0, 2.0, -20.0), "hips_turn": 4.0, "chest_turn": 20.0, "lean": 6.0, "hand_r": (-6.0, 64.0, 136.0), "hand_l": (34.0, -4.0, 98.0), "blade": (0.0, 1.0, 0.0)},
        {"at": 1.1, "pelvis": (4.0, 0.0, -17.0), "hips_turn": 30.0, "chest_turn": 72.0, "lean": 4.0, "hand_r": (38.0, 46.0, 138.0), "hand_l": (32.0, -26.0, 98.0), "blade": (0.75, 0.7, 0.0)},
        {"at": 1.5, "pelvis": (2.0, 2.0, -20.0), "hips_turn": 4.0, "chest_turn": 20.0, "lean": 6.0, "hand_r": (-6.0, 64.0, 136.0), "hand_l": (34.0, -4.0, 98.0), "blade": (0.0, 1.0, 0.0)},
        {"at": 1.8, **STANDS_WIDE, "hips_turn": -16.0, "chest_turn": -26.0, "hand_r": (-44.0, 46.0, 128.0), "hand_l": (22.0, 20.0, 100.0), "blade": (-0.6, 0.8, -0.05)},
        {"at": 2.0, "foot_l": (6.0, 6.0, 5.0), "foot_r": (-6.0, -5.0, 5.0)},
        {"at": 2.2, **NOTHING, **BARE},
    ]},
    # Parting Shot: a twist in the air, the crossbow brought round,
    "PM_Own_Bow_Twist": {"seconds": 0.3, "strike": None, "goes_on": True, "lands_with": "PM_Own_Bow_Low", "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.1, "pelvis": (0.0, 0.0, 2.0), "hips_turn": 40.0, "chest_turn": 78.0, "lean": 18.0, **ARMS, "hand_r": (14.0, 46.0, 118.0), "hand_l": (34.0, -14.0, 124.0), "blade": (0.8, 0.6, 0.0),
         "foot_l": (4.0, -14.0, 40.0), "foot_r": (-2.0, 22.0, 34.0)},
        {"at": 0.2, "pelvis": (0.0, -2.0, -4.0), "hips_turn": 10.0, "chest_turn": 6.0, "lean": 24.0, "hand_r": (-22.0, 38.0, 106.0), "hand_l": (42.0, 4.0, 108.0), "blade": (0.2, 1.0, -0.1),
         "foot_l": (12.0, 14.0, 34.0), "foot_r": (-12.0, -14.0, 32.0)},
        {"at": 0.3, **FROM_THE_HIP},
    ]},
    # and it lands low and wide, and shoots from the hip.
    "PM_Own_Bow_Low": {"seconds": 0.9, "strike": 0.1, "both_feet": True, "comes_from_another": True, "keys": [
        {"at": 0.0, **NOTHING, **FROM_THE_HIP, "pelvis": (0.0, -4.0, -26.0), "hand_r": (-22.0, 34.0, 94.0)},
        {"at": 0.1, **FROM_THE_HIP},
        {"at": 0.18, "pelvis": (0.0, -16.0, -36.0), "chest_turn": -44.0, "lean": 8.0, "hand_r": (-34.0, 6.0, 90.0), "blade": (0.0, 1.0, 0.2)},
        {"at": 0.4, **FROM_THE_HIP, "pelvis": (0.0, -8.0, -34.0), "chest_turn": -28.0},
        {"at": 0.56, "foot_l": (9.0, 13.0, 7.0), "foot_r": (-16.0, -26.0, 0.0), "pelvis": (0.0, -8.0, -22.0)},
        {"at": 0.66, "foot_l": (0.0, 0.0, 0.0), "foot_r": (-8.0, -13.0, 7.0)},
        {"at": 0.9, **NOTHING, **BARE},
    ]},
    # Effigy: one high shot over it, and the head is bowed.
    "PM_Own_Bow_High": {"seconds": 1.2, "strike": 0.4, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **BARE},
        {"at": 0.28, "pelvis": (0.0, -4.0, -8.0), "hips_turn": 8.0, "chest_turn": 24.0, "lean": -14.0, **ARMS, "hand_r": (-10.0, 46.0, 174.0), "hand_l": (34.0, 4.0, 96.0), "blade": (0.0, 0.75, 0.7)},
        {"at": 0.4, "lean": -15.0, "hand_r": (-10.0, 47.0, 176.0), "blade": (0.0, 0.75, 0.7)},
        {"at": 0.48, "pelvis": (0.0, -8.0, -10.0), "lean": -18.0, "hand_r": (-14.0, 32.0, 174.0), "blade": (0.0, 0.5, 0.9)},
        {"at": 0.76, "pelvis": (0.0, -2.0, -8.0), "hips_turn": 0.0, "chest_turn": 4.0, "lean": 30.0, "hand_r": (-26.0, 26.0, 96.0), "hand_l": (4.0, 30.0, 116.0), "blade": (0.1, 0.8, -0.5)},
        {"at": 0.96, "lean": 32.0, "hand_r": (-26.0, 26.0, 94.0), "hand_l": (4.0, 30.0, 114.0), "blade": (0.1, 0.8, -0.5)},
        {"at": 1.2, **NOTHING, **BARE},
    ]},
}
