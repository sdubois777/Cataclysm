"""Clearing the Void's dungeons takes void stacks off the city they stand on.

THE PROJECT OWNER'S DECISION, 2026-12-21: clearing an ordinary Void dungeon
removes 1 stack from its city, and clearing a Hollow removes 3. Verbatim: "I can
agree with the how to remove void stacks part, however once a city is lost to
the void, it's gone forever. It doesn't get the fallen city dungeon mechanic like
the rest do." And of a city that fell with fewer than ten: "They should be able
to be retaken, as they weren't consumed by the void. Otherwise you could have one
void stack when the city falls and lose it forever."

What a dungeon's timer adds is `test_a_void_dungeon_adds_stacks_and_ten_erase_a_city.py`
and `test_a_hollow_is_four_floors_and_its_hits_add_stacks.py`.

EVERY CASE HAS A CONTROL: another Cataclysm's dungeon, or the rule off.
"""
from __future__ import annotations

from dataclasses import replace

from cataclysm_sim.config import TREE_NONE, CityTier, DungeonType, TuningConfig
from cataclysm_sim.engine import Simulation


def simulation(**over) -> Simulation:
    """A run facing the Void alone, with an empty board, no wave of its own and
    no death roll."""
    cfg = replace(TuningConfig(), tier=1, surge_on_city_fall=False, per_floor_risk=0.0,
                  boss_risk_multiplier=0.0, **over).with_tree(TREE_NONE)
    sim = Simulation(cfg, seed=0)
    sim.active_types = ("Void",)
    sim.dungeons.clear()
    sim.next_surge_day = float("inf")
    return sim


def outposts(sim: Simulation):
    return [c for c in sim.empire.exposed_cities() if c.tier is CityTier.OUTPOST]


def made_for(sim: Simulation, cataclysm: str, dtype: DungeonType, city):
    sim.making_for = cataclysm
    try:
        d = sim._make_dungeon(dtype, city)
    finally:
        sim.making_for = ""
    d.source = cataclysm
    return d


def clear(sim: Simulation, d) -> None:
    """Clear `d` through `_finish_current`, the path a campaign takes."""
    sim.current = d
    sim._finish_current()


def test_the_numbers_are_the_owners() -> None:
    cfg = TuningConfig()
    assert (cfg.void_stacks_a_clear_removes, cfg.void_stacks_a_hollows_clear_removes) == (1, 3)


def test_an_ordinary_void_dungeon_takes_one_off_its_own_city() -> None:
    """CONTROLS: Death's dungeon takes none, and the other city keeps its four."""
    sim = simulation()
    city, other = outposts(sim)[:2]
    city.void_stacks = other.void_stacks = 4

    clear(sim, made_for(sim, "Death", DungeonType.BASIC, city))
    assert city.void_stacks == 4, "CONTROL: Death's dungeon takes none"

    clear(sim, made_for(sim, "Void", DungeonType.BASIC, city))
    assert (city.void_stacks, other.void_stacks) == (3, 4)
    assert sim.void_stacks_removed == 1


def test_a_hollow_takes_three_and_never_below_none() -> None:
    """CONTROL: War's Quest dungeon takes none."""
    sim = simulation()
    city = outposts(sim)[0]
    city.void_stacks = 5

    clear(sim, made_for(sim, "War", DungeonType.QUEST, city))
    assert city.void_stacks == 5, "CONTROL: War's Quest dungeon takes none"

    first = made_for(sim, "Void", DungeonType.QUEST, city)
    assert first.subtype == "Hollow"
    clear(sim, first)
    assert city.void_stacks == 2
    clear(sim, made_for(sim, "Void", DungeonType.QUEST, city))
    assert city.void_stacks == 0
    assert sim.void_stacks_removed == 5, "it counts what the city had to give"


def test_a_clear_at_nine_keeps_the_next_timer_from_erasing_the_city() -> None:
    """CONTROL: with the rule off, 0 and 0, the same clear and the same timer
    erase it."""
    results = []
    for removes in ({}, {"void_stacks_a_clear_removes": 0, "void_stacks_a_hollows_clear_removes": 0}):
        sim = simulation(**removes)
        city = outposts(sim)[0]
        city.void_stacks = 9
        walked = made_for(sim, "Void", DungeonType.BASIC, city)
        left = made_for(sim, "Void", DungeonType.BASIC, city)
        left.floors, left.tree_floors = 1, 0
        assert sim._void_stacks_for(left) == 1
        clear(sim, walked)
        sim._resolve(left)
        results.append((city.void_stacks, city.fallen, city.erased))
    assert results == [(9, False, False), (10, True, True)]


def test_a_timer_that_runs_out_takes_nothing_off() -> None:
    """Only a clear takes them off. The timer adds its own and no more happens."""
    sim = simulation()
    city = outposts(sim)[0]
    d = made_for(sim, "Void", DungeonType.BASIC, city)
    d.floors, d.tree_floors = 1, 0
    city.void_stacks = 4
    sim._resolve(d)
    assert city.void_stacks == 5
    assert sim.void_stacks_removed == 0


def test_a_fallen_city_keeps_its_count_and_comes_back_with_none() -> None:
    """The owner's ruling on a city felled with fewer than ten. A Hollow cleared
    on it takes none off; the Dungeon City's clear brings it back with none.
    CONTROL: an erased city leaves no Dungeon City and keeps its ten."""
    sim = simulation()
    fallen, erased = outposts(sim)[:2]
    fallen.void_stacks = 4
    sim._fall(fallen)
    erased.void_stacks = 9
    last = made_for(sim, "Void", DungeonType.BASIC, erased)
    last.floors, last.tree_floors = 1, 0
    sim._resolve(last)
    assert (fallen.fallen, fallen.erased) == (True, False)
    assert (erased.fallen, erased.erased) == (True, True)

    clear(sim, made_for(sim, "Void", DungeonType.QUEST, fallen))
    assert fallen.void_stacks == 4 and sim.void_stacks_removed == 0

    dungeon_cities = {d.city_id: d for d in sim.dungeons.values()
                      if d.dtype is DungeonType.FALLEN_CITY}
    assert set(dungeon_cities) == {fallen.cid}
    clear(sim, dungeon_cities[fallen.cid])
    assert (fallen.fallen, fallen.void_stacks) == (False, 0)
    assert erased.void_stacks == 10


def test_without_void_stacks_a_clear_takes_none_off() -> None:
    """`void_dungeons_add_stacks` off is a model with no stacks to take."""
    sim = simulation(void_dungeons_add_stacks=False)
    city = outposts(sim)[0]
    for dtype in (DungeonType.BASIC, DungeonType.QUEST):
        assert sim._void_stacks_a_clear_removes(made_for(sim, "Void", dtype, city)) == 0
