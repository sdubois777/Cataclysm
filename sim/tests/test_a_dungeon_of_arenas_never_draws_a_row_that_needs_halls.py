"""A Horde dungeon and a Cataclysm dungeon carry no floor modifier that needs halls.

Their floors are arenas, where the five rows do nothing: a player
would be shown a rule that does not exist and be paid for it. The coordinating
session, 2026-12-24.
"""
from __future__ import annotations

from dataclasses import replace

from cataclysm_sim.config import TREE_NONE, CityTier, DungeonType, TuningConfig
from cataclysm_sim.engine import Simulation
from cataclysm_sim.modifiers import ARENA_NEVER_DRAWS, MODIFIERS


def test_neither_draws_one_of_the_five() -> None:
    """Every row of the pool drawn at once. CONTROL: War's Quest dungeon, which
    is no Horde, draws all five from the same pool."""
    pool = [row for name in ("Celestial", "Chaos", "Death", "War") for row in MODIFIERS[name]]
    cfg = replace(TuningConfig(), tier=1, surge_on_city_fall=False,
                  modifiers_per_tier=len(pool)).with_tree(TREE_NONE)
    sim = Simulation(cfg, seed=0)
    sim.active_types = ("Death", "War")
    sim.dungeons.clear()
    sim.modifier_pool = pool
    cities = [c for c in sim.empire.exposed_cities() if c.tier is CityTier.OUTPOST]
    drawn = {}
    for source, city in zip(("Death", "War"), cities, strict=False):
        sim.making_for = source
        drawn[source] = sim._make_dungeon(DungeonType.QUEST, city)
    # AND THE CATACLYSM'S OWN DUNGEON, of whatever sub-type.
    pillar = next(c for c in sim.empire.cities.values() if c.tier is CityTier.PILLAR)
    drawn["Cataclysm"] = sim._make_dungeon(DungeonType.CATACLYSM, pillar)
    sim.making_for = ""
    assert drawn["Death"].subtype == "Horde"
    assert drawn["War"].subtype != "Horde"
    for arenas in ("Death", "Cataclysm"):
        names = set(drawn[arenas].modifier_names)
        assert not names & set(ARENA_NEVER_DRAWS), arenas
        assert len(names) >= len(pool) - 5, arenas
    assert set(ARENA_NEVER_DRAWS) <= set(drawn["War"].modifier_names)
