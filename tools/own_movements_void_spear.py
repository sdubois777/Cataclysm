"""The clips of the Void's spear, from key poses as in `tools/own_movements.py`, which says what each figure means.

`docs/Skill_Looks.md`, "Void", "Spear", says what each must show, and `tools/tests/test_void_spear_look.py` asks for it. THE POINT is 154 cm ahead of the right hand,
as `tools/own_movements_war_spear.py` has it. `Spear_Pull_In` THE PLAYER'S OWN BODY NEVER PLAYS: it is for the copy of it that shrinks to a point (`ACataclysmVioletPoint`).
"""
from __future__ import annotations

from own_movements import CARRIED, HELD, NOTHING

REST = {**NOTHING, **CARRIED, "shaft_at": 46.0}
#: Both arms by their keys, and neither hand tied to the other's shaft.
ARMS = {"by_key_r": 1.0, "by_key_l": 1.0, "on_shaft": 0.0}
#: LONG DARK: bent over the shaft, the point on the floor a body's length ahead. The game draws the scratch a meter and a half from the left foot, which the whole body
#: turns on (`CataclysmVoidSpearLook.cpp`), and as quickly as this turns.
POINT_DOWN = {**NOTHING, **HELD, "turns_on_left": 1.0, "pelvis": (0.0, 2.0, -18.0), "hips_turn": 4.0, "chest_turn": 8.0, "lean": 26.0, "hand_r": (-10.0, 26.0, 88.0),
              "blade": (0.09, 1.0, -0.69), "shaft_at": 40.0}
SCRATCH_FROM, SCRATCH_TO = 0.15, 0.65
#: LANCE OF NOTHING: as far ahead as a body reaches, both hands closed round the shaft.
LUNGED = {**NOTHING, **HELD, "pelvis": (0.0, 32.0, -40.0), "hips_turn": 8.0, "chest_turn": 18.0, "lean": 30.0, "hand_r": (-4.0, 90.0, 104.0), "blade": (0.02, 1.0, 0.03),
          "shaft_at": -4.0, "foot_l": (6.0, 74.0, 0.0), "foot_r": (-4.0, -10.0, 0.0)}
#: AXIS is out of the hand so long before the blow: the game shows it flying for that time (`FCataclysmVoidSpearLook::ThrownSeconds`).
FLIES_FOR = 0.12
CAUGHT = 0.2

