"""The key poses of the clips that Death's skills need and no other skill has. `own_movements.py` holds the arithmetic and says what each word means.

Death has a file of its own, as its rows in the game have, so that two people never change the same lines. `docs/Skill_Looks.md`, section
"Death", says for each skill what the body does; the first words over each clip are taken from there.

HOW DEATH MOVES: few movements, slow into the blow and still after it. A pose is held for a moment where Demonic's clips spring back.
"""
from __future__ import annotations

from own_movements import CARRIED, HELD, NOTHING

#: THE GREATAXE is 159 cm long; from the right hand it is 126 cm to the end of its head and 33 cm to its butt (`docs/DECISIONS.md`, the weapons'
#: sizes), so a blow into the floor or a knock on it needs the hand at that height.
AXE_HEAD_CM, AXE_BUTT_CM = 126.0, 33.0

#: One hand's part of `HELD`: the right hand is where the keys say, and the left hangs or does something else.
ONE_HAND = {"by_key_r": 1.0}
BOTH_HANDS = {"by_key_r": 1.0, "by_key_l": 1.0}
#: The dagger hanging at the side, and the free hand.
AT_THE_SIDE = {"hand_r": (-28.0, 4.0, 94.0), "hand_l": (27.0, 14.0, 94.0), "blade": (0.0, 1.0, 0.1)}
#: The left foot brought under the middle of the body. A whole turn goes round the middle, so this foot turns on its heel and does not glide.
ON_ONE_HEEL = (-19.6, -14.0, 0.0)
#: Open Grave's landing: the axe stands on its head like a spade. Its way through the air ends in this pose.
SPADE = {**NOTHING, "pelvis": (0.0, 8.0, -20.0), "chest_turn": 6.0, "lean": 26.0, **HELD, "hand_r": (-4.0, 52.0, 118.0), "hand_l": (0.0, 50.0, 130.0),
         "blade": (0.0, 0.1, -1.0), "foot_l": (4.0, 4.0, 0.0), "foot_r": (-8.0, -14.0, 0.0)}

