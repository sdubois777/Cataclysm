"""The third round of models for War's Spear: a cloth over a shield's upper edge, and the iron post with its worn edges pale.

What a model looks like is judged in pictures. Here: where the cloth lies on the planks it is made for, how much of it swings, and which parts of the
post are the pale steel of the picture all of War shares.
"""

from __future__ import annotations

import importlib.util
import os
import pathlib
import sys

import numpy as np
import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "models"))
if os.environ.get("CATACLYSM_WAR_PARTS"):
    sys.path.append(os.environ["CATACLYSM_WAR_PARTS"])
if importlib.util.find_spec("war_parts") is None:
    pytest.skip("war_parts.py, the building methods of War's machines, is not on this branch yet; CATACLYSM_WAR_PARTS can name its folder", allow_module_level=True)
import war_spear_round_2 as second  # noqa: E402
import war_spear_round_3 as things  # noqa: E402
from war_surfaces import STRIPS  # noqa: E402

IMPORT = (ROOT / "tools" / "import_machines.py").read_text(encoding="utf-8")
LOOKS = (ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmWarSpearLooks.cpp").read_text(encoding="utf-8")


def strip_of(pile, number):
    """Which strip of War's picture a face wears."""
    high = float(np.mean(pile.places[number][:, 1]))
    return next(name for name, (low, top) in STRIPS.items() if low <= high <= top)


def test_the_cloth_lies_over_the_upper_edge_of_the_planks_it_is_made_for():
    cloth, about = things.edge_cloth()["cloth"]
    corners = np.vstack(cloth.corners)
    planks, turns_at = second.tall_shield()["shield"]
    assert tuple(about) == tuple(turns_at), "it turns about the planks' axle, for it hangs on them with no place of its own"
    low, high = cloth.size()
    assert 29 <= high[1] - low[1] <= 32, "30 cm wide"
    planks = np.vstack(planks.corners)
    top = planks[(np.abs(planks[:, 0]) < 3.5) & (planks[:, 1] > low[1]) & (planks[:, 1] < high[1]), 2].max()
    assert top < high[2] <= top + 3, "it lies on the highest plank under it"
    before, behind = corners[corners[:, 0] > things.FRONT], corners[corners[:, 0] < things.BACK + 0.01]
    assert 22 <= high[2] - before[:, 2].min() <= 30, "an arm's width of it hangs down the front, where the light is"
    lowest_plank = min(planks[(np.abs(planks[:, 0]) < 3.5) & (np.abs(planks[:, 1] - y) < 3.5), 2].max() for y in np.arange(low[1], high[1] + 0.1, 2.0))
    assert lowest_plank - things.BEHIND - 0.5 <= behind[:, 2].min() < lowest_plank - 8, "and a hand of it behind, from each plank's own height"
    assert before[:, 2].min() > 63 + 2.6, "it ends over the upper band and hides no rivet"
    assert cloth.triangles() <= things.MOST["EdgeCloth"]


def test_only_what_hangs_down_the_front_of_the_cloth_swings_and_all_of_it_is_light():
    cloth = things.edge_cloth()["cloth"][0]
    corners, colours = np.vstack(cloth.corners), np.vstack(cloth.colours)
    order = np.concatenate([np.asarray(face) for face in cloth.faces])
    held = corners[order][colours[:, 0] == 0]
    assert colours[:, 0].max() > 0.4 and held[:, 0].min() < things.BACK + 0.01
    assert corners[order][colours[:, 0] > 0][:, 0].min() > things.FRONT, "what lies on the edge and behind it is held"
    assert colours[:, 2].min() >= 0.88, "the first round's strip was read as black"


def test_the_posts_bands_its_ring_its_tip_and_its_blade_are_pale_worn_steel_and_the_rest_stays_dark():
    """The coordinating session, 2026-12-30: "THE IRON POSTS are read as black bollards"."""
    made = things.spike_post()
    post, spike = made["post"][0], made["spike"][0]
    pale = [k for k, colour in enumerate(post.colours) if colour[:, 1].min() == 1.0 and colour[:, 2].min() >= 0.9]
    # THE RIVETS OF A BAND are rubbed with it, and stay iron.
    assert {"steel"} <= {strip_of(post, k) for k in pale} <= {"steel", "iron"}
    assert sum(strip_of(post, k) == "steel" for k in pale) > 0.5 * len(pale)
    heights = np.array([np.vstack(post.corners)[list(post.faces[k]), 2].mean() for k in pale])
    for z in (6, 64, 88, 96):
        assert np.any(np.abs(heights - z) < 4), f"nothing pale at {z} cm"
    assert not np.any(np.abs(heights - 34) < 2.5), "the rusted band stays rust"
    assert 0.1 < len(pale) / len(post.faces) < 0.45, "worn edges, and dark iron between"
    blade = [k for k in range(len(spike.faces)) if strip_of(spike, k) == "steel"]
    assert blade and all(spike.colours[k][:, 1].min() == 1.0 and spike.colours[k][:, 2].min() >= 0.9 for k in blade), "as pale as the bolt's tip"
    assert any(strip_of(spike, k) == "iron" for k in range(len(spike.faces))), "its shaft is dark"


def test_the_game_takes_in_what_this_round_makes_and_hangs_the_cloth_on_the_planks():
    assert '"EdgeCloth": "cloth"' in IMPORT and '"EdgeCloth_cloth")' in IMPORT, "and it wears the cloth's material, which swings"
    assert 'EdgeCloth = CATACLYSM_WAR("EdgeCloth_cloth")' in LOOKS
    assert "Add(EdgeCloth, Planks)->SetVisibility(Index == 1);" in LOOKS, "on the middle one of each machine's three, and where it was made"
