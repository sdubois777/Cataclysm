"""The second round of models for War's Spear: each is as large and as pale as the order of 2026-12-30 asks, so that it is seen from the game's camera.

The first round's shield was knee high and its oak darkened to 0.55; in the films "no shield ever appears", and the stakes were "dark lines".
What a model looks like is judged in pictures. Here: its size, its triangles, and that its wood is the pale part of the picture all of War shares.
"""

from __future__ import annotations

import importlib.util
import os
import pathlib
import re
import sys

import numpy as np
import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
MODELS = ROOT / "tools" / "models"
sys.path.insert(0, str(MODELS))
if os.environ.get("CATACLYSM_WAR_PARTS"):
    sys.path.append(os.environ["CATACLYSM_WAR_PARTS"])
if importlib.util.find_spec("war_parts") is None:
    pytest.skip("war_parts.py, the building methods of War's machines, is not on this branch yet; CATACLYSM_WAR_PARTS can name its folder", allow_module_level=True)
import war_spear_round_2 as things  # noqa: E402

MADE = {name: make() for name, make in things.THINGS.items()}
STAKES = [name for name in MADE if name.startswith("Split")]


def reach(name, part=None):
    """The lowest and the highest corner of a model, or of one part of it, in centimetres."""
    piles = [pile for key, (pile, _) in MADE[name].items() if part in (None, key)]
    assert piles, f"{name} has no part {part}"
    low = np.min([pile.size()[0] for pile in piles], 0)
    high = np.max([pile.size()[1] for pile in piles], 0)
    return low, high


def pieces(pile):
    """The corners of every piece that is joined by its faces."""
    root = list(range(pile.count))

    def top(k):
        while root[k] != k:
            root[k] = root[root[k]]
            k = root[k]
        return k

    for face in pile.faces:
        for k in face[1:]:
            root[top(k)] = top(face[0])
    name = np.array([top(k) for k in range(pile.count)])
    return [np.flatnonzero(name == k) for k in np.unique(name)]


@pytest.mark.parametrize("name", [n for n in MADE if n != "PaleBolt"])
def test_nothing_floats(name):
    """Every piece reaches into the floor, or comes to within 1 cm of a piece that is held. Not the bolt, which flies."""
    all_of_it = things.Things(1)
    for pile, _ in MADE[name].values():
        all_of_it.add(*[np.vstack(pile.corners), pile.faces, pile.places])
    at, _, owner = all_of_it.samples(0.8)
    corners, whole = np.vstack(all_of_it.corners), pieces(all_of_it)
    of = np.zeros(all_of_it.count, int)
    for k, one in enumerate(whole):
        of[one] = k
    piece_of_point = of[[face[0] for face in all_of_it.faces]][owner]
    points = [at[piece_of_point == k] for k in range(len(whole))]
    held = {k for k, one in enumerate(whole) if corners[one, 2].min() < 0.5}
    grew = True
    while grew:
        grew = False
        for k in set(range(len(whole))) - held:
            if any(np.linalg.norm(points[k][:, None] - points[h][None], axis=2).min() < 1.0 for h in held):
                held.add(k)
                grew = True
    assert not set(range(len(whole))) - held


@pytest.mark.parametrize("name", MADE)
def test_it_keeps_to_its_triangles(name):
    assert sum(pile.triangles() for pile, _ in MADE[name].values()) <= things.MOST[name]


def test_nine_things_are_made_and_each_is_imported():
    """`tools/import_machines.py` brings in exactly these parts, and the game shows no part that is not made here or by the scripts before it."""
    assert sorted(MADE) == ["DentedPlate", "PaleBolt", "SplitBarbed1", "SplitBarbed2", "SplitBarbed3", "SplitStake1", "SplitStake2", "SplitStake3", "TallShield"]
    imported = (ROOT / "tools" / "import_machines.py").read_text(encoding="utf-8")
    for name, parts in MADE.items():
        said = re.search(rf'"{name}": "([a-z0-9_ ]+)"', imported)
        assert said, f"tools/import_machines.py does not bring in {name}"
        assert sorted(said.group(1).split()) == sorted(parts), f"{name} is made of {sorted(parts)} and imported as {said.group(1)}"