CLIPS = {
    # Pall of Ending, with every weapon: lowers the open free hand slowly, palm down, and walks on. Nothing below the hips, and the weapon's hand
    # is not asked for.
    "PM_Own_Pall_Lower": {"seconds": 1.2, "strike": None, "keys": [
        {"at": 0.0, **NOTHING, **AT_THE_SIDE},
        {"at": 0.28, "chest_turn": 8.0, "lean": -1.0, "by_key_l": 1.0, "hand_l": (30.0, 40.0, 128.0)},
        {"at": 0.4, "chest_turn": 8.0, "lean": -1.0, "by_key_l": 1.0, "hand_l": (31.0, 42.0, 127.0)},
        {"at": 0.86, "chest_turn": 2.0, "lean": 4.0, "by_key_l": 1.0, "hand_l": (32.0, 34.0, 97.0)},
        {"at": 0.98, "chest_turn": 2.0, "lean": 4.0, "by_key_l": 1.0, "hand_l": (32.0, 33.0, 96.0)},
        {"at": 1.2, **NOTHING, **AT_THE_SIDE},
    ]},
    # Grave Shroud: throws the linen over one shoulder with the free hand and walks on, back straight. Nothing below the hips.
    "PM_Own_Dagger_Shroud": {"seconds": 0.8, "strike": None, "keys": [
        {"at": 0.0, **NOTHING, **AT_THE_SIDE},
        {"at": 0.16, "chest_turn": 20.0, "lean": 2.0, "by_key_l": 1.0, "hand_l": (36.0, -4.0, 92.0)},
        {"at": 0.32, "chest_turn": 2.0, "lean": -2.0, "by_key_l": 1.0, "hand_l": (16.0, 40.0, 142.0)},
        {"at": 0.44, "chest_turn": -14.0, "lean": -4.0, "by_key_l": 1.0, "hand_l": (-12.0, 20.0, 158.0)},
        {"at": 0.54, "chest_turn": -14.0, "lean": -4.0, "by_key_l": 1.0, "hand_l": (-14.0, 16.0, 156.0)},
        {"at": 0.8, **NOTHING, **AT_THE_SIDE},
    ]},
    # Gravepoint: grips the enemy's shoulder, drives the dagger up under the ribs and turns it slowly.
    "PM_Own_Dagger_Under": {"seconds": 1.2, "strike": 0.36, "keys": [
        {"at": 0.0, **NOTHING, **AT_THE_SIDE},
        {"at": 0.2, "pelvis": (0.0, 4.0, -10.0), "hips_turn": -16.0, "chest_turn": -34.0, "lean": 8.0, **BOTH_HANDS,
         "hand_r": (-34.0, -14.0, 84.0), "hand_l": (12.0, 56.0, 138.0), "blade": (0.0, 1.0, -0.1), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.28, "foot_r": (2.0, 30.0, 7.0)},
        {"at": 0.36, "pelvis": (0.0, 26.0, -14.0), "hips_turn": 16.0, "chest_turn": 20.0, "lean": 10.0, **BOTH_HANDS,
         "hand_r": (-4.0, 66.0, 106.0), "hand_l": (14.0, 58.0, 142.0), "blade": (0.0, 0.7, 0.7), "foot_r": (2.0, 58.0, 0.0)},
        {"at": 0.5, "pelvis": (0.0, 28.0, -10.0), "chest_turn": 20.0, "lean": 6.0, "hand_r": (-4.0, 64.0, 114.0), "blade": (-0.2, 0.6, 0.8)},
        {"at": 0.86, "pelvis": (0.0, 28.0, -9.0), "hips_turn": 16.0, "chest_turn": 12.0, "lean": 5.0, **BOTH_HANDS,
         "hand_r": (0.0, 62.0, 117.0), "hand_l": (14.0, 56.0, 142.0), "blade": (0.6, 0.6, 0.6), "foot_r": (2.0, 58.0, 0.0)},
        {"at": 1.02, "foot_r": (2.0, 28.0, 7.0)},
        {"at": 1.2, **NOTHING, **AT_THE_SIDE},
    ]},
    # Reaping Hour: turns slowly on one heel, dagger pointing at the floor, and stops dead. The enemies' shadows turn with the body, so the
    # blow falls as it stops.
    "PM_Own_Dagger_Clock": {"seconds": 1.4, "strike": 0.9, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **AT_THE_SIDE},
        {"at": 0.08, "foot_l": (-10.0, -7.0, 5.0)},
        {"at": 0.16, "pelvis": (-1.0, 1.0, -3.0), "chest_turn": -8.0, "lean": 0.0, **ONE_HAND, "hand_r": (-52.0, 14.0, 104.0),
         "blade": (-0.2, 0.1, -1.0), "foot_l": ON_ONE_HEEL, "foot_r": (0.0, 0.0, 0.0), "spins": 0.0},
        {"at": 0.3, "foot_r": (4.0, 6.0, 5.0), "spins": 45.0},
        {"at": 0.8, "foot_r": (4.0, 6.0, 5.0), "spins": 325.0},
        {"at": 0.9, "pelvis": (-1.0, 1.0, -6.0), "chest_turn": 0.0, "lean": 4.0, **ONE_HAND, "hand_r": (-48.0, 16.0, 98.0),
         "blade": (-0.1, 0.1, -1.0), "foot_l": ON_ONE_HEEL, "foot_r": (0.0, 0.0, 0.0), "spins": 360.0},
        {"at": 1.14, "pelvis": (-1.0, 1.0, -6.0), "chest_turn": 0.0, "lean": 4.0, **ONE_HAND, "hand_r": (-48.0, 16.0, 98.0),
         "blade": (-0.1, 0.1, -1.0), "foot_l": ON_ONE_HEEL, "foot_r": (0.0, 0.0, 0.0), "spins": 360.0},
        {"at": 1.27, "foot_l": (-10.0, -7.0, 5.0)},
        {"at": 1.4, **NOTHING, **AT_THE_SIDE, "spins": 360.0},
    ]},
    # Veilstep, where the user leaves: sweeps the free arm overhead and sinks straight down, under the cloth.
    "PM_Own_Dagger_Sink": {"seconds": 0.3, "strike": None, "goes_on": True, "keys": [
        {"at": 0.0, **NOTHING, **AT_THE_SIDE},
        {"at": 0.12, "pelvis": (0.0, 0.0, -6.0), "lean": -4.0, **BOTH_HANDS, "hand_l": (14.0, 16.0, 196.0), "hand_r": (-26.0, 14.0, 90.0)},
        {"at": 0.3, "pelvis": (0.0, -6.0, -56.0), "lean": 50.0, **BOTH_HANDS, "hand_l": (12.0, 38.0, 92.0), "hand_r": (-24.0, 26.0, 42.0),
         "blade": (0.0, 1.0, 0.0)},
    ]},
    # Veilstep, where the user arrives: rises from under the second cloth and throws it off to the side.
    "PM_Own_Dagger_Rise": {"seconds": 0.7, "strike": None, "comes_from_another": True, "keys": [
        {"at": 0.0, **NOTHING, "pelvis": (0.0, -6.0, -56.0), "lean": 50.0, **BOTH_HANDS, "hand_l": (4.0, 40.0, 92.0), "hand_r": (-24.0, 26.0, 42.0),
         "blade": (0.0, 1.0, 0.0)},
        {"at": 0.18, "pelvis": (0.0, 0.0, -14.0), "chest_turn": -16.0, "lean": 6.0, **BOTH_HANDS, "hand_l": (-4.0, 38.0, 156.0),
         "hand_r": (-34.0, 10.0, 88.0), "blade": (-0.2, 1.0, 0.0)},
        {"at": 0.34, "pelvis": (0.0, 0.0, -3.0), "chest_turn": 26.0, "lean": -4.0, **BOTH_HANDS, "hand_l": (66.0, 6.0, 138.0),
         "hand_r": (-40.0, 10.0, 92.0), "blade": (-0.3, 1.0, 0.0)},
        {"at": 0.7, **NOTHING, **AT_THE_SIDE},
    ]},
    # Wraith Knife, thrown: slings the hand out from the opposite shoulder.
    "PM_Own_Dagger_Sling": {"seconds": 0.8, "strike": 0.26, "keys": [
        {"at": 0.0, **NOTHING, **AT_THE_SIDE},
        {"at": 0.16, "pelvis": (0.0, -4.0, -6.0), "hips_turn": 14.0, "chest_turn": 44.0, "lean": 4.0, **BOTH_HANDS, "hand_r": (18.0, 26.0, 144.0),
         "hand_l": (34.0, -6.0, 98.0), "blade": (0.8, -0.3, 0.4), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.21, "foot_r": (0.0, 16.0, 6.0)},
        {"at": 0.26, "through": True, "pelvis": (0.0, 14.0, -12.0), "hips_turn": -4.0, "chest_turn": -8.0, "lean": 10.0, **BOTH_HANDS, "hand_r": (-16.0, 78.0, 132.0),
         "hand_l": (36.0, -10.0, 98.0), "blade": (0.0, 1.0, 0.1), "foot_r": (0.0, 34.0, 0.0)},
        {"at": 0.4, "pelvis": (0.0, 15.0, -12.0), "hips_turn": -10.0, "chest_turn": -30.0, "lean": 10.0, **BOTH_HANDS, "hand_r": (-56.0, 48.0, 128.0),
         "hand_l": (36.0, -4.0, 98.0), "blade": (-0.7, 0.7, 0.0), "foot_r": (0.0, 34.0, 0.0)},
        {"at": 0.6, "foot_r": (0.0, 16.0, 6.0)},
        {"at": 0.8, **NOTHING, **AT_THE_SIDE},
    ]},
    # Wraith Knife, as it comes back hilt first: the hand goes out to meet it and is pulled back to the shoulder. The feet stand.
    "PM_Own_Dagger_Catch": {"seconds": 0.6, "strike": None, "keys": [
        {"at": 0.0, **NOTHING, **AT_THE_SIDE},
        {"at": 0.12, "chest_turn": 12.0, "lean": 6.0, **ONE_HAND, "hand_r": (-14.0, 66.0, 126.0), "blade": (0.0, 1.0, 0.2)},
        {"at": 0.26, "chest_turn": -26.0, "lean": -3.0, **ONE_HAND, "hand_r": (-34.0, 10.0, 128.0), "blade": (0.0, 1.0, 0.4)},
        {"at": 0.6, **NOTHING, **AT_THE_SIDE},
    ]},
    # Death Rattle: holds the axe upright in one fist and shakes it twice, hard, from the shoulder. The left hand lets go of the shaft.
    "PM_Own_Axe_Shake": {"seconds": 1.1, "strike": 0.36, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.22, "pelvis": (0.0, 0.0, -2.0), "chest_turn": 6.0, "lean": -4.0, **ONE_HAND, "hand_r": (-22.0, 46.0, 132.0), "blade": (0.0, 0.0, 1.0)},
        {"at": 0.29, "chest_turn": 0.0, "lean": -6.0, "hand_r": (-24.0, 34.0, 138.0), "blade": (0.1, -0.25, 1.0)},
        {"at": 0.36, "pelvis": (0.0, 3.0, -8.0), "chest_turn": 12.0, "lean": 8.0, **ONE_HAND, "hand_r": (-20.0, 54.0, 118.0), "blade": (0.0, 0.3, 1.0)},
        {"at": 0.48, "pelvis": (0.0, 0.0, -3.0), "chest_turn": 0.0, "lean": -5.0, "hand_r": (-24.0, 34.0, 138.0), "blade": (-0.1, -0.25, 1.0)},
        {"at": 0.56, "pelvis": (0.0, 3.0, -9.0), "chest_turn": 12.0, "lean": 9.0, **ONE_HAND, "hand_r": (-20.0, 54.0, 116.0), "blade": (0.0, 0.3, 1.0)},
        {"at": 0.76, "pelvis": (0.0, 3.0, -8.0), "chest_turn": 12.0, "lean": 6.0, **ONE_HAND, "hand_r": (-20.0, 52.0, 118.0), "blade": (0.0, 0.15, 1.0)},
        {"at": 1.1, **NOTHING, **CARRIED},
    ]},
    # Grim Swath: pulls the axe far back, sinks deep and mows at knee height, dragging the rear foot.
    "PM_Own_Axe_Mow": {"seconds": 1.2, "strike": 0.48, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.09, "foot_l": (2.0, 15.0, 7.0)},
        {"at": 0.17, "foot_l": (4.0, 30.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.24, "foot_r": (-3.0, -10.0, 6.0)},
        {"at": 0.3, "pelvis": (-4.0, -8.0, -30.0), "hips_turn": -30.0, "chest_turn": -72.0, "lean": 30.0, **HELD, "hand_r": (-50.0, 6.0, 74.0),
         "blade": (-0.75, -0.65, -0.05), "foot_l": (4.0, 30.0, 0.0), "foot_r": (-6.0, -20.0, 0.0)},
        {"at": 0.48, "through": True, "pelvis": (0.0, 6.0, -36.0), "hips_turn": 4.0, "chest_turn": 6.0, "lean": 44.0, **HELD, "hand_r": (-4.0, 62.0, 62.0),
         "blade": (0.0, 1.0, -0.12), "foot_l": (4.0, 30.0, 0.0), "foot_r": (-6.0, -20.0, 0.0)},
        {"at": 0.62, "pelvis": (4.0, 10.0, -32.0), "hips_turn": 30.0, "chest_turn": 66.0, "lean": 32.0, **HELD, "hand_r": (42.0, 40.0, 72.0),
         "blade": (0.95, 0.1, 0.0), "foot_l": (4.0, 30.0, 0.0), "foot_r": (-4.0, -8.0, 0.0)},
        {"at": 0.82, "pelvis": (4.0, 12.0, -30.0), "hips_turn": 32.0, "chest_turn": 70.0, "lean": 30.0, **HELD, "hand_r": (44.0, 36.0, 74.0),
         "blade": (0.95, 0.0, 0.05), "foot_l": (4.0, 30.0, 0.0), "foot_r": (-2.0, 8.0, 0.0)},
        {"at": 0.94, "foot_l": (2.0, 15.0, 7.0)},
        {"at": 1.04, "foot_l": (0.0, 0.0, 0.0), "foot_r": (-2.0, 8.0, 0.0)},
        {"at": 1.12, "foot_r": (-1.0, 4.0, 5.0)},
        {"at": 1.2, **NOTHING, **CARRIED},
    ]},
    # Exhume: chops deep, sets one foot forward, heaves backward with the whole body. The Reaper comes out while the body heaves.
    "PM_Own_Axe_Haul": {"seconds": 1.7, "strike": 0.42, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.08, "foot_l": (2.0, 7.0, 6.0)},
        {"at": 0.15, "foot_l": (4.0, 14.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.2, "foot_r": (-3.0, -4.0, 5.0)},
        {"at": 0.26, "pelvis": (0.0, -6.0, 1.0), "chest_turn": -14.0, "lean": -12.0, **HELD, "hand_r": (-14.0, 6.0, 186.0), "blade": (-0.1, -0.75, 0.6),
         "foot_l": (4.0, 14.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        # OVER THE HEAD AND NOT ROUND THE SIDE: between two opposite directions the weapon needs one on the way.
        {"at": 0.34, "blade": (0.0, 0.35, 0.95)},
        {"at": 0.42, "pelvis": (0.0, 8.0, -46.0), "chest_turn": 6.0, "lean": 54.0, **HELD, "hand_r": (-4.0, 70.0, 58.0), "blade": (0.0, 0.85, -0.53),
         "foot_l": (4.0, 14.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 0.62, "pelvis": (0.0, 8.0, -46.0), "chest_turn": 4.0, "lean": 52.0, **HELD, "hand_r": (-4.0, 70.0, 58.0), "blade": (0.0, 0.85, -0.53),
         "foot_l": (4.0, 14.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 0.72, "foot_l": (4.0, 34.0, 7.0)},
        {"at": 0.82, "pelvis": (0.0, 6.0, -40.0), "chest_turn": 2.0, "lean": 40.0, **HELD, "hand_r": (-4.0, 74.0, 66.0), "blade": (0.0, 0.88, -0.48),
         "foot_l": (4.0, 52.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 1.2, "pelvis": (0.0, -16.0, -34.0), "chest_turn": -10.0, "lean": -14.0, **HELD, "hand_r": (-8.0, 38.0, 96.0), "blade": (0.0, 0.95, -0.1),
         "foot_l": (4.0, 52.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 1.32, "pelvis": (0.0, -16.0, -33.0), "chest_turn": -10.0, "lean": -14.0, **HELD, "hand_r": (-8.0, 36.0, 98.0), "blade": (0.0, 0.95, -0.05),
         "foot_l": (4.0, 52.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 1.44, "foot_l": (2.0, 26.0, 7.0)},
        {"at": 1.56, "foot_l": (0.0, 0.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 1.63, "foot_r": (-3.0, -4.0, 5.0)},
        {"at": 1.7, **NOTHING, **CARRIED},
    ]},
    # Open Grave's way through the air, with the axe upright before the chest. It ends in the pose its landing strikes in.
    "PM_Own_Axe_Upright": {"seconds": 0.3, "strike": None, "goes_on": True, "lands_with": "PM_Own_Axe_Grave", "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.1, "pelvis": (0.0, 0.0, -4.0), "lean": -4.0, **HELD, "hand_r": (-12.0, 32.0, 112.0), "blade": (0.0, 0.05, 1.0),
         "foot_l": (0.0, 4.0, 28.0), "foot_r": (0.0, -10.0, 30.0)},
        {"at": 0.2, "pelvis": (0.0, 0.0, 0.0), "lean": -6.0, **HELD, "hand_r": (-8.0, 40.0, 128.0), "blade": (0.0, 0.3, 1.0),
         "foot_l": (2.0, 8.0, 34.0), "foot_r": (-2.0, -14.0, 36.0)},
        {"at": 0.25, "hand_r": (-6.0, 50.0, 128.0), "blade": (0.0, 1.0, 0.0)},
        {"at": 0.3, **SPADE},
    ]},
    # Open Grave, as the user comes down: the axe stands on its head in the floor, and one foot drives it in like a spade.
    "PM_Own_Axe_Grave": {"seconds": 1.1, "strike": 0.1, "comes_from_another": True, "lifts": 35.0, "upright": True, "keys": [
        {"at": 0.0, **SPADE},
        {"at": 0.1, **SPADE},
        {"at": 0.24, "pelvis": (-3.0, 4.0, -8.0), "lean": 14.0, "hand_r": (-4.0, 52.0, 120.0), "foot_l": (-14.0, 34.0, 30.0)},
        {"at": 0.36, "pelvis": (-2.0, 12.0, -22.0), "lean": 28.0, "hand_r": (-4.0, 52.0, 106.0), "foot_l": (-14.0, 38.0, 9.0)},
        {"at": 0.62, "pelvis": (-2.0, 12.0, -23.0), "chest_turn": 6.0, "lean": 30.0, **HELD, "hand_r": (-4.0, 52.0, 105.0), "blade": (0.0, 0.1, -1.0),
         "foot_l": (-14.0, 38.0, 8.0), "foot_r": (-8.0, -14.0, 0.0)},
        {"at": 0.82, "pelvis": (0.0, 2.0, -8.0), "lean": 8.0, **HELD, "hand_r": (-14.0, 40.0, 116.0), "blade": (0.0, 1.0, -0.2), "foot_l": (-2.0, 12.0, 8.0)},
        {"at": 0.94, "foot_l": (0.0, 0.0, 0.0), "foot_r": (-8.0, -14.0, 0.0)},
        {"at": 1.02, "foot_r": (-4.0, -7.0, 5.0)},
        {"at": 1.1, **NOTHING, **CARRIED},
    ]},
    # Shallow Graves: turns the axe over and knocks its butt on the floor twice, as on a door. The dead come at the first knock.
    "PM_Own_Axe_Knock": {"seconds": 1.1, "strike": 0.32, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.06, "foot_l": (1.0, 7.0, 6.0)},
        {"at": 0.11, "foot_l": (2.0, 14.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.15, "foot_r": (-2.0, -7.0, 5.0)},
        {"at": 0.2, "pelvis": (0.0, -8.0, -34.0), "chest_turn": 4.0, "lean": 34.0, **HELD, "hand_r": (-10.0, 48.0, 66.0), "blade": (0.0, 0.0, 1.0), "shaft_at": 28.0,
         "foot_l": (2.0, 14.0, 0.0), "foot_r": (-4.0, -14.0, 0.0)},
        {"at": 0.32, "pelvis": (0.0, -8.0, -48.0), "chest_turn": 6.0, "lean": 50.0, **HELD, "hand_r": (-10.0, 50.0, 35.0), "blade": (0.0, 0.05, 1.0),
         "shaft_at": 28.0, "foot_l": (2.0, 14.0, 0.0), "foot_r": (-4.0, -14.0, 0.0)},
        {"at": 0.46, "pelvis": (0.0, -8.0, -42.0), "lean": 42.0, "hand_r": (-10.0, 48.0, 58.0), "blade": (0.0, 0.0, 1.0)},
        {"at": 0.56, "pelvis": (0.0, -8.0, -48.0), "lean": 50.0, "hand_r": (-10.0, 50.0, 35.0), "blade": (0.0, 0.05, 1.0)},
        {"at": 0.76, "pelvis": (0.0, -8.0, -48.0), "chest_turn": 6.0, "lean": 48.0, **HELD, "hand_r": (-10.0, 50.0, 35.0), "blade": (0.0, 0.05, 1.0),
         "shaft_at": 28.0, "foot_l": (2.0, 14.0, 0.0), "foot_r": (-4.0, -14.0, 0.0)},
        {"at": 0.88, "foot_l": (1.0, 7.0, 6.0)},
        {"at": 0.96, "foot_l": (0.0, 0.0, 0.0), "foot_r": (-4.0, -14.0, 0.0)},
        {"at": 1.03, "foot_r": (-2.0, -7.0, 5.0)},
        {"at": 1.1, **NOTHING, **CARRIED},
    ]},
}
