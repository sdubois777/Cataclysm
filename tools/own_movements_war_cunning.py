"""The clips of War's Dagger and Whip, from key poses as in `tools/own_movements.py`, which says what each figure means.

`tools/generate_own_movements.py` makes them. `docs/Skill_Looks.md`, "War", says what each must show, and `tools/tests/test_own_movements.py` and
`tools/tests/test_war_cunning_movements.py` ask for what each promises. The Dagger's three basic cuts are the Countess's, and the Whip's crack over the head
and the low one from the side are those of `own_movements_void.py`.
"""
from __future__ import annotations

from own_movements import NOTHING
from own_movements_demonic import ARMS
from own_movements_void import WHIP

#: The dagger at rest, as the other clips of a dagger begin and end.
KNIFE = {"hand_r": (-30.0, 0.0, 95.0), "hand_l": (25.0, 15.0, 100.0), "blade": (0.0, 1.0, 0.3)}
#: What the hands do while Death by a Thousand Cuts runs, as each dodge ends: low, turned half away, the blade before the belly.
WARY = {"pelvis": (0.0, 0.0, -12.0), "hips_turn": -10.0, "chest_turn": -22.0, "lean": 14.0, **ARMS, "hand_r": (-20.0, 34.0, 104.0),
        "hand_l": (16.0, 34.0, 122.0), "blade": (0.4, 0.9, 0.1)}
#: Whirlwind of Steel: both hands on the handle before the belly, the hips far back against the pull of the lash.
PULLED = {**NOTHING, **ARMS, "pelvis": (0.0, -20.0, -20.0), "hips_turn": 0.0, "chest_turn": 0.0, "lean": -28.0, "hand_r": (-7.0, 58.0, 122.0),
          "hand_l": (7.0, 50.0, 120.0), "blade": (0.0, 1.0, 0.06), "foot_l": (6.0, 10.0, 1.0), "foot_r": (-6.0, -2.0, 1.0)}
#: Whip Swing in the air: hanging far out from the hook, both hands on the lash high before the head, both legs ahead.
HANGS = {"pelvis": (0.0, 6.0, -16.0), "hips_turn": 0.0, "chest_turn": 0.0, "lean": -40.0, **ARMS, "hand_r": (-8.0, 36.0, 172.0),
         "hand_l": (8.0, 30.0, 162.0), "blade": (0.0, 0.75, 0.65), "foot_l": (8.0, 58.0, 38.0), "foot_r": (-8.0, 52.0, 34.0)}
#: And as it ends: both boots hit wide apart, the body behind them.
KICKED = {"pelvis": (0.0, -4.0, -32.0), "hips_turn": 0.0, "chest_turn": 0.0, "lean": -12.0, **ARMS, "hand_r": (-22.0, 40.0, 140.0),
          "hand_l": (20.0, 38.0, 136.0), "blade": (-0.1, 0.8, 0.5), "foot_l": (15.0, 36.0, 0.0), "foot_r": (-15.0, 30.0, 0.0)}


def storm(at: float, until: float, turns: float) -> list[dict]:
    """The feet of one who turns on the spot, step over step: four steps to a turn."""
    steps = round(turns * 8)
    return [{"at": at + (until - at) * n / steps, "foot_l": (6.0, 10.0, 10.0 if n % 4 == 1 else 1.0), "foot_r": (-6.0, -2.0, 10.0 if n % 4 == 3 else 1.0)}
            for n in range(1, steps)]


