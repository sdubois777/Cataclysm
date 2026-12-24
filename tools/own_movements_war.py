"""War's own clips, from key poses as in `tools/own_movements.py`, which says what each figure means.

`tools/generate_own_movements.py` makes them. `docs/Skill_Looks.md`, "War", says what each must show: a soldier at work, short, planted, no spin
for show. `tools/tests/test_own_movements.py` and `tools/tests/test_war_movements.py` ask for what each promises.

ALL ARE MADE FOR THE RIGHT HAND, the shield's too: the game plays a clip mirrored when its weapon is in the left hand. A SHIELD STANDS ACROSS THE
FOREARM and is held at its middle, so it faces where the forearm points, and `blade` is the way to its upper rim, 38 cm from the hand (read out
of `SK_Mannequin`'s sockets on 2026-12-23: the grip's Y points along the fingers in both hands).
"""
from __future__ import annotations

from own_movements import NOTHING

ARMS = {"by_key_r": 1.0, "by_key_l": 1.0}
#: Where the hands hang with nothing done, near the standing pose's.
SWORD = {"hand_r": (-28.0, 6.0, 98.0), "hand_l": (26.0, 16.0, 97.0), "blade": (0.0, 0.9, 0.3)}
SHIELD = {"hand_r": (-26.0, 14.0, 100.0), "hand_l": (26.0, 14.0, 97.0), "blade": (0.0, 0.3, 1.0)}

#: Bladestorm's two heights, the free arm tight to the chest in both.
WHIRL = {**NOTHING, **ARMS, "chest_turn": -14.0, "hand_l": (8.0, 26.0, 122.0)}
WHIRL_HIGH = {**WHIRL, "pelvis": (0.0, 0.0, -6.0), "lean": 2.0, "hand_r": (-52.0, 32.0, 142.0), "blade": (-0.8, 0.6, 0.06),
              "foot_l": (4.0, 6.0, 1.0), "foot_r": (-4.0, -6.0, 1.0)}
WHIRL_LOW = {**WHIRL, "pelvis": (0.0, -6.0, -30.0), "lean": 26.0, "hand_r": (-44.0, 44.0, 76.0), "blade": (-0.75, 0.65, -0.22),
             "foot_l": (8.0, 8.0, 1.0), "foot_r": (-8.0, -8.0, 1.0)}
#: Behind the shield, walking: shoulder and knee close to it.
BEHIND = {**ARMS, "pelvis": (0.0, -3.0, -20.0), "hips_turn": -10.0, "chest_turn": -4.0, "lean": 24.0, "hand_r": (-4.0, 45.0, 112.0),
          "hand_l": (30.0, 0.0, 100.0), "blade": (0.04, -0.12, 1.0), "foot_l": (4.0, 12.0, 0.0), "foot_r": (-4.0, -12.0, 0.0)}
#: Fortress: wide and low, going nowhere.
PLANTED = {**ARMS, "pelvis": (0.0, -4.0, -30.0), "hips_turn": 0.0, "chest_turn": 4.0, "lean": 18.0, "hand_r": (-6.0, 46.0, 100.0),
           "hand_l": (34.0, 6.0, 100.0), "blade": (0.02, -0.08, 1.0), "foot_l": (12.0, 12.0, 0.0), "foot_r": (-14.0, -8.0, 0.0)}
#: Shield Charge: the lower rim just over the floor. The legs are the running ones, because the body moves.
SHOVES = {**ARMS, "pelvis": (0.0, 0.0, -26.0), "hips_turn": -8.0, "chest_turn": 6.0, "lean": 48.0, "hand_r": (-2.0, 62.0, 72.0),
          "hand_l": (28.0, 6.0, 86.0), "blade": (0.0, -0.3, 1.0), "foot_l": (4.0, 14.0, 0.0), "foot_r": (-4.0, -22.0, 0.0)}
