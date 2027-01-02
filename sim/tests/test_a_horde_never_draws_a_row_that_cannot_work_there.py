"""A Horde dungeon draws no floor modifier that cannot work there, and a Cataclysm dungeon none.

A Horde's floors are waves in one arena without halls and stairs, and its last
wave must be killed to the last enemy. The owner, 2026-12-27: "Supply wagon
probably shouldn't spawn in horde dungeons", "Blood Bond can't spawn in horde
dungeons", "Demonic Guide shouldn't spawn in horde dungeons".
"""
from __future__ import annotations

from dataclasses import replace

from cataclysm_sim.config import TREE_NONE, CityTier, DungeonType, TuningConfig
from cataclysm_sim.engine import Simulation
from cataclysm_sim.modifiers import HORDE_NEVER_DRAWS, MODIFIERS, SIEGE_NEVER_DRAWS


def test_a_horde_draws_none_of_them_and_a_cataclysm_dungeon_nothing() -> None:
    """Every row of the pool drawn at once. CONTROL: War's Quest dungeon, which
    is no Horde, draws the others of them from the same pool: since 2027-01-01
    it is the siege, which leaves out some rows of its own."""
    pool = [row for name in ("Celestial", "Chaos", "Death", "Demonic", "Pestilence", "Void", "War")
            for row in MODIFIERS[name]]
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
    names = set(drawn["Death"].modifier_names)
    assert not names & set(HORDE_NEVER_DRAWS)
    assert len(names) >= len(pool) - len(HORDE_NEVER_DRAWS)
    assert "The Reaper" in names, "the owner, 2026-12-09: a Reaper in a Horde is allowed"
    assert not drawn["Cataclysm"].modifier_names, "the last boss's arenas hold no modifier"
    of_war = set(drawn["War"].modifier_names)
    assert len(set(HORDE_NEVER_DRAWS) - set(SIEGE_NEVER_DRAWS)) >= 5
    assert set(HORDE_NEVER_DRAWS) - set(SIEGE_NEVER_DRAWS) <= of_war
    assert not set(SIEGE_NEVER_DRAWS) & of_war
