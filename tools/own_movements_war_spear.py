"""The clips of War's Spear, from key poses as in `tools/own_movements.py`, which says what each figure means.

`tools/generate_own_movements.py` makes them. `docs/Skill_Looks.md`, "War", says what each must show, and `tools/tests/test_own_movements.py` and
`tools/tests/test_war_spear_movements.py` ask for what each promises. THE POINT is 154 cm ahead of the right hand and THE BUTT 90 cm behind it. The two thrusts of
the basic attack and the run of the charge are those of the Demonic spear (`own_movements_demonic.py`).
"""
from __future__ import annotations

from own_movements import CARRIED, HELD, NOTHING
from own_movements_demonic import LEVELLED

#: The spear at rest, the left hand ahead on it, as the Demonic spear's clips have it.
REST = {**NOTHING, **CARRIED, "shaft_at": 46.0}
#: Phalanx Stance: the shaft clamped under the right arm, the point ahead at the height of a chest, the knees bent.
BEHIND = {**NOTHING, **HELD, "pelvis": (0.0, -2.0, -17.0), "hips_turn": -14.0, "chest_turn": -34.0, "lean": 13.0, "hand_r": (-30.0, 30.0, 103.0), "blade": (0.13, 1.0, 0.03),
          "shaft_at": 24.0, "foot_l": (4.0, 18.0, 0.0), "foot_r": (-6.0, -10.0, 0.0)}
#: Impaler: the point in the floor beside the right boot.
STABBED = {**NOTHING, **HELD, "pelvis": (-5.0, 2.0, -34.0), "hips_turn": -8.0, "chest_turn": -20.0, "lean": 30.0, "hand_r": (-36.0, 30.0, 131.0), "blade": (-0.05, 0.08, -1.0),
           "shaft_at": 34.0, "foot_l": (8.0, 16.0, 0.0), "foot_r": (-6.0, -6.0, 0.0)}
#: Iron Fortress: the butt in the floor, the point up, and the right shoulder against the shaft.
BRACED = {**NOTHING, **HELD, "pelvis": (0.0, 8.0, -28.0), "hips_turn": 10.0, "chest_turn": 30.0, "lean": 24.0, "hand_r": (-16.0, 50.0, 84.0), "blade": (0.0, -0.06, 1.0),
          "shaft_at": 40.0, "foot_l": (10.0, 24.0, 0.0), "foot_r": (-8.0, -14.0, 0.0)}
#: Cavalry Charge's end: the load on its back, the shaft down over the left knee.
OVER_THE_KNEE = {**NOTHING, **HELD, "pelvis": (0.0, 4.0, -38.0), "hips_turn": 2.0, "chest_turn": -4.0, "lean": 38.0, "hand_r": (-12.0, 20.0, 74.0), "blade": (0.1, 1.0, -0.36),
                 "shaft_at": 33.0, "foot_l": (4.0, 40.0, 0.0), "foot_r": (-6.0, -12.0, 0.0)}