CLIPS = {
    # Long Dark: the point goes down to the floor, and the body turns once with it.
    "PM_Own_Spear_Circle": {"seconds": 1.1, "strike": SCRATCH_FROM, "upright": True, "keys": [
        {"at": 0.0, **REST},
        {"at": SCRATCH_FROM, **POINT_DOWN, "foot_r": (-6.0, -10.0, 5.0), "spins": 0.0},
        {"at": 0.4, "foot_r": (-10.0, -12.0, 9.0)},
        {"at": SCRATCH_TO, **POINT_DOWN, "foot_r": (-6.0, -8.0, 4.0), "spins": 360.0},
        {"at": 0.7, "foot_r": (-5.0, -8.0, 0.0)},
        {"at": 0.84, "foot_r": (-3.0, -4.0, 4.0)},
        {"at": 1.1, **REST, "turns_on_left": 1.0, "spins": 360.0},
    ]},
    # Lance of Nothing: a long lunge with both hands, and held there while the tear runs on.
    "PM_Own_Spear_Long": {"seconds": 1.1, "strike": 0.34, "keys": [
        {"at": 0.0, **REST},
        {"at": 0.2, "pelvis": (-4.0, -14.0, -20.0), "hips_turn": -28.0, "chest_turn": -66.0, "lean": 2.0, **HELD, "hand_r": (-38.0, -28.0, 110.0), "blade": (0.2, 1.0, 0.0),
         "shaft_at": 50.0, "foot_l": (0.0, 4.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.27, "foot_l": (4.0, 40.0, 8.0), "foot_r": (-2.0, -5.0, 1.5)},
        {"at": 0.34, **LUNGED},
        {"at": 0.62, **LUNGED, "pelvis": (0.0, 34.0, -41.0), "lean": 32.0, "hand_r": (-4.0, 92.0, 103.0)},
        {"at": 0.84, "foot_l": (3.0, 36.0, 9.0), "foot_r": (-2.0, -5.0, 1.5)},
        {"at": 1.1, **REST},
    ]},
    # Axis: far back, the spear over the head with its point down, and steeply down with the whole body after it.
    "PM_Own_Spear_Steep": {"seconds": 1.2, "strike": 0.34 + FLIES_FOR, "both_feet": True, "upright": True, "keys": [
        {"at": 0.0, **REST},
        {"at": 0.14, "foot_l": (2.0, 10.0, 7.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.25, "pelvis": (-2.0, -14.0, -12.0), "hips_turn": -18.0, "chest_turn": -50.0, "lean": -30.0, **ARMS, "hand_r": (-34.0, -30.0, 186.0), "hand_l": (14.0, 46.0, 158.0),
         "blade": (0.05, 0.8, -0.6), "foot_l": (4.0, 18.0, 0.0)},
        {"at": 0.34, "through": True, "pelvis": (0.0, 8.0, -12.0), "hips_turn": 2.0, "chest_turn": 2.0, "lean": 12.0, **ARMS, "hand_r": (-10.0, 62.0, 170.0), "hand_l": (34.0, 20.0, 118.0),
         "blade": (0.0, 0.5, -0.9), "foot_l": (4.0, 18.0, 0.0)},
        {"at": 0.46, "pelvis": (0.0, 16.0, -32.0), "hips_turn": 14.0, "chest_turn": 40.0, "lean": 44.0, **ARMS, "hand_r": (14.0, 68.0, 76.0), "hand_l": (42.0, -12.0, 104.0),
         "blade": (0.1, 0.6, -0.8), "foot_l": (4.0, 18.0, 0.0), "foot_r": (-4.0, -4.0, 0.0)},
        {"at": 0.72, "pelvis": (0.0, 16.0, -33.0), "hips_turn": 14.0, "chest_turn": 40.0, "lean": 45.0, **ARMS, "hand_r": (14.0, 67.0, 75.0), "hand_l": (42.0, -12.0, 103.0),
         "blade": (0.1, 0.6, -0.8), "foot_l": (4.0, 18.0, 0.0), "foot_r": (-4.0, -4.0, 0.0)},
        {"at": 0.95, "foot_l": (2.0, 9.0, 7.0), "foot_r": (-2.0, -2.0, 1.0)},
        {"at": 1.2, **REST},
    ]},
    # And pulled back: the empty hands reach for it and are thrown back with it, the chest turning away from everybody it drags.
    "PM_Own_Spear_Recall": {"seconds": 0.9, "strike": None, "upright": True, "keys": [
        {"at": 0.0, **REST},
        {"at": 0.09, "pelvis": (0.0, 8.0, -12.0), "hips_turn": 4.0, "chest_turn": 14.0, "lean": 20.0, **ARMS, "hand_r": (-10.0, 66.0, 118.0), "hand_l": (14.0, 58.0, 112.0), "blade": (0.0, 1.0, 0.1)},
        {"at": CAUGHT, "through": True, "pelvis": (0.0, -6.0, -20.0), "hips_turn": -8.0, "chest_turn": -30.0, "lean": -6.0, **ARMS, "hand_r": (-34.0, 16.0, 120.0), "hand_l": (2.0, 34.0, 118.0),
         "blade": (0.1, 1.0, 0.1)},
        {"at": 0.3, "pelvis": (0.0, -12.0, -24.0), "hips_turn": -16.0, "chest_turn": -60.0, "lean": -14.0, **ARMS, "hand_r": (-46.0, -14.0, 120.0), "hand_l": (-14.0, 22.0, 120.0), "blade": (0.1, 1.0, 0.2)},
        {"at": 0.42, "pelvis": (0.0, -12.0, -24.0), "chest_turn": -58.0, "lean": -13.0, **ARMS, "hand_r": (-46.0, -12.0, 120.0), "hand_l": (-14.0, 22.0, 119.0), "blade": (0.1, 1.0, 0.25)},
        {"at": 0.9, **REST},
    ]},
    # Vanishing Point, at the place that is left: the arms are drawn in and the whole body curls round them. THE COPY'S.
    "PM_Own_Spear_Pull_In": {"seconds": 8 / 30, "strike": None, "goes_on": True, "upright": True, "keys": [
        {"at": 0.0, **REST},
        {"at": 0.1, "pelvis": (0.0, -2.0, -8.0), "lean": 12.0, **ARMS, "hand_r": (-16.0, 30.0, 122.0), "hand_l": (14.0, 30.0, 122.0), "blade": (0.1, 0.3, 1.0)},
        {"at": 8 / 30, "pelvis": (0.0, -4.0, -40.0), "hips_turn": 0.0, "chest_turn": 0.0, "lean": 52.0, **ARMS, "hand_r": (-6.0, 32.0, 88.0), "hand_l": (8.0, 32.0, 90.0), "blade": (0.1, 0.3, 1.0)},
    ]},
    # And at the other: still drawn in as it comes, then both arms and the chest are thrown open.
    "PM_Own_Spear_Opens": {"seconds": 0.8, "strike": None, "comes_from_another": True, "upright": True, "keys": [
        {"at": 0.0, **NOTHING, "pelvis": (0.0, -2.0, -26.0), "lean": 36.0, **ARMS, "hand_r": (-10.0, 32.0, 102.0), "hand_l": (10.0, 32.0, 104.0), "blade": (0.1, 0.4, 1.0)},
        {"at": 0.1, "pelvis": (0.0, -2.0, -26.0), "lean": 34.0, **ARMS, "hand_r": (-10.0, 32.0, 103.0), "hand_l": (10.0, 32.0, 105.0), "blade": (0.1, 0.4, 1.0)},
        {"at": 0.26, "pelvis": (0.0, 2.0, -4.0), "chest_turn": 0.0, "lean": -16.0, **ARMS, "hand_r": (-68.0, 2.0, 136.0), "hand_l": (68.0, 4.0, 138.0), "blade": (-0.6, 0.35, 0.7)},
        {"at": 0.42, "pelvis": (0.0, 2.0, -5.0), "lean": -14.0, **ARMS, "hand_r": (-68.0, 2.0, 134.0), "hand_l": (68.0, 4.0, 136.0), "blade": (-0.6, 0.35, 0.7)},
        {"at": 0.8, **REST},
    ]},
    # Anchor: drawn back at the hip and thrown level, the hips and the left foot going with it.
    "PM_Own_Spear_Hip": {"seconds": 1.0, "strike": 0.3, "both_feet": True, "upright": True, "keys": [
        {"at": 0.0, **REST},
        {"at": 0.18, "pelvis": (-4.0, -10.0, -18.0), "hips_turn": -26.0, "chest_turn": -74.0, "lean": 8.0, **ARMS, "hand_r": (-42.0, -34.0, 100.0), "hand_l": (4.0, 48.0, 118.0),
         "blade": (0.1, 1.0, 0.03), "foot_l": (0.0, 2.0, 0.0)},
        {"at": 0.24, "foot_l": (3.0, 24.0, 7.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.3, "through": True, "pelvis": (0.0, 20.0, -26.0), "hips_turn": 6.0, "chest_turn": 8.0, "lean": 18.0, **ARMS, "hand_r": (-12.0, 78.0, 102.0), "hand_l": (40.0, 2.0, 106.0),
         "blade": (0.0, 1.0, 0.0), "foot_l": (5.0, 46.0, 0.0), "foot_r": (-3.0, -4.0, 0.0)},
        {"at": 0.42, "pelvis": (2.0, 24.0, -28.0), "hips_turn": 20.0, "chest_turn": 52.0, "lean": 20.0, **ARMS, "hand_r": (28.0, 72.0, 104.0), "hand_l": (42.0, -18.0, 102.0),
         "blade": (0.4, 1.0, 0.0), "foot_l": (5.0, 46.0, 0.0), "foot_r": (-3.0, -4.0, 0.0)},
        {"at": 0.56, "pelvis": (2.0, 24.0, -28.0), "hips_turn": 20.0, "chest_turn": 50.0, "lean": 19.0, **ARMS, "hand_r": (28.0, 70.0, 103.0), "hand_l": (42.0, -18.0, 101.0),
         "blade": (0.4, 1.0, 0.0), "foot_l": (5.0, 46.0, 0.0), "foot_r": (-3.0, -4.0, 0.0)},
        {"at": 0.78, "foot_l": (2.0, 22.0, 8.0), "foot_r": (-1.5, -2.0, 1.0)},
        {"at": 1.0, **REST},
    ]},
}