CLIPS = {
    # ------------------------------------------------------------------------------------------------------------------------- THE DAGGER
    # Smoke Bomb: a clay pot out of the free hand, smashed down at the own boots, and that forearm thrown over the mouth. The legs go on walking.
    "PM_Own_Dagger_Smash": {"seconds": 1.0, "strike": 0.24, "keys": [
        {"at": 0.0, **NOTHING, **KNIFE},
        {"at": 0.13, "chest_turn": 14.0, "lean": -6.0, **ARMS, "hand_r": (-38.0, 12.0, 104.0), "hand_l": (30.0, 18.0, 182.0), "blade": (-0.2, 1.0, 0.2)},
        {"at": 0.24, "pelvis": (0.0, -4.0, -20.0), "chest_turn": -16.0, "lean": 40.0, **ARMS, "hand_r": (-44.0, 0.0, 92.0), "hand_l": (14.0, 46.0, 56.0), "blade": (-0.4, 0.9, 0.1)},
        {"at": 0.32, "pelvis": (0.0, -4.0, -19.0), "chest_turn": -16.0, "lean": 38.0, **ARMS, "hand_r": (-44.0, 0.0, 92.0), "hand_l": (16.0, 45.0, 60.0), "blade": (-0.4, 0.9, 0.1)},
        {"at": 0.5, "pelvis": (0.0, 0.0, -6.0), "chest_turn": -20.0, "lean": 14.0, **ARMS, "hand_r": (-38.0, 14.0, 104.0), "hand_l": (-14.0, 32.0, 148.0), "blade": (-0.2, 1.0, 0.1)},
        {"at": 0.76, "chest_turn": -18.0, "lean": 13.0, **ARMS, "hand_r": (-38.0, 14.0, 104.0), "hand_l": (-14.0, 31.0, 152.0), "blade": (-0.2, 1.0, 0.1)},
        {"at": 1.0, **NOTHING, **KNIFE},
    ]},
    # AND A THROW OF THE FREE HAND, from below, for the pot of Smoke Bomb and the mine of Proximity Mine with their enchantments.
    "PM_Own_Dagger_Lobs": {"seconds": 0.9, "strike": 0.32, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **KNIFE},
        {"at": 0.17, "pelvis": (2.0, -6.0, -14.0), "hips_turn": 14.0, "chest_turn": 40.0, "lean": 20.0, **ARMS, "hand_r": (-20.0, 42.0, 116.0),
         "hand_l": (44.0, -34.0, 82.0), "blade": (0.1, 1.0, 0.1), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.25, "foot_r": (-2.0, 16.0, 7.0)},
        {"at": 0.32, "through": True, "pelvis": (0.0, 10.0, -16.0), "hips_turn": -8.0, "chest_turn": -16.0, "lean": 16.0, **ARMS, "hand_r": (-46.0, 0.0, 100.0),
         "hand_l": (14.0, 72.0, 104.0), "blade": (-0.4, 0.9, 0.1), "foot_r": (-4.0, 32.0, 0.0)},
        {"at": 0.45, "pelvis": (0.0, 11.0, -12.0), "hips_turn": -12.0, "chest_turn": -28.0, "lean": 6.0, **ARMS, "hand_r": (-48.0, -4.0, 98.0),
         "hand_l": (4.0, 60.0, 156.0), "blade": (-0.4, 0.9, 0.1), "foot_r": (-4.0, 32.0, 0.0)},
        {"at": 0.68, "foot_r": (-2.0, 14.0, 7.0)},
        {"at": 0.9, **NOTHING, **KNIFE},
    ]},
    # Gut Wire: one peg stabbed in on the left, a wide low lunge across to the right with the wire running out, the second peg, and back.
    "PM_Own_Dagger_Wire": {"seconds": 1.2, "strike": 0.62, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **KNIFE},
        {"at": 0.14, "pelvis": (6.0, 0.0, -20.0), "hips_turn": 12.0, "chest_turn": 30.0, "lean": 14.0, **ARMS, "hand_r": (-8.0, 40.0, 112.0),
         "hand_l": (40.0, 26.0, 118.0), "blade": (0.4, 0.9, -0.2), "foot_l": (6.0, 4.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.27, "pelvis": (12.0, 0.0, -56.0), "hips_turn": 14.0, "chest_turn": 34.0, "lean": 56.0, **ARMS, "hand_r": (0.0, 40.0, 72.0),
         "hand_l": (48.0, 46.0, 22.0), "blade": (0.5, 0.8, -0.3), "foot_l": (10.0, 10.0, 0.0), "foot_r": (-2.0, -4.0, 0.0)},
        {"at": 0.36, "pelvis": (12.0, 0.0, -56.0), "hips_turn": 14.0, "chest_turn": 34.0, "lean": 56.0, "hand_l": (48.0, 46.0, 22.0), "foot_r": (-2.0, -4.0, 0.0)},
        {"at": 0.48, "pelvis": (0.0, 0.0, -46.0), "foot_r": (-24.0, 2.0, 8.0)},
        {"at": 0.62, "pelvis": (-14.0, 0.0, -58.0), "hips_turn": -16.0, "chest_turn": -38.0, "lean": 56.0, **ARMS, "hand_r": (-58.0, 46.0, 28.0),
         "hand_l": (4.0, 44.0, 66.0), "blade": (-0.1, 0.3, -0.95), "foot_l": (10.0, 10.0, 0.0), "foot_r": (-44.0, 4.0, 0.0)},
        {"at": 0.74, "pelvis": (-14.0, 0.0, -58.0), "hips_turn": -16.0, "chest_turn": -38.0, "lean": 56.0, "hand_r": (-58.0, 46.0, 28.0),
         "hand_l": (4.0, 44.0, 66.0), "blade": (-0.1, 0.3, -0.95), "foot_r": (-44.0, 4.0, 0.0)},
        {"at": 0.88, "pelvis": (-4.0, -10.0, -22.0), "hips_turn": -6.0, "chest_turn": -14.0, "lean": 4.0, **ARMS, "hand_r": (-34.0, 30.0, 112.0),
         "hand_l": (24.0, 34.0, 114.0), "blade": (0.0, 1.0, 0.2), "foot_l": (10.0, 10.0, 0.0), "foot_r": (-22.0, 0.0, 9.0)},
        {"at": 0.98, "foot_l": (6.0, 5.0, 6.0), "foot_r": (-6.0, 0.0, 0.0)},
        {"at": 1.2, **NOTHING, **KNIFE},
    ]},
    # Death by a Thousand Cuts: once round on the spot, bent low, the free hand slinging a pot out at each fifth of the turn.
    "PM_Own_Dagger_Slings": {"seconds": 1.0, "strike": 0.18, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **KNIFE},
        {"at": 0.12, "pelvis": (2.0, 0.0, -18.0), "hips_turn": 20.0, "chest_turn": 44.0, "lean": 24.0, **ARMS, "hand_r": (-4.0, 38.0, 100.0),
         "hand_l": (48.0, -6.0, 92.0), "blade": (0.6, 0.8, 0.0), "spins": 0.0},
        {"at": 0.18, "hand_l": (58.0, 18.0, 74.0)},
        {"at": 0.22, "foot_l": (4.0, 6.0, 10.0), "foot_r": (-4.0, -6.0, 1.0)},
        {"at": 0.26, "hand_l": (40.0, 0.0, 96.0)},
        {"at": 0.34, "pelvis": (0.0, 0.0, -24.0), "hips_turn": 0.0, "chest_turn": 6.0, "lean": 28.0, "hand_r": (-30.0, 34.0, 96.0), "hand_l": (58.0, 18.0, 74.0),
         "blade": (0.0, 1.0, 0.0), "foot_l": (4.0, 6.0, 1.0), "foot_r": (-4.0, -6.0, 10.0)},
        {"at": 0.42, "hand_l": (40.0, 0.0, 96.0)},
        {"at": 0.46, "foot_l": (4.0, 6.0, 10.0), "foot_r": (-4.0, -6.0, 1.0)},
        {"at": 0.5, "hand_l": (58.0, 18.0, 74.0)},
        {"at": 0.6, "pelvis": (0.0, 0.0, -20.0), "chest_turn": -14.0, "lean": 20.0, "hand_r": (-40.0, 26.0, 100.0), "hand_l": (40.0, 20.0, 104.0),
         "blade": (-0.2, 1.0, 0.1), "foot_l": (4.0, 6.0, 0.0), "foot_r": (-4.0, -6.0, 0.0), "spins": 360.0},
        {"at": 1.0, **NOTHING, **KNIFE, "spins": 360.0},
    ]},
    # AND WHILE IT RUNS EVERY BLOW IS A DODGE. One: ducked under something, the cut from the right at the height of the knees.
    "PM_Own_Dagger_Ducks": {"seconds": 0.8, "strike": 0.27, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **KNIFE},
        {"at": 0.13, "pelvis": (4.0, -2.0, -44.0), "hips_turn": -20.0, "chest_turn": -50.0, "lean": 48.0, **ARMS, "hand_r": (-54.0, 4.0, 72.0),
         "hand_l": (4.0, 42.0, 106.0), "blade": (-0.8, 0.5, 0.0), "foot_l": (10.0, 10.0, 0.0), "foot_r": (-8.0, -10.0, 0.0)},
        {"at": 0.27, "through": True, "pelvis": (2.0, 10.0, -42.0), "hips_turn": 4.0, "chest_turn": 14.0, "lean": 42.0, **ARMS, "hand_r": (-6.0, 74.0, 66.0),
         "hand_l": (36.0, 14.0, 88.0), "blade": (0.0, 1.0, -0.1), "foot_l": (10.0, 10.0, 0.0), "foot_r": (-8.0, -10.0, 0.0)},
        {"at": 0.4, "pelvis": (2.0, 8.0, -34.0), "hips_turn": 18.0, "chest_turn": 50.0, "lean": 30.0, **ARMS, "hand_r": (38.0, 50.0, 86.0),
         "hand_l": (42.0, -14.0, 92.0), "blade": (0.8, 0.5, 0.1), "foot_l": (10.0, 10.0, 0.0), "foot_r": (-8.0, -10.0, 0.0)},
        {"at": 0.6, "foot_l": (5.0, 5.0, 5.0)},
        {"at": 0.8, **NOTHING, **KNIFE},
    ]},
    # Two: leaned far back from the blow, the weight on the foot behind, and the cut struck past it, from left to right.
    "PM_Own_Dagger_Leans": {"seconds": 0.8, "strike": 0.27, "keys": [
        {"at": 0.0, **NOTHING, **KNIFE},
        {"at": 0.07, "foot_r": (-4.0, -14.0, 6.0)},
        {"at": 0.13, "pelvis": (0.0, -14.0, -16.0), "hips_turn": 12.0, "chest_turn": 34.0, "lean": -34.0, **ARMS, "hand_r": (28.0, 26.0, 134.0),
         "hand_l": (44.0, -16.0, 112.0), "blade": (0.9, 0.3, 0.2), "foot_r": (-6.0, -30.0, 0.0)},
        {"at": 0.27, "through": True, "pelvis": (0.0, -10.0, -16.0), "hips_turn": -4.0, "chest_turn": -10.0, "lean": -20.0, **ARMS, "hand_r": (-10.0, 62.0, 136.0),
         "hand_l": (36.0, -4.0, 104.0), "blade": (0.0, 1.0, 0.0), "foot_r": (-6.0, -30.0, 0.0)},
        {"at": 0.4, "pelvis": (0.0, -8.0, -14.0), "hips_turn": -20.0, "chest_turn": -54.0, "lean": -8.0, **ARMS, "hand_r": (-60.0, 26.0, 130.0),
         "hand_l": (18.0, 34.0, 112.0), "blade": (-0.9, 0.4, 0.1), "foot_r": (-6.0, -30.0, 0.0)},
        {"at": 0.6, "foot_r": (-3.0, -14.0, 6.0)},
        {"at": 0.8, **NOTHING, **KNIFE},
    ]},
    # Three: a quick step to the left past it, and a stab from there.
    "PM_Own_Dagger_Sidesteps": {"seconds": 0.8, "strike": 0.3, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **KNIFE},
        {"at": 0.08, "foot_l": (14.0, 0.0, 8.0)},
        {"at": 0.16, "pelvis": (20.0, -6.0, -22.0), "hips_turn": -18.0, "chest_turn": -44.0, "lean": 10.0, **ARMS, "hand_r": (-14.0, -8.0, 108.0),
         "hand_l": (34.0, 38.0, 122.0), "blade": (0.1, 1.0, 0.0), "foot_l": (30.0, 0.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.3, "pelvis": (18.0, 14.0, -26.0), "hips_turn": 12.0, "chest_turn": 32.0, "lean": 22.0, **ARMS, "hand_r": (2.0, 84.0, 114.0),
         "hand_l": (56.0, 0.0, 100.0), "blade": (-0.1, 1.0, 0.0), "foot_l": (30.0, 0.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.42, "pelvis": (18.0, 12.0, -26.0), "hips_turn": 10.0, "chest_turn": 28.0, "lean": 20.0, "hand_r": (0.0, 78.0, 112.0), "foot_l": (30.0, 0.0, 0.0)},
        {"at": 0.62, "foot_l": (14.0, 0.0, 7.0)},
        {"at": 0.8, **NOTHING, **KNIFE},
    ]},
    # Vanishing Trap arrives: sliding in low, one leg far ahead, the body folded over it, the free hand on the floor, the dagger held out behind.
    "PM_Own_Dagger_Slides": {"seconds": 0.8, "strike": 0.1, "both_feet": True, "comes_from_another": True, "keys": [
        {"at": 0.0, **NOTHING, "pelvis": (0.0, -20.0, -48.0), "hips_turn": -14.0, "chest_turn": -34.0, "lean": 48.0, **ARMS, "hand_r": (-62.0, -14.0, 96.0),
         "hand_l": (34.0, 26.0, 30.0), "blade": (-0.6, -0.5, 0.2), "foot_l": (8.0, 34.0, 0.0), "foot_r": (-8.0, -26.0, 0.0)},
        {"at": 0.1, "pelvis": (0.0, -20.0, -60.0), "hips_turn": -16.0, "chest_turn": -38.0, "lean": 66.0, **ARMS, "hand_r": (-64.0, -18.0, 92.0),
         "hand_l": (34.0, 28.0, 9.0), "blade": (-0.6, -0.5, 0.2), "foot_l": (8.0, 36.0, 0.0), "foot_r": (-8.0, -26.0, 0.0)},
        {"at": 0.3, "pelvis": (0.0, -16.0, -60.0), "hips_turn": -16.0, "chest_turn": -38.0, "lean": 66.0, **ARMS, "hand_r": (-64.0, -16.0, 92.0),
         "hand_l": (34.0, 32.0, 9.0), "blade": (-0.6, -0.5, 0.2), "foot_l": (8.0, 36.0, 0.0), "foot_r": (-8.0, -26.0, 0.0)},
        {"at": 0.54, "pelvis": (0.0, 0.0, -22.0), "foot_l": (4.0, 18.0, 6.0), "foot_r": (-4.0, -10.0, 0.0)},
        {"at": 0.8, **NOTHING, **KNIFE},
    ]},
    # Proximity Mine: dropped out of the free hand, trodden in with the right boot, and the earth scraped over it with the left one.
    "PM_Own_Dagger_Treads": {"seconds": 1.2, "strike": 0.2, "lifts": 26.0, "keys": [
        {"at": 0.0, **NOTHING, **KNIFE},
        {"at": 0.2, "pelvis": (4.0, -4.0, -8.0), "chest_turn": -10.0, "lean": 20.0, **ARMS, "hand_r": (-42.0, 2.0, 104.0), "hand_l": (16.0, 40.0, 78.0),
         "blade": (-0.3, 1.0, 0.1), "foot_l": (0.0, 0.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.34, "pelvis": (7.0, -4.0, -6.0), "lean": 8.0, "hand_l": (36.0, 14.0, 106.0), "foot_r": (2.0, 22.0, 24.0)},
        {"at": 0.44, "pelvis": (2.0, 6.0, -16.0), "lean": 16.0, "foot_r": (2.0, 22.0, 0.0)},
        {"at": 0.58, "pelvis": (-6.0, 8.0, -12.0), "lean": 10.0, "foot_l": (0.0, 0.0, 0.0), "foot_r": (2.0, 22.0, 0.0)},
        {"at": 0.68, "foot_l": (10.0, 4.0, 10.0)},
        {"at": 0.78, "foot_l": (8.0, 40.0, 3.0)},
        {"at": 0.92, "pelvis": (-6.0, 8.0, -12.0), "chest_turn": 6.0, "lean": 12.0, **ARMS, "hand_r": (-42.0, 4.0, 104.0), "hand_l": (40.0, 6.0, 104.0),
         "blade": (-0.2, 1.0, 0.1), "foot_l": (2.0, 16.0, 1.0), "foot_r": (2.0, 22.0, 0.0)},
        {"at": 1.06, "foot_l": (0.0, 4.0, 1.0), "foot_r": (0.0, 8.0, 8.0)},
        {"at": 1.2, **NOTHING, **KNIFE},
    ]},
    # --------------------------------------------------------------------------------------------------------------------------- THE WHIP
    # Basic attack, the third: a crack back from the left, level, at the height of the shoulders. `Whip_Side` is the low one.
    "PM_Own_Whip_Level": {"seconds": 0.8, "strike": 0.3, "keys": [
        {"at": 0.0, **NOTHING, **WHIP},
        {"at": 0.15, "pelvis": (3.0, -5.0, -7.0), "hips_turn": 24.0, "chest_turn": 60.0, "lean": 4.0, **ARMS, "hand_r": (40.0, 24.0, 148.0),
         "hand_l": (42.0, -24.0, 108.0), "blade": (0.8, -0.4, 0.4), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.22, "foot_r": (-2.0, 12.0, 6.0)},
        {"at": 0.3, "through": True, "pelvis": (0.0, 10.0, -10.0), "hips_turn": 0.0, "chest_turn": 2.0, "lean": 8.0, **ARMS, "hand_r": (-14.0, 74.0, 146.0),
         "hand_l": (40.0, -8.0, 106.0), "blade": (0.0, 1.0, 0.0), "foot_r": (-4.0, 26.0, 0.0)},
        {"at": 0.4, "pelvis": (-2.0, 9.0, -9.0), "hips_turn": -18.0, "chest_turn": -44.0, "lean": 4.0, **ARMS, "hand_r": (-62.0, 38.0, 142.0),
         "hand_l": (30.0, 26.0, 112.0), "blade": (-0.7, 0.7, 0.1), "foot_r": (-4.0, 26.0, 0.0)},
        {"at": 0.58, "foot_r": (-2.0, 12.0, 6.0)},
        {"at": 0.8, **NOTHING, **WHIP},
    ]},
    # Entangle: the lash runs out through the open free hand, the body leans back against it, and one hard jerk with both hands ties it.
    "PM_Own_Whip_Wraps": {"seconds": 1.2, "strike": 0.3, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **WHIP},
        {"at": 0.15, "pelvis": (-2.0, -8.0, -8.0), "hips_turn": -20.0, "chest_turn": -48.0, "lean": -4.0, **ARMS, "hand_r": (-56.0, -14.0, 122.0),
         "hand_l": (2.0, 48.0, 124.0), "blade": (-0.5, -0.8, 0.2), "foot_l": (4.0, 0.0, 0.0)},
        {"at": 0.23, "foot_l": (5.0, 14.0, 7.0)},
        {"at": 0.3, "pelvis": (0.0, 14.0, -16.0), "hips_turn": 6.0, "chest_turn": 10.0, "lean": 18.0, **ARMS, "hand_r": (-12.0, 60.0, 122.0),
         "hand_l": (4.0, 80.0, 124.0), "blade": (0.1, 1.0, 0.0), "foot_l": (6.0, 28.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 0.42, "pelvis": (0.0, 12.0, -16.0), "hips_turn": 4.0, "chest_turn": 6.0, "lean": 14.0, **ARMS, "hand_r": (-14.0, 50.0, 120.0),
         "hand_l": (4.0, 74.0, 124.0), "blade": (0.1, 1.0, 0.0), "foot_l": (6.0, 28.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 0.56, "pelvis": (0.0, -18.0, -34.0), "hips_turn": -8.0, "chest_turn": -26.0, "lean": -22.0, **ARMS, "hand_r": (-36.0, 0.0, 104.0),
         "hand_l": (4.0, 34.0, 112.0), "blade": (0.2, 1.0, 0.1), "foot_l": (6.0, 28.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 0.8, "pelvis": (0.0, -19.0, -35.0), "hips_turn": -8.0, "chest_turn": -28.0, "lean": -23.0, **ARMS, "hand_r": (-37.0, -2.0, 103.0),
         "hand_l": (4.0, 32.0, 111.0), "blade": (0.2, 1.0, 0.1), "foot_l": (6.0, 28.0, 0.0), "foot_r": (-6.0, -8.0, 0.0)},
        {"at": 1.0, "foot_l": (3.0, 14.0, 7.0), "foot_r": (-3.0, -4.0, 0.0)},
        {"at": 1.2, **NOTHING, **WHIP},
    ]},
    # Flaying Lash: a step in and a crack backhand across the whole body; a moment held; then the elbow ripped down and back to the hip.
    "PM_Own_Whip_Flays": {"seconds": 1.3, "strike": 0.44, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **WHIP},
        {"at": 0.24, "pelvis": (5.0, -8.0, -12.0), "hips_turn": 34.0, "chest_turn": 78.0, "lean": 6.0, **ARMS, "hand_r": (36.0, 6.0, 160.0),
         "hand_l": (40.0, -34.0, 110.0), "blade": (0.6, -0.8, 0.3), "foot_l": (0.0, 0.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.35, "foot_r": (-2.0, 20.0, 8.0)},
        {"at": 0.44, "through": True, "pelvis": (0.0, 20.0, -22.0), "hips_turn": -6.0, "chest_turn": -14.0, "lean": 20.0, **ARMS, "hand_r": (-14.0, 86.0, 126.0),
         "hand_l": (42.0, 0.0, 100.0), "blade": (0.0, 1.0, 0.0), "foot_l": (0.0, 0.0, 0.0), "foot_r": (-4.0, 44.0, 0.0)},
        {"at": 0.54, "pelvis": (-2.0, 20.0, -23.0), "hips_turn": -16.0, "chest_turn": -36.0, "lean": 18.0, **ARMS, "hand_r": (-44.0, 74.0, 120.0),
         "hand_l": (34.0, 22.0, 104.0), "blade": (-0.2, 1.0, 0.1), "foot_r": (-4.0, 44.0, 0.0)},
        {"at": 0.64, "pelvis": (-2.0, 20.0, -23.0), "chest_turn": -36.0, "hand_r": (-44.0, 73.0, 121.0)},
        {"at": 0.76, "pelvis": (-4.0, -2.0, -34.0), "hips_turn": -30.0, "chest_turn": -66.0, "lean": 10.0, **ARMS, "hand_r": (-40.0, -18.0, 82.0),
         "hand_l": (12.0, 46.0, 118.0), "blade": (0.1, 0.9, 0.4), "foot_l": (0.0, 0.0, 0.0), "foot_r": (-4.0, 44.0, 0.0)},
        {"at": 0.96, "pelvis": (-4.0, -2.0, -34.0), "hips_turn": -30.0, "chest_turn": -67.0, "lean": 9.0, **ARMS, "hand_r": (-40.0, -20.0, 81.0),
         "hand_l": (12.0, 45.0, 118.0), "blade": (0.1, 0.9, 0.4), "foot_r": (-4.0, 44.0, 0.0)},
        {"at": 1.12, "foot_r": (-2.0, 20.0, 8.0)},
        {"at": 1.3, **NOTHING, **WHIP},
    ]},
    # Whirlwind of Steel begins: the lash dragged round from behind with both hands. FROM THE STRIKE ON ONE TURN TAKES HALF A SECOND, as in the one after it.
    "PM_Own_Whip_Storm_Begin": {"seconds": 1.0, "strike": 0.26, "both_feet": True, "goes_on": True, "keys": [
        {"at": 0.0, **NOTHING, **WHIP},
        {"at": 0.13, "pelvis": (-4.0, -4.0, -18.0), "hips_turn": -28.0, "chest_turn": -62.0, "lean": 8.0, **ARMS, "hand_r": (-48.0, -8.0, 108.0),
         "hand_l": (-24.0, 16.0, 108.0), "blade": (-0.6, -0.8, 0.0), "spins": 0.0},
        {"at": 0.26, **PULLED, "spins": 0.0},
        *storm(0.26, 1.0, 1.5),
        {"at": 1.0, **PULLED, "spins": 532.8},
    ]},
    # Each further turn.
    "PM_Own_Whip_Storm": {"seconds": 1.0, "strike": 0.1, "both_feet": True, "comes_from_another": True, "goes_on": True, "keys": [
        {"at": 0.0, **PULLED, "spins": 0.0},
        *storm(0.0, 1.0, 2.0),
        {"at": 1.0, **PULLED, "spins": 720.0},
    ]},
    # AND LEFT WHERE IT IS, with its enchantment: the handle rammed upright into the floor with both hands, and let go with a push.
    "PM_Own_Whip_Plants": {"seconds": 1.0, "strike": 0.3, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **WHIP},
        {"at": 0.16, "pelvis": (0.0, -2.0, -4.0), "lean": -8.0, **ARMS, "hand_r": (-6.0, 32.0, 176.0), "hand_l": (6.0, 32.0, 164.0), "blade": (0.0, 0.1, -1.0),
         "foot_l": (8.0, 6.0, 0.0), "foot_r": (-8.0, -4.0, 0.0)},
        {"at": 0.3, "pelvis": (0.0, 2.0, -46.0), "lean": 42.0, **ARMS, "hand_r": (-6.0, 52.0, 48.0), "hand_l": (6.0, 52.0, 38.0), "blade": (0.0, 0.1, -1.0),
         "foot_l": (8.0, 6.0, 0.0), "foot_r": (-8.0, -4.0, 0.0)},
        {"at": 0.44, "pelvis": (0.0, 2.0, -46.0), "lean": 42.0, "hand_r": (-6.0, 52.0, 47.0), "hand_l": (6.0, 52.0, 37.0)},
        {"at": 0.62, "pelvis": (0.0, -12.0, -20.0), "lean": 6.0, "hand_r": (-34.0, 34.0, 100.0), "hand_l": (34.0, 34.0, 100.0), "blade": (-0.1, 0.8, 0.5),
         "foot_l": (8.0, 6.0, 0.0), "foot_r": (-6.0, -4.0, 0.0)},
        {"at": 0.8, "foot_l": (4.0, 3.0, 6.0)},
        {"at": 1.0, **NOTHING, **WHIP},
    ]},
    # Whip Swing, 0.3 seconds: the lash cracked up and ahead, then hanging from it with both legs forward, and both boots down.
    "PM_Own_Whip_Swings": {"seconds": 0.3, "strike": None, "both_feet": True, "goes_on": True, "lands_with": "PM_Own_Whip_Lands", "lifts": 45.0, "keys": [
        {"at": 0.0, **NOTHING, **WHIP},
        {"at": 0.07, "pelvis": (0.0, 4.0, -10.0), "lean": 6.0, **ARMS, "hand_r": (-8.0, 60.0, 178.0), "hand_l": (12.0, 48.0, 168.0), "blade": (0.0, 0.9, 0.4),
         "foot_l": (4.0, 6.0, 0.0), "foot_r": (-4.0, 4.0, 0.0)},
        {"at": 0.14, **HANGS},
        {"at": 0.21, **HANGS},
        {"at": 0.3, **KICKED},
    ]},
    # And as it ends: the boots strike wide apart, the knees take it, and the lash comes free with a flick to the side.
    "PM_Own_Whip_Lands": {"seconds": 0.9, "strike": 0.1, "both_feet": True, "comes_from_another": True, "lifts": 45.0, "keys": [
        {"at": 0.0, **NOTHING, **HANGS},
        {"at": 0.1, **KICKED},
        {"at": 0.26, "pelvis": (0.0, 14.0, -52.0), "hips_turn": 0.0, "chest_turn": -14.0, "lean": 34.0, **ARMS, "hand_r": (-50.0, 34.0, 92.0),
         "hand_l": (44.0, 38.0, 84.0), "blade": (-0.6, 0.6, 0.3), "foot_l": (15.0, 36.0, 0.0), "foot_r": (-15.0, 30.0, 0.0)},
        {"at": 0.44, "pelvis": (0.0, 16.0, -46.0), "chest_turn": -30.0, "lean": 26.0, "hand_r": (-64.0, 22.0, 104.0), "blade": (-0.9, 0.3, 0.2),
         "foot_l": (15.0, 36.0, 0.0), "foot_r": (-15.0, 30.0, 0.0)},
        {"at": 0.6, "foot_l": (15.0, 36.0, 0.0), "foot_r": (-8.0, 14.0, 7.0)},
        {"at": 0.68, "foot_l": (15.0, 36.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.78, "pelvis": (0.0, 6.0, -14.0), "foot_l": (7.0, 17.0, 7.0)},
        {"at": 0.9, **NOTHING, **WHIP},
    ]},
    # Snare Line: the winch swung down off the left shoulder with the free hand, and the lash coiled round it with one circling arm.
    "PM_Own_Whip_Sets": {"seconds": 1.2, "strike": 0.3, "both_feet": True, "keys": [
        {"at": 0.0, **NOTHING, **WHIP},
        {"at": 0.15, "pelvis": (2.0, -2.0, -4.0), "chest_turn": 20.0, "lean": 0.0, **ARMS, "hand_r": (-34.0, 14.0, 110.0), "hand_l": (22.0, 4.0, 168.0),
         "blade": (-0.2, 0.8, 0.5), "foot_l": (6.0, 8.0, 0.0), "foot_r": (-6.0, -6.0, 0.0)},
        {"at": 0.3, "pelvis": (0.0, 6.0, -44.0), "chest_turn": -4.0, "lean": 42.0, **ARMS, "hand_r": (-38.0, 24.0, 82.0), "hand_l": (12.0, 56.0, 42.0),
         "blade": (-0.2, 0.8, 0.3), "foot_l": (8.0, 10.0, 0.0), "foot_r": (-8.0, -8.0, 0.0)},
        {"at": 0.42, "pelvis": (0.0, 6.0, -44.0), "lean": 42.0, "hand_r": (-26.0, 60.0, 58.0), "hand_l": (12.0, 56.0, 42.0), "blade": (0.6, 0.7, -0.3)},
        {"at": 0.52, "hand_r": (0.0, 74.0, 60.0), "blade": (0.9, 0.0, -0.3)},
        {"at": 0.62, "hand_r": (24.0, 56.0, 62.0), "blade": (0.2, -0.8, -0.3)},
        {"at": 0.72, "hand_r": (0.0, 40.0, 64.0), "blade": (-0.8, 0.0, -0.3)},
        {"at": 0.82, "pelvis": (0.0, 6.0, -42.0), "lean": 40.0, "hand_r": (-26.0, 58.0, 62.0), "hand_l": (14.0, 54.0, 44.0), "blade": (0.3, 0.9, -0.2),
         "foot_l": (8.0, 10.0, 0.0), "foot_r": (-8.0, -8.0, 0.0)},
        {"at": 1.02, "pelvis": (0.0, 0.0, -14.0), "lean": 10.0, "foot_l": (4.0, 5.0, 6.0), "foot_r": (-2.0, -2.0, 0.0)},
        {"at": 1.2, **NOTHING, **WHIP},
    ]},
}