CLIPS = {
    # Phalanx Stance: the point swings down before the body, and the arm closes over the shaft.
    "PM_Own_Spear_Brace": {"seconds": 0.5, "strike": None, "goes_on": True, "keys": [
        {"at": 0.0, **REST},
        {"at": 0.1, "foot_l": (2.0, 9.0, 6.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.2, "pelvis": (0.0, 2.0, -8.0), "hips_turn": -4.0, "chest_turn": -14.0, "lean": 4.0, **HELD, "hand_r": (-26.0, 40.0, 116.0), "blade": (0.1, 1.0, 0.3), "shaft_at": 4.0,
         "foot_l": (4.0, 18.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.29, "foot_r": (-3.0, -5.0, 6.0)},
        {"at": 0.38, **BEHIND, "pelvis": (0.0, -4.0, -20.0), "hand_r": (-30.0, 26.0, 101.0)},
        {"at": 0.5, **BEHIND},
    ]},
    # AND HELD, for as long as the stance lasts: it breathes, and the point does not leave the enemy.
    "PM_Own_Spear_Behind": {"seconds": 1.6, "strike": None, "comes_from_another": True, "goes_on": True, "keys": [
        {"at": 0.0, **BEHIND},
        {"at": 0.8, **BEHIND, "pelvis": (0.0, -2.0, -18.6), "lean": 14.5, "hand_r": (-30.0, 30.5, 101.6)},
        {"at": 1.6, **BEHIND},
    ]},
    # Impaler: stabbed down beside the boot, the shaft levered half round so that the earth breaks, and torn free.
    "PM_Own_Spear_Twist": {"seconds": 1.0, "strike": 0.28, "upright": True, "keys": [
        {"at": 0.0, **REST},
        {"at": 0.09, "foot_l": (4.0, 8.0, 6.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.17, "pelvis": (-2.0, -2.0, -3.0), "hips_turn": -10.0, "chest_turn": -26.0, "lean": -4.0, **HELD, "hand_r": (-34.0, 28.0, 176.0), "blade": (-0.02, 0.25, -1.0), "shaft_at": 34.0,
         "foot_l": (8.0, 16.0, 0.0)},
        {"at": 0.22, "foot_r": (-3.0, -3.0, 2.0)},
        {"at": 0.28, **STABBED},
        {"at": 0.38, **STABBED, "chest_turn": -32.0, "hand_r": (-48.0, 24.0, 129.0), "blade": (0.08, 0.16, -1.0)},
        {"at": 0.52, **STABBED, "pelvis": (-3.0, 4.0, -38.0), "chest_turn": 8.0, "lean": 36.0, "hand_r": (-20.0, 40.0, 128.0), "blade": (-0.2, 0.0, -1.0)},
        {"at": 0.58, **STABBED, "pelvis": (-3.0, 4.0, -38.0), "chest_turn": 8.0, "lean": 36.0, "hand_r": (-20.0, 40.0, 128.0), "blade": (-0.2, 0.0, -1.0)},
        {"at": 0.7, "pelvis": (0.0, -2.0, -8.0), "hips_turn": -8.0, "chest_turn": -14.0, "lean": -6.0, **HELD, "hand_r": (-26.0, 22.0, 160.0), "blade": (0.0, 0.55, -0.8), "shaft_at": 36.0,
         "foot_l": (8.0, 16.0, 0.0), "foot_r": (-6.0, -6.0, 0.0)},
        {"at": 0.85, "foot_l": (4.0, 8.0, 6.0), "foot_r": (-3.0, -3.0, 1.0)},
        {"at": 1.0, **REST},
    ]},
    # Iron Fortress: once round over the head, and down upright with the whole weight; the shoulder is against the shaft while the floor heaves.
    "PM_Own_Spear_Fortress": {"seconds": 1.5, "strike": 0.62, "upright": True, "keys": [
        {"at": 0.0, **REST},
        {"at": 0.14, "pelvis": (0.0, -2.0, -2.0), "hips_turn": -10.0, "chest_turn": -34.0, "lean": -6.0, "by_key_r": 1.0, "by_key_l": 1.0, "on_shaft": 0.0, "hand_r": (-20.0, 14.0, 186.0),
         "hand_l": (30.0, 26.0, 120.0), "blade": (-1.0, 0.25, 0.12)},
        {"at": 0.24, "hips_turn": -6.0, "chest_turn": -20.0, "hand_r": (-14.0, 6.0, 192.0), "blade": (-0.35, -1.0, 0.1)},
        {"at": 0.34, "hips_turn": 0.0, "chest_turn": 6.0, "lean": -8.0, "hand_r": (-6.0, 6.0, 194.0), "blade": (1.0, -0.35, 0.1), "foot_l": (4.0, 0.0, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.42, "foot_l": (8.0, 14.0, 8.0)},
        {"at": 0.46, "pelvis": (0.0, 0.0, 0.0), "chest_turn": 14.0, "lean": -8.0, "hand_r": (-8.0, 26.0, 188.0), "blade": (0.45, 0.55, 0.7), "hand_l": (18.0, 36.0, 170.0), "on_shaft": 0.0},
        {"at": 0.5, "foot_l": (10.0, 24.0, 0.0)},
        {"at": 0.53, "hand_r": (-12.0, 44.0, 166.0), "blade": (0.05, 0.05, 1.0), "on_shaft": 1.0, "shaft_at": 40.0, "by_key_l": 0.0, "by_key_r": 1.0},
        {"at": 0.56, "foot_r": (-4.0, -7.0, 4.0)},
        {"at": 0.62, **BRACED},
        {"at": 0.78, **BRACED, "pelvis": (0.0, 9.0, -31.0), "lean": 27.0},
        {"at": 1.16, **BRACED},
        {"at": 1.32, "foot_l": (5.0, 12.0, 7.0), "foot_r": (-4.0, -7.0, 1.0)},
        {"at": 1.5, **REST},
    ]},
    # Cavalry Charge, where the run ends (`_Run` before it): the load goes up with both arms as it is seen to, and comes down on its back over the knee
    # (`FCataclysmBodySlide::HeaveSeconds`). THE BODY STAYS FACING AHEAD, so the load is on the point all the way.
    "PM_Own_Spear_Heave": {"seconds": 1.0, "strike": 0.16, "comes_from_another": True, "lifts": 14.0, "keys": [
        {"at": 0.0, **NOTHING, **LEVELLED, "foot_l": (4.0, 40.0, 4.0), "foot_r": (-6.0, -12.0, 0.0)},
        {"at": 0.04, "foot_l": (4.0, 40.0, 0.0)},
        {"at": 0.08, "pelvis": (0.0, -2.0, -14.0), "hips_turn": -4.0, "chest_turn": -14.0, "lean": -8.0, **HELD, "hand_r": (-20.0, 24.0, 110.0), "blade": (0.12, 1.0, 0.72), "shaft_at": 24.0},
        {"at": 0.16, "through": True, **OVER_THE_KNEE},
        {"at": 0.4, **OVER_THE_KNEE, "pelvis": (0.0, 5.0, -40.0), "lean": 41.0},
        {"at": 0.58, "pelvis": (0.0, -6.0, -18.0), "hips_turn": -10.0, "chest_turn": -24.0, "lean": 4.0, **HELD, "hand_r": (-26.0, -8.0, 108.0), "blade": (0.15, 1.0, 0.0), "shaft_at": 46.0,
         "foot_l": (4.0, 40.0, 0.0), "foot_r": (-6.0, -12.0, 0.0)},
        {"at": 0.78, "foot_l": (2.0, 20.0, 9.0), "foot_r": (-3.0, -6.0, 1.0)},
        {"at": 1.0, **REST},
    ]},
    # Ballista: the frame slides off the shoulder, one blow of the butt drives its stake in, and one kick throws it open.
    "PM_Own_Spear_Stake": {"seconds": 1.2, "strike": 0.36, "upright": True, "lifts": 46.0, "keys": [
        {"at": 0.0, **REST},
        {"at": 0.12, "pelvis": (0.0, 2.0, -8.0), "hips_turn": 6.0, "chest_turn": 26.0, "lean": 20.0, "by_key_r": 1.0, "by_key_l": 1.0, "on_shaft": 0.0, "hand_r": (-34.0, 14.0, 128.0),
         "hand_l": (18.0, 52.0, 82.0), "blade": (-0.1, 0.2, 1.0), "shaft_at": 38.0},
        {"at": 0.25, "pelvis": (0.0, -2.0, 0.0), "hips_turn": 0.0, "chest_turn": -4.0, "lean": -8.0, "by_key_l": 0.0, "on_shaft": 1.0, "hand_r": (-10.0, 36.0, 152.0), "blade": (0.0, -0.12, 1.0),
         "shaft_at": 38.0, "foot_l": (4.0, 0.0, 0.0), "foot_r": (-4.0, -4.0, 3.0)},
        {"at": 0.31, "foot_r": (-8.0, -10.0, 0.0)},
        {"at": 0.36, "pelvis": (0.0, 2.0, -24.0), "chest_turn": 4.0, "lean": 28.0, **HELD, "hand_r": (-8.0, 46.0, 92.0), "blade": (0.0, -0.18, 1.0), "shaft_at": 38.0},
        {"at": 0.44, "pelvis": (2.0, -2.0, -20.0), "lean": 20.0, "hand_r": (-8.0, 44.0, 94.0), "foot_r": (-8.0, -10.0, 0.0)},
        {"at": 0.52, "pelvis": (4.0, -4.0, -8.0), "chest_turn": 0.0, "lean": -2.0, "hand_r": (-24.0, 26.0, 108.0), "blade": (0.0, 0.1, 1.0), "foot_r": (-4.0, 26.0, 34.0)},
        {"at": 0.58, "pelvis": (4.0, -2.0, -6.0), "lean": -10.0, "hand_r": (-26.0, 22.0, 112.0), "foot_r": (-2.0, 58.0, 38.0), "foot_l": (4.0, 0.0, 0.0)},
        {"at": 0.68, "pelvis": (4.0, -2.0, -6.0), "lean": -8.0, "foot_r": (-2.0, 54.0, 32.0), "hand_r": (-26.0, 22.0, 112.0), "blade": (0.0, 0.2, 1.0)},
        {"at": 0.88, "foot_r": (0.0, 0.0, 0.0), "pelvis": (0.0, 2.0, -6.0), "lean": 4.0},
        {"at": 1.0, "foot_l": (2.0, 0.0, 3.0)},
        {"at": 1.2, **REST},
    ]},
}
