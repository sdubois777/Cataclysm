"""The key poses of Death's Staff and Sword. As `own_movements_death.py`, which holds the Dagger, the Greataxe and the aura, and
`own_movements_death_2.py`, which holds the Greatsword and the Wand; the arithmetic and what each word means are in `own_movements.py`.

`docs/Skill_Looks.md`, section "Death", says for each skill what the body does; the first words over each clip are taken from there.
"""
from __future__ import annotations

from own_movements import CARRIED, HELD, NOTHING

ARMS = {"by_key_r": 1.0, "by_key_l": 1.0}
#: The staff is carried as every long weapon is. The left hand is on it above the right one.
AT_REST = {**NOTHING, **CARRIED, "shaft_at": 36.0}

#: Bone Choir: bent over the staff, which stands upright on the floor before the feet, both hands on it.
BOWED = {"pelvis": (0.0, -6.0, -20.0), "hips_turn": 0.0, "chest_turn": 2.0, "lean": 34.0, **HELD, "hand_r": (-4.0, 38.0, 92.0), "blade": (0.0, 0.04, 1.0),
         "shaft_at": 24.0}
#: And up again: the head back, the staff held high in one hand, the other hand open beside it, both arms spread.
SINGS = {"pelvis": (0.0, 2.0, -2.0), "hips_turn": 0.0, "chest_turn": 0.0, "lean": -18.0, **ARMS, "on_shaft": 0.0, "hand_r": (-46.0, 22.0, 176.0),
         "hand_l": (46.0, 22.0, 178.0), "blade": (-0.1, 0.05, 1.0)}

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
}
