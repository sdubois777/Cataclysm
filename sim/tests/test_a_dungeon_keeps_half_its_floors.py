"""A dungeon's floors never go below half of what it started with, rounded up.

The owner, 2026-12-30, of a character with a full empire tree that walked tier 1
in 22 floors against 86 for a fresh one: "limiting how many floors you can
reduce dungeons to". It replaces the owner's sentence of 2026-12-17, "So you can
lower it down to 1 floor and it would still take 25 days to run": until
2026-12-30 the minimum was one floor.

The game holds the same rule in `UCataclysmSurgeScheduler::FewestFloorsFor`,
asked by `MakeDungeon` and `MakeFallenCityDungeon`;
`tools/tests/test_a_dungeon_keeps_half_its_floors_in_the_game.py` reads it there.
"""

from __future__ import annotations

from dataclasses import replace

import pytest

from cataclysm_sim.config import CityTier, DungeonType, TuningConfig
from cataclysm_sim.engine import Simulation


def made(delta: float, dtype: DungeonType = DungeonType.BASIC, tier: CityTier = CityTier.OUTPOST,
         seed: int = 11, share: float | None = None, fallen: int | None = None):
    """One dungeon made under a tree that adds `delta` floors, as an Elite."""
    cfg = TuningConfig()
    if share is not None:
        cfg = replace(cfg, fewest_floors_share=share)
    cfg = replace(cfg, tree=replace(cfg.tree, floor_delta=delta))
    sim = Simulation(cfg, seed=seed)
    sim._roll_subtype = lambda *_: "Elite"
    sim.making_floors = fallen
    city = next(c for c in sim.empire.cities.values() if c.tier is tier)
    return sim._make_dungeon(dtype, city)


@pytest.mark.parametrize(("depth", "fewest"), [(1, 1), (2, 1), (5, 3), (6, 3), (7, 4), (10, 5), (50, 25), (51, 26)])
def test_the_fewest_floors_are_half_rounded_up(depth: int, fewest: int) -> None:
    assert TuningConfig().fewest_floors(depth) == fewest


def test_the_share_is_a_half() -> None:
    assert TuningConfig().fewest_floors_share == 0.5


@pytest.mark.parametrize("seed", range(1, 13))
@pytest.mark.parametrize("tier", [CityTier.OUTPOST, CityTier.BULWARK, CityTier.SANCTUARY])
def test_a_tree_that_takes_every_floor_leaves_half_of_them(seed: int, tier: CityTier) -> None:
    rolled = made(0, tier=tier, seed=seed).floors
    cut = made(-500, tier=tier, seed=seed)
    assert cut.floors == -(-rolled // 2)
    # WHAT IT HITS AS IS STILL WHAT IT ROLLED: the hit is sized by the natural floors.
    assert cut.floors - cut.tree_floors == rolled


def test_an_outposts_dungeons_are_three_to_five_floors_at_the_shortest() -> None:
    lo, hi = TuningConfig().spec(DungeonType.BASIC, CityTier.OUTPOST).floors
    cfg = TuningConfig()
    assert (cfg.fewest_floors(lo), cfg.fewest_floors(hi)) == (3, 5)


def test_a_cut_that_stays_above_half_is_taken_whole() -> None:
    rolled = made(0, tier=CityTier.SANCTUARY).floors
    assert rolled >= 10
    assert made(-3, tier=CityTier.SANCTUARY).floors == rolled - 3


def test_floors_added_are_not_touched() -> None:
    rolled = made(0).floors
    assert made(+7).floors == rolled + 7


def test_a_fallen_city_dungeon_keeps_half_of_what_it_absorbed() -> None:
    whole = made(0, dtype=DungeonType.FALLEN_CITY, fallen=21)
    cut = made(-500, dtype=DungeonType.FALLEN_CITY, fallen=21)
    assert whole.floors == 21
    assert cut.floors == 11


def test_the_cataclysm_boss_dungeon_stays_as_it_was() -> None:
    """The brief of 2026-12-30: the boss dungeon is not held to the half."""
    assert made(-500, dtype=DungeonType.CATACLYSM, tier=CityTier.PILLAR).floors == 1


def test_until_2026_12_30_the_minimum_was_one_floor() -> None:
    """**THE CONTROL**: a share of nought is the model as it was."""
    assert made(-500, share=0.0).floors == 1
    assert made(-500).floors > 1
