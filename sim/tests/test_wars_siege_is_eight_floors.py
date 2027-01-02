"""The siege, War's Quest dungeon: eight floors, always.

The owner, 2026-12-22: "War just needs... a purpose. Like break the siege kinda
thing and without being a ton of floors." On 2026-12-23, "Yes, all six", to the
page with eight floors.

THE CONTROL: Famine's Quest dungeon, whose depth is rolled.
"""
from __future__ import annotations

from dataclasses import replace

from cataclysm_sim.config import TREE_NONE, CityTier, DungeonType, TuningConfig
from cataclysm_sim.engine import Simulation
from cataclysm_sim.modifiers import SIEGE_NEVER_DRAWS


def simulation(seed: int = 0, **over) -> Simulation:
    cfg = replace(TuningConfig(), **{"tier": 1, "surge_on_city_fall": False, **over}).with_tree(TREE_NONE)
    sim = Simulation(cfg, seed=seed)
    sim.active_types = ("War",)
    sim.dungeons.clear()
    sim.next_surge_day = float("inf")
    return sim


def outposts(sim: Simulation):
    return [c for c in sim.empire.exposed_cities() if c.tier is CityTier.OUTPOST]


def made_for(sim: Simulation, cataclysm: str, dtype: DungeonType, city):
    sim.making_for = cataclysm
    try:
        return sim._make_dungeon(dtype, city)
    finally:
        sim.making_for = ""


def test_it_has_eight_floors_with_their_walk_and_their_timer() -> None:
    others = set()
    for seed in range(20):
        sim = simulation(seed)
        cfg = sim.cfg
        a, b = outposts(sim)[:2]
        siege = made_for(sim, "War", DungeonType.QUEST, a)
        others.add(made_for(sim, "Famine", DungeonType.QUEST, b).floors)
        assert (siege.floors, siege.run_days) == (8, 8)
        assert siege.subtype == "Siege"
        base = cfg.resolve_base_days + 8 * cfg.resolve_floor_ratio
        assert base * (1 - cfg.resolve_jitter) <= siege.resolve_in <= base * (1 + cfg.resolve_jitter)
    assert len(others) > 1


def test_an_ordinary_dungeon_of_war_is_not_one() -> None:
    depths = {made_for(sim, "War", DungeonType.BASIC, outposts(sim)[0]).floors
              for sim in (simulation(seed) for seed in range(40))}
    assert len(depths) > 1


def test_making_one_takes_the_draws_any_quest_dungeon_takes() -> None:
    """So no later dungeon moves. The same seed with another length."""
    after = set()
    for floors in (8, 11):
        sim = simulation(3, siege_floors=floors)
        made_for(sim, "War", DungeonType.QUEST, outposts(sim)[0])
        after.add(sim.rng.random())
    assert len(after) == 1


def test_it_never_draws_a_row_that_cannot_work_there() -> None:
    """CONTROL: an ordinary dungeon from the same pool does draw them."""
    seen: dict[DungeonType, set[str]] = {DungeonType.QUEST: set(), DungeonType.BASIC: set()}
    for seed in range(60):
        for dtype, names in seen.items():
            sim = simulation(seed, tier=8)
            sim.modifier_pool = [(name, 1.0) for name in (*SIEGE_NEVER_DRAWS, *(f"row {n}" for n in range(12)))]
            names.update(made_for(sim, "War", dtype, outposts(sim)[0]).modifier_names)
    assert not seen[DungeonType.QUEST] & set(SIEGE_NEVER_DRAWS)
    assert set(SIEGE_NEVER_DRAWS) <= seen[DungeonType.BASIC]