#: Lunge as it strikes: low, the right side far forward.
RUN_THROUGH = {**ARMS, "pelvis": (0.0, 32.0, -28.0), "hips_turn": 24.0, "chest_turn": 48.0, "lean": 26.0, "hand_r": (2.0, 106.0, 98.0),
               "hand_l": (44.0, -10.0, 94.0), "blade": (0.0, 1.0, 0.04), "foot_l": (4.0, -20.0, 0.0), "foot_r": (3.0, 80.0, 0.0)}


def breathes(held, sinks=1.6):
    """A held pose for two seconds, breathing once. It begins and ends the same, so it can follow itself."""
    low = {**held, "pelvis": (*held["pelvis"][:2], held["pelvis"][2] - sinks), "lean": held["lean"] + 1.5}
    return {"seconds": 2.0, "strike": None, "comes_from_another": True, "goes_on": True, "both_feet": True,
            "keys": [{"at": 0.0, **NOTHING, **held}, {"at": 1.0, **low}, {"at": 2.0, **held}]}


def whirl(held):
    """One turn in half a second in short, quick steps, and on for a fifth of one, over which the next turn blends in."""
    (lx, ly, _), (rx, ry, _) = held["foot_l"], held["foot_r"]
    steps = [{"at": 0.0625 * n, "foot_l": (lx, ly, 9.0 if n % 4 == 1 else 1.0), "foot_r": (rx, ry, 9.0 if n % 4 == 3 else 1.0)} for n in range(1, 11)]
    return {"seconds": 0.7, "strike": None, "comes_from_another": True, "goes_on": True, "both_feet": True,
            "keys": [{"at": 0.0, **held}, *steps, {"at": 0.7, **held, "spins": 504.0}]}


