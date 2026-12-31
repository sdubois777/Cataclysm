"""A Cow Level's floors are never lowered, only added to.

The owner, 2026-12-27: "Cow levels aren't supposed to let you reduce the number
of floors". The game's `UCataclysmSurgeScheduler::MakeDungeon` holds it too.
"""

from __future__ import annotations

from dataclasses import replace

import pytest

from cataclysm_sim.config import CityTier, DungeonType, TuningConfig
from cataclysm_sim.engine import Simulation


def floors_of(subtype: str, delta: int) -> tuple[int, int]:
    """The floors of one dungeon under a tree that adds `delta`, and what it hits as."""
    cfg = TuningConfig()
    cfg = replace(cfg, tree=replace(cfg.tree, floor_delta=delta))
    sim = Simulation(cfg, seed=11)
    sim._roll_subtype = lambda *_: subtype
    city = next(c for c in sim.empire.cities.values() if c.tier is CityTier.OUTPOST)
    d = sim._make_dungeon(DungeonType.BASIC, city)
    return d.floors, d.floors - d.tree_floors


@pytest.mark.parametrize("delta", [-3, -500])
def test_the_tree_takes_no_floor_from_a_cow_level(delta: int) -> None:
    rolled, _ = floors_of("Cow Level", 0)
    assert floors_of("Cow Level", delta) == (rolled, rolled)
    # CONTROL: the same dungeon as an Elite loses them, down to half of what it
    # rolled (one floor until 2026-12-30), and hits as before.
    fewest = TuningConfig().fewest_floors(rolled)
    assert floors_of("Elite", delta) == (max(fewest, rolled + delta), rolled)
    assert floors_of("Elite", delta)[0] < rolled


def test_floors_added_still_deepen_it() -> None:
    rolled, _ = floors_of("Cow Level", 0)
    assert floors_of("Cow Level", 4) == (rolled + 4, rolled)