def test_a_shield_is_hip_high_and_as_wide_as_a_man():
    """The order: "80-100 cm high, 55 cm wide". The first round's was 48 cm high."""
    low, high = reach("TallShield", "shield")
    assert 80.0 <= high[2] <= 100.0, f"the planks reach {high[2]:.0f} cm"
    assert 53.0 <= high[1] - low[1] <= 62.0, f"the planks are {high[1] - low[1]:.0f} cm wide"
    # CONTROL: it is a board and no block.
    assert high[0] - low[0] < 12.0


def test_the_cloth_on_a_shield_hangs_on_its_planks_and_is_as_long_as_an_arm():
    low, high = reach("TallShield", "cloth")
    assert 35.0 <= high[2] - low[2] <= 75.0, f"the cloth hangs {high[2] - low[2]:.0f} cm"
    assert high[2] <= reach("TallShield", "shield")[1][2] + 1.0, "it hangs from the planks and not above them"


@pytest.mark.parametrize("name", STAKES)
def test_a_stake_is_as_tall_as_a_chest_and_thick_at_its_foot(name):
    """The order: "1.3 m high, 14 cm thick at the foot". The game's own numbers for how long each is are held to these models by an engine test."""
    low, high = reach(name)
    assert 125.0 <= high[2] <= 155.0, f"{name} stands {high[2]:.0f} cm out of the floor"
    assert low[2] <= -20.0, "and a hand's length of it is in the floor, so that one that slants shows no end"
    wide = max(high[0] - low[0], high[1] - low[1])
    assert 12.0 <= wide <= (40.0 if "Barbed" in name else 22.0), f"{name} is {wide:.0f} cm across"


def test_the_three_stakes_are_not_one_stake_three_times():
    longs = sorted(round(float(reach(name)[1][2])) for name in STAKES if "Barbed" not in name)
    assert len(set(longs)) == 3, f"their lengths are {longs}"


@pytest.mark.parametrize("which", [1, 2, 3])
def test_a_barbed_stake_is_the_same_stake_with_barbs(which):
    plain = sum(pile.triangles() for pile, _ in MADE[f"SplitStake{which}"].values())
    barbed = sum(pile.triangles() for pile, _ in MADE[f"SplitBarbed{which}"].values())
    assert barbed > plain
    assert abs((reach(f"SplitBarbed{which}")[1][2]) - (reach(f"SplitStake{which}")[1][2])) < 1.0, "the barbs do not make it longer"


def test_the_bolt_in_the_air_is_a_man_long_and_a_hand_thick():
    """The ballista's own bolt is 5 cm thick, "one dark line" from the camera. The game holds 171 cm for where its point is."""
    low, high = reach("PaleBolt")
    assert abs(low[0]) < 1.0 and 165.0 <= high[0] <= 180.0, f"it reaches from {low[0]:.0f} to {high[0]:.0f} cm along its flight"
    assert things.BOLT_THICK >= 8.0
    across = min(high[1] - low[1], high[2] - low[2])
    assert 9.0 <= across <= 30.0, f"it is {across:.0f} cm across with its head and feathers"


def test_the_plate_is_flat_and_wider_than_a_floor_stone():
    low, high = reach("DentedPlate")
    assert high[2] <= 14.0, f"it stands {high[2]:.0f} cm out of the floor"
    assert min(high[0] - low[0], high[1] - low[1]) >= 45.0, "it is smaller than a floor stone and would not be seen"


@pytest.mark.parametrize(("name", "part", "at_least"), [("TallShield", "shield", 0.6), ("PaleBolt", "bolt", 0.85), ("SplitStake1", "stake", 0.85),
                                                       ("SplitStake2", "stake", 0.85), ("SplitStake3", "stake", 0.85)])
def test_its_wood_is_pale(name, part, at_least):
    """What `Seen.pale` leaves. THE FIRST ROUND'S OAK WAS DARKENED TO 0.55 everywhere. A shield has its iron bands in the same part, which are dark,
    so half of all its corners are asked for and not every one."""
    pile = MADE[name][part][0]
    light = np.concatenate([np.asarray(colour)[:, 2] for colour in pile.colours])
    assert np.median(light) >= at_least, f"half of {name} is darker than {np.median(light):.2f}"