CLIPS = {
    # ------------------------------------------------------------------ THE SWORD: A TRAINED HAND, CLOSE AND QUICK
    # Basic attack, one: a cut from the right, falling a little, half a step into it.
    "PM_Own_Sword_CutRight": {"seconds": 0.7, "strike": 0.23, "keys": [
        {"at": 0.0, **NOTHING, **SWORD},
        {"at": 0.12, "pelvis": (-3.0, -5.0, -6.0), "hips_turn": -20.0, "chest_turn": -50.0, "lean": 3.0, **ARMS, "hand_r": (-50.0, -6.0, 138.0),
         "hand_l": (8.0, 38.0, 118.0), "blade": (-0.5, -0.6, 0.6), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.18, "foot_r": (0.0, 12.0, 5.0)},
        {"at": 0.23, "through": True, "pelvis": (0.0, 11.0, -11.0), "hips_turn": 8.0, "chest_turn": 18.0, "lean": 12.0, **ARMS,
         "hand_r": (-5.0, 72.0, 116.0), "hand_l": (36.0, 10.0, 108.0), "blade": (0.0, 1.0, -0.04), "foot_r": (0.0, 24.0, 0.0)},
        {"at": 0.34, "pelvis": (2.0, 11.0, -10.0), "hips_turn": 22.0, "chest_turn": 54.0, "lean": 10.0, **ARMS, "hand_r": (38.0, 46.0, 98.0),
         "hand_l": (40.0, -12.0, 104.0), "blade": (0.9, 0.4, -0.2), "foot_r": (0.0, 24.0, 0.0)},
        {"at": 0.52, "foot_r": (0.0, 12.0, 5.0)},
        {"at": 0.7, **NOTHING, **SWORD},
    ]},
    # Basic attack, two: the cut back, from the left. The feet stay.
    "PM_Own_Sword_CutLeft": {"seconds": 0.7, "strike": 0.22, "keys": [
        {"at": 0.0, **NOTHING, **SWORD},
        {"at": 0.12, "pelvis": (4.0, 0.0, -9.0), "hips_turn": 20.0, "chest_turn": 50.0, "lean": 8.0, **ARMS, "hand_r": (34.0, 28.0, 122.0),
         "hand_l": (40.0, -8.0, 106.0), "blade": (0.85, -0.3, 0.45)},
        {"at": 0.22, "through": True, "pelvis": (0.0, 9.0, -11.0), "hips_turn": -2.0, "chest_turn": 2.0, "lean": 11.0, **ARMS,
         "hand_r": (-6.0, 66.0, 114.0), "hand_l": (32.0, 14.0, 110.0), "blade": (0.0, 1.0, 0.0)},
        {"at": 0.33, "pelvis": (-3.0, 8.0, -9.0), "hips_turn": -20.0, "chest_turn": -44.0, "lean": 6.0, **ARMS, "hand_r": (-62.0, 18.0, 112.0),
         "hand_l": (16.0, 36.0, 116.0), "blade": (-0.95, 0.25, -0.05)},
        {"at": 0.7, **NOTHING, **SWORD},
    ]},
    # Combat Stance: the flat of the blade slapped on the small shield, then side-on, both fists ahead, the knees loose.
    "PM_Own_Sword_Stance": {"seconds": 1.0, "strike": None, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **SWORD},
        {"at": 0.14, "pelvis": (0.0, -1.0, -5.0), "chest_turn": 0.0, "lean": 2.0, **ARMS, "hand_l": (14.0, 40.0, 120.0), "hand_r": (-42.0, 24.0, 132.0),
         "blade": (0.1, 0.7, 0.7)},
        {"at": 0.24, "pelvis": (0.0, 0.0, -7.0), "chest_turn": 10.0, "lean": 5.0, **ARMS, "hand_l": (12.0, 40.0, 121.0), "hand_r": (-16.0, 36.0, 122.0),
         "blade": (0.65, 0.65, 0.35)},
        {"at": 0.31, "chest_turn": 6.0, "hand_l": (13.0, 40.0, 121.0), "hand_r": (-24.0, 36.0, 124.0), "blade": (0.45, 0.8, 0.4),
         "foot_l": (0.0, 0.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.37, "foot_l": (2.0, 9.0, 6.0)},
        {"at": 0.43, "foot_l": (4.0, 18.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.47, "pelvis": (0.0, 2.0, -15.0), "hips_turn": -26.0, "chest_turn": -34.0, "lean": 7.0, **ARMS, "hand_l": (14.0, 60.0, 124.0),
         "hand_r": (-22.0, 30.0, 116.0), "blade": (0.15, 1.0, 0.25), "foot_l": (4.0, 18.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.68, "pelvis": (0.0, 2.0, -17.0), "hips_turn": -26.0, "chest_turn": -34.0, "lean": 8.0, **ARMS, "hand_l": (14.0, 60.0, 122.0),
         "hand_r": (-22.0, 30.0, 114.0), "blade": (0.15, 1.0, 0.25), "foot_l": (4.0, 18.0, 0.0)},
        {"at": 0.82, "foot_l": (2.0, 9.0, 6.0)},
        {"at": 1.0, **NOTHING, **SWORD},
    ]},
    # Rending Strike: a long lunge, the shoulder behind the hilt; then a boot on the body, and the blade dragged out with the whole back.
    "PM_Own_Sword_Rend": {"seconds": 1.5, "strike": 0.42, "lifts": 58.0, "keys": [
        {"at": 0.0, **NOTHING, **SWORD},
        {"at": 0.24, "pelvis": (0.0, -11.0, -12.0), "hips_turn": -28.0, "chest_turn": -60.0, "lean": 4.0, **ARMS, "hand_r": (-34.0, -24.0, 110.0),
         "hand_l": (12.0, 42.0, 122.0), "blade": (0.05, 1.0, 0.05), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.33, "foot_r": (1.0, 44.0, 9.0)},
        {"at": 0.42, "pelvis": (0.0, 38.0, -27.0), "hips_turn": 24.0, "chest_turn": 48.0, "lean": 25.0, **ARMS, "hand_r": (2.0, 112.0, 108.0),
         "hand_l": (44.0, -10.0, 98.0), "blade": (0.0, 1.0, 0.0), "foot_r": (3.0, 82.0, 0.0), "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.62, "pelvis": (0.0, 41.0, -28.0), "hips_turn": 26.0, "chest_turn": 50.0, "lean": 27.0, **ARMS, "hand_r": (2.0, 114.0, 107.0),
         "hand_l": (44.0, -12.0, 98.0), "blade": (0.0, 1.0, 0.0), "foot_r": (3.0, 82.0, 0.0), "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.76, "foot_l": (-4.0, 46.0, 44.0)},
        {"at": 0.86, "pelvis": (-3.0, 34.0, -12.0), "hips_turn": 6.0, "chest_turn": 26.0, "lean": 4.0, **ARMS, "hand_r": (0.0, 94.0, 112.0),
         "hand_l": (42.0, 8.0, 112.0), "blade": (0.0, 1.0, -0.03), "foot_r": (3.0, 82.0, 0.0), "foot_l": (-8.0, 94.0, 54.0)},
        {"at": 1.02, "pelvis": (-4.0, 26.0, -14.0), "hips_turn": -14.0, "chest_turn": -46.0, "lean": -12.0, **ARMS, "hand_r": (-40.0, 26.0, 116.0),
         "hand_l": (28.0, 48.0, 118.0), "blade": (0.15, 1.0, -0.1), "foot_r": (3.0, 82.0, 0.0), "foot_l": (-8.0, 92.0, 52.0)},
        {"at": 1.2, "pelvis": (0.0, 24.0, -10.0), "hips_turn": -8.0, "chest_turn": -26.0, "lean": 4.0, **ARMS, "hand_r": (-46.0, 14.0, 88.0),
         "hand_l": (30.0, 26.0, 104.0), "blade": (-0.3, 0.9, -0.4), "foot_r": (3.0, 82.0, 0.0), "foot_l": (0.0, 40.0, 8.0)},
        {"at": 1.26, "foot_l": (0.0, 26.0, 0.0), "foot_r": (3.0, 82.0, 0.0)},
        {"at": 1.38, "foot_l": (0.0, 13.0, 4.0), "foot_r": (1.0, 40.0, 8.0)},
        {"at": 1.5, **NOTHING, **SWORD},
    ]},
    # Bladestorm as it begins, wound up to the right and round. FROM THE STRIKE ON ONE TURN TAKES HALF A SECOND, as in the two after it.
    "PM_Own_Sword_Whirl_Begin": {"seconds": 1.0, "strike": 0.26, "both_feet": True, "goes_on": True, "keys": [
        {"at": 0.0, **NOTHING, **SWORD},
        {"at": 0.13, "pelvis": (-3.0, -4.0, -12.0), "hips_turn": -26.0, "chest_turn": -60.0, "lean": 6.0, **ARMS, "hand_r": (-50.0, -14.0, 128.0),
         "hand_l": (8.0, 30.0, 122.0), "blade": (-0.6, -0.7, 0.2), "spins": 0.0},
        {"at": 0.26, **WHIRL_HIGH},
        *[{"at": 0.26 + 0.0625 * n, "foot_l": (4.0, 6.0, 9.0 if n % 4 == 1 else 1.0), "foot_r": (-4.0, -6.0, 9.0 if n % 4 == 3 else 1.0)}
          for n in range(1, 11)],
        {"at": 1.0, **WHIRL_HIGH, "spins": 532.8},
    ]},
    # Each further turn, low and high in turn: at the enemies' knees, and at their shoulders.
    "PM_Own_Sword_Whirl_Low": whirl(WHIRL_LOW),
    "PM_Own_Sword_Whirl_High": whirl(WHIRL_HIGH),
    # Lunge: one low, huge stride after another over up to eight meters, the sword arm locked at the hip. It ends as `_Thrust` strikes.
    "PM_Own_Sword_Stride": {"seconds": 0.3, "strike": None, "goes_on": True, "lifts": 32.0, "keys": [
        {"at": 0.0, **NOTHING, **SWORD},
        {"at": 0.1, "pelvis": (0.0, 8.0, -18.0), "hips_turn": -14.0, "chest_turn": -26.0, "lean": 36.0, **ARMS, "hand_r": (-30.0, -8.0, 92.0),
         "hand_l": (16.0, 46.0, 104.0), "blade": (0.05, 1.0, 0.05), "foot_l": (0.0, 44.0, 14.0), "foot_r": (0.0, -34.0, 24.0)},
        {"at": 0.2, "pelvis": (0.0, 14.0, -22.0), "hips_turn": -10.0, "chest_turn": -30.0, "lean": 38.0, **ARMS, "hand_r": (-30.0, -8.0, 90.0),
         "hand_l": (18.0, 44.0, 102.0), "blade": (0.05, 1.0, 0.05), "foot_l": (2.0, -30.0, 22.0), "foot_r": (2.0, 52.0, 16.0)},
        {"at": 0.3, **RUN_THROUGH},
    ]},
    # And its thrust, stopped dead against the body. Played from its strike.
    "PM_Own_Sword_Thrust": {"seconds": 0.9, "strike": 0.1, "both_feet": True, "comes_from_another": True, "keys": [
        {"at": 0.0, **NOTHING, **RUN_THROUGH, "chest_turn": -10.0, "hand_r": (-30.0, 24.0, 98.0), "hand_l": (22.0, 56.0, 104.0)},
        {"at": 0.1, **RUN_THROUGH},
        {"at": 0.17, **RUN_THROUGH, "pelvis": (0.0, 36.0, -31.0), "lean": 31.0, "hand_r": (2.0, 104.0, 95.0)},
        {"at": 0.36, **RUN_THROUGH, "pelvis": (0.0, 35.0, -30.0), "lean": 29.0, "hand_r": (2.0, 104.0, 96.0)},
        {"at": 0.52, "pelvis": (0.0, 22.0, -16.0), "hips_turn": -4.0, "chest_turn": -18.0, "lean": 8.0, **ARMS, "hand_r": (-34.0, 26.0, 100.0),
         "hand_l": (28.0, 24.0, 104.0), "blade": (0.0, 1.0, 0.0), "foot_l": (4.0, -20.0, 0.0), "foot_r": (3.0, 80.0, 0.0)},
        {"at": 0.62, "foot_l": (2.0, -8.0, 6.0), "foot_r": (3.0, 80.0, 0.0)},
        {"at": 0.7, "foot_l": (0.0, 0.0, 0.0), "foot_r": (2.0, 54.0, 6.0)},
        {"at": 0.9, **NOTHING, **SWORD},
    ]},
    # Skirmish: the free hand draws the short sword over the shoulder and hurls it, the long one low and behind.
    "PM_Own_Sword_Hurl": {"seconds": 0.8, "strike": 0.28, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **SWORD},
        {"at": 0.14, "pelvis": (2.0, -7.0, -7.0), "hips_turn": 16.0, "chest_turn": 38.0, "lean": -8.0, **ARMS, "hand_l": (30.0, -8.0, 168.0),
         "hand_r": (-24.0, 34.0, 92.0), "blade": (-0.1, 0.8, -0.5), "foot_l": (0.0, 0.0, 0.0)},
        {"at": 0.21, "foot_l": (0.0, 14.0, 6.0)},
        {"at": 0.28, "through": True, "pelvis": (0.0, 16.0, -14.0), "hips_turn": -12.0, "chest_turn": -30.0, "lean": 18.0, **ARMS,
         "hand_l": (4.0, 86.0, 142.0), "hand_r": (-42.0, -10.0, 84.0), "blade": (-0.3, 0.6, -0.6), "foot_l": (2.0, 28.0, 0.0)},
        {"at": 0.4, "pelvis": (-2.0, 17.0, -15.0), "hips_turn": -20.0, "chest_turn": -52.0, "lean": 24.0, **ARMS, "hand_l": (-20.0, 64.0, 94.0),
         "hand_r": (-44.0, -14.0, 84.0), "blade": (-0.3, 0.6, -0.6), "foot_l": (2.0, 28.0, 0.0)},
        {"at": 0.6, "foot_l": (1.0, 14.0, 6.0)},
        {"at": 0.8, **NOTHING, **SWORD},
    ]},
    # ------------------------------------------------------------------ THE SHIELD: A WALL THAT STRIKES BACK
    # Braced Guard: the shield pulled in, shoulder and knee behind it; and how it is held for as long as that lasts, over legs that walk.
    "PM_Own_Shield_Brace": {"seconds": 0.5, "strike": None, "goes_on": True, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **SHIELD},
        {"at": 0.1, "hand_r": (-18.0, 50.0, 116.0), "blade": (0.0, 0.1, 1.0), **ARMS, "foot_l": (2.0, 6.0, 5.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.18, "foot_l": (4.0, 12.0, 0.0), "foot_r": (-2.0, -6.0, 5.0)},
        {"at": 0.26, **BEHIND, "pelvis": (0.0, -5.0, -24.0)},
        {"at": 0.5, **BEHIND},
    ]},
    "PM_Own_Shield_Behind": breathes(BEHIND),
    # Shield Bash: one stamping step, the hips turn in, and the rim drives up from the knee under the chin.
    "PM_Own_Shield_Rise": {"seconds": 1.1, "strike": 0.42, "lifts": 26.0, "keys": [
        {"at": 0.0, **NOTHING, **SHIELD},
        {"at": 0.2, "pelvis": (-3.0, -8.0, -24.0), "hips_turn": -26.0, "chest_turn": -44.0, "lean": 28.0, **ARMS, "hand_r": (-34.0, 10.0, 64.0),
         "hand_l": (16.0, 34.0, 104.0), "blade": (0.0, 0.75, 0.65), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.29, "foot_r": (0.0, 24.0, 20.0)},
        {"at": 0.36, "pelvis": (-1.0, 14.0, -26.0), "hips_turn": -8.0, "chest_turn": -14.0, "lean": 22.0, **ARMS, "hand_r": (-22.0, 46.0, 82.0),
         "hand_l": (24.0, 24.0, 104.0), "blade": (0.0, 0.75, 0.65), "foot_r": (0.0, 46.0, 0.0)},
        {"at": 0.42, "through": True, "pelvis": (0.0, 25.0, -9.0), "hips_turn": 16.0, "chest_turn": 34.0, "lean": 2.0, **ARMS, "hand_r": (-6.0, 92.0, 138.0),
         "hand_l": (42.0, 2.0, 106.0), "blade": (0.0, 0.7, 0.7), "foot_r": (0.0, 46.0, 0.0)},
        {"at": 0.5, "pelvis": (0.0, 24.0, -6.0), "hips_turn": 18.0, "chest_turn": 38.0, "lean": -8.0, **ARMS, "hand_r": (-8.0, 80.0, 166.0),
         "hand_l": (44.0, -4.0, 106.0), "blade": (0.0, 0.35, 0.95), "foot_r": (0.0, 46.0, 0.0)},
        {"at": 0.68, "pelvis": (0.0, 20.0, -12.0), "hips_turn": 6.0, "chest_turn": 12.0, "lean": 8.0, **ARMS, "hand_r": (-10.0, 58.0, 118.0),
         "hand_l": (34.0, 10.0, 104.0), "blade": (0.0, 0.1, 1.0), "foot_r": (0.0, 46.0, 0.0)},
        {"at": 0.88, "foot_r": (0.0, 22.0, 7.0)},
        {"at": 1.1, **NOTHING, **SHIELD},
    ]},
    # Fortress: stamps left, stamps right, sinks the hips behind the shield; and how it stands until that ends.
    "PM_Own_Shield_Plant": {"seconds": 1.0, "strike": 0.62, "goes_on": True, "lifts": 30.0, "keys": [
        {"at": 0.0, **NOTHING, **SHIELD},
        {"at": 0.14, "pelvis": (-5.0, 0.0, -2.0), "lean": 2.0, **ARMS, "hand_r": (-14.0, 40.0, 116.0), "hand_l": (30.0, 10.0, 102.0), "blade": (0.0, 0.0, 1.0),
         "foot_l": (8.0, 8.0, 26.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.24, "pelvis": (0.0, 1.0, -11.0), "lean": 10.0, "foot_l": (12.0, 12.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.38, "pelvis": (6.0, 0.0, -4.0), "lean": 4.0, **ARMS, "hand_r": (-12.0, 42.0, 128.0), "hand_l": (32.0, 8.0, 102.0), "blade": (0.0, 0.0, 1.0),
         "foot_l": (12.0, 12.0, 0.0), "foot_r": (-9.0, -2.0, 26.0)},
        {"at": 0.48, "pelvis": (0.0, 0.0, -14.0), "lean": 10.0, "hand_r": (-10.0, 42.0, 132.0), "foot_l": (12.0, 12.0, 0.0), "foot_r": (-14.0, -8.0, 0.0)},
        {"at": 0.62, **PLANTED, "pelvis": (0.0, -3.0, -35.0), "lean": 24.0, "hand_r": (-6.0, 48.0, 90.0)},
        {"at": 1.0, **PLANTED},
    ]},
    "PM_Own_Shield_Stand": breathes(PLANTED),
    # Shield Charge: how the upper body is held behind the raised shield while the legs run, a jolt at every step; and the heave at the end.
    "PM_Own_Shield_Run": {"seconds": 0.6, "strike": None, "comes_from_another": True, "goes_on": True, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **SHOVES},
        {"at": 0.15, "pelvis": (2.0, 0.0, -28.5), "chest_turn": 11.0, "lean": 50.0, "hand_r": (-3.0, 60.0, 70.0)},
        {"at": 0.3, "pelvis": (0.0, 0.0, -26.0), "chest_turn": 6.0, "lean": 48.0, "hand_r": (-2.0, 62.0, 72.0)},
        {"at": 0.45, "pelvis": (-2.0, 0.0, -28.5), "chest_turn": 1.0, "lean": 50.0, "hand_r": (-1.0, 60.0, 70.0)},
        {"at": 0.6, **SHOVES},
    ]},
    "PM_Own_Shield_Heave": {"seconds": 0.9, "strike": 0.13, "comes_from_another": True, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **SHOVES},
        {"at": 0.13, "through": True, "pelvis": (0.0, 8.0, -14.0), "hips_turn": 4.0, "chest_turn": 14.0, "lean": 16.0, **ARMS, "hand_r": (-6.0, 74.0, 130.0),
         "hand_l": (36.0, 4.0, 104.0), "blade": (0.0, 0.55, 0.85), "foot_l": (4.0, 14.0, 0.0), "foot_r": (-4.0, -22.0, 0.0)},
        {"at": 0.22, "pelvis": (0.0, 9.0, -5.0), "hips_turn": 8.0, "chest_turn": 24.0, "lean": -12.0, **ARMS, "hand_r": (-10.0, 44.0, 184.0),
         "hand_l": (42.0, -2.0, 106.0), "blade": (0.0, 0.1, 1.0), "foot_l": (4.0, 14.0, 0.0), "foot_r": (-4.0, -22.0, 0.0)},
        {"at": 0.4, "pelvis": (0.0, 6.0, -8.0), "hips_turn": 4.0, "chest_turn": 14.0, "lean": -4.0, **ARMS, "hand_r": (-14.0, 54.0, 150.0),
         "hand_l": (38.0, 2.0, 104.0), "blade": (0.0, 0.1, 1.0), "foot_l": (4.0, 14.0, 0.0), "foot_r": (-4.0, -22.0, 0.0)},
        {"at": 0.54, "foot_r": (-2.0, -10.0, 6.0), "foot_l": (4.0, 14.0, 0.0)},
        {"at": 0.64, "foot_r": (0.0, 0.0, 0.0), "foot_l": (4.0, 14.0, 0.0)},
        {"at": 0.76, "foot_l": (2.0, 7.0, 5.0)},
        {"at": 0.9, **NOTHING, **SHIELD},
    ]},
    # Shield Wall: the rim rammed into the floor, one kick to the left and one to the right, each at a board that folds out.
    "PM_Own_Shield_Wall": {"seconds": 1.2, "strike": 0.3, "lifts": 22.0, "keys": [
        {"at": 0.0, **NOTHING, **SHIELD},
        {"at": 0.17, "pelvis": (0.0, -3.0, 0.0), "lean": -10.0, **ARMS, "hand_r": (-10.0, 38.0, 158.0), "hand_l": (30.0, 14.0, 106.0),
         "blade": (0.0, 0.0, 1.0)},
        {"at": 0.3, "pelvis": (0.0, -6.0, -50.0), "chest_turn": 4.0, "lean": 56.0, **ARMS, "hand_r": (-4.0, 52.0, 39.0), "hand_l": (32.0, 10.0, 90.0),
         "blade": (0.0, -0.05, 1.0), "foot_l": (0.0, 0.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.42, "pelvis": (-5.0, 2.0, -30.0), "lean": 46.0, "hand_r": (-4.0, 60.0, 41.0), "foot_l": (4.0, 10.0, 16.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.52, "pelvis": (-6.0, 1.0, -29.0), "lean": 44.0, "foot_l": (36.0, 38.0, 16.0)},
        {"at": 0.64, "pelvis": (0.0, 2.0, -30.0), "foot_l": (2.0, 2.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.72, "foot_r": (-4.0, 12.0, 16.0), "foot_l": (2.0, 2.0, 0.0)},
        {"at": 0.82, "pelvis": (6.0, 1.0, -29.0), "lean": 44.0, **ARMS, "hand_r": (-4.0, 60.0, 41.0), "blade": (0.0, -0.05, 1.0), "foot_r": (-36.0, 52.0, 16.0)},
        {"at": 0.94, "pelvis": (0.0, 1.0, -16.0), "foot_r": (0.0, 2.0, 0.0), "foot_l": (2.0, 2.0, 0.0)},
        {"at": 1.2, **NOTHING, **SHIELD},
    ]},
    # ------------------------------------------------------------------ THE AURA, WITH ANY WEAPON
    # Blood and Iron: two stamps in marching step, the free fist pressed to the chest.
    "PM_Own_March_Stamp": {"seconds": 1.0, "strike": 0.28, "lifts": 34.0, "keys": [
        {"at": 0.0, **NOTHING, **SWORD},
        {"at": 0.17, "pelvis": (-4.0, 0.0, 1.0), "lean": -2.0, **ARMS, "hand_l": (22.0, 40.0, 116.0), "hand_r": (-30.0, 12.0, 100.0), "blade": (0.0, 0.35, 0.95),
         "foot_l": (0.0, 12.0, 30.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.28, "pelvis": (0.0, 1.0, -7.0), "lean": 5.0, "hand_l": (4.0, 24.0, 128.0), "foot_l": (0.0, 2.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.46, "pelvis": (4.0, 0.0, 1.0), "lean": -2.0, **ARMS, "hand_l": (4.0, 23.0, 129.0), "hand_r": (-30.0, 12.0, 100.0), "blade": (0.0, 0.35, 0.95),
         "foot_l": (0.0, 2.0, 0.0), "foot_r": (0.0, 14.0, 30.0)},
        {"at": 0.57, "pelvis": (0.0, 1.0, -8.0), "lean": 5.0, "foot_l": (0.0, 2.0, 0.0), "foot_r": (0.0, 2.0, 0.0)},
        {"at": 0.74, "pelvis": (0.0, 0.0, -3.0), "lean": 0.0, **ARMS, "hand_l": (4.0, 23.0, 129.0), "hand_r": (-30.0, 12.0, 100.0), "blade": (0.0, 0.35, 0.95),
         "foot_l": (0.0, 1.0, 0.0), "foot_r": (0.0, 1.0, 0.0)},
        {"at": 1.0, **NOTHING, **SWORD},
    ]},
}
