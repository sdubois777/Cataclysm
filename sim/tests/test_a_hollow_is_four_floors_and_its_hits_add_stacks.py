"""The Hollow, the Void's Quest dungeon: four floors, and hits that add 1, 2 and then 3 void stacks.

The owner, 2026-12-23, "Your picks work", on the page that offered four floors
in place of 20 to 50 that shrank by one a day. No single hit
erases a city below 8 stacks: the owner, 2026-10-16, "So, maybe Hollow works, but
we shouldn't just flat out erase a city if they player can't get to it in time."

EVERY CASE HAS A CONTROL: an ordinary Void dungeon, or War's Quest dungeon.
"""
from __future__ import annotations

from dataclasses import replace

from cataclysm_sim import policies
from cataclysm_sim.config import TREE_NONE, CityTier, DungeonType, TuningConfig
from cataclysm_sim.engine import Simulation
from cataclysm_sim.modifiers import DEMONIC_GUIDE, HOLLOW_NEVER_DRAWS


def simulation(seed: int = 0, **over) -> Simulation:
    cfg = replace(TuningConfig(), **{"tier": 1, "surge_on_city_fall": False, **over}).with_tree(TREE_NONE)
    sim = Simulation(cfg, seed=seed)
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


def hollow(sim: Simulation, city, hits: int = 0):
    d = made_for(sim, "Void", DungeonType.QUEST, city)
    assert d.subtype == "Hollow"
    d.times_resolved = hits
    return d


def test_the_numbers_are_the_owners() -> None:
    cfg = TuningConfig()
    assert (cfg.hollow_floors, cfg.hollow_most_stacks_a_hit, cfg.hollow_hit_cannot_erase_below) == (4, 3, 8)


def test_it_has_four_floors_whatever_the_tree_adds_and_the_timer_of_four() -> None:
    """CONTROL: War's Quest dungeon with the same tree is deeper."""
    for seed in range(20):
        sim = simulation(seed)
        cfg = sim.cfg
        sim.cfg = replace(cfg, tree=replace(cfg.tree, floor_delta=15))
        a, b = outposts(sim)[:2]
        d = made_for(sim, "Void", DungeonType.QUEST, a)
        war = made_for(sim, "War", DungeonType.QUEST, b)
        assert (d.floors, d.tree_floors, d.run_days) == (4, 0, 4)
        base = cfg.resolve_base_days + 4 * cfg.resolve_floor_ratio
        assert base * (1 - cfg.resolve_jitter) <= d.resolve_in <= base * (1 + cfg.resolve_jitter)
        assert war.floors > 4


def test_making_one_takes_the_draws_any_quest_dungeon_takes() -> None:
    """So no later dungeon moves. The same seed with another length."""
    after = set()
    for floors in (4, 9):
        sim = simulation(3, hollow_floors=floors)
        made_for(sim, "Void", DungeonType.QUEST, outposts(sim)[0])
        after.add(sim.rng.random())
    assert len(after) == 1


def test_it_does_not_shrink_with_the_days() -> None:
    sim = simulation()
    d = hollow(sim, outposts(sim)[0])
    for _ in range(5):
        sim.step(policies.triage)
    assert d.floors == 4


def test_its_hits_add_one_then_two_then_three() -> None:
    sim = simulation()
    city = outposts(sim)[0]
    d = hollow(sim, city)
    got = []
    for hits in range(6):
        d.times_resolved = hits
        got.append(sim.hollow_hit_stacks(d, city))
    assert got == [1, 2, 3, 3, 3, 3]


def test_the_timer_itself_counts_the_hits() -> None:
    """Through `_resolve`, which counts the hit before it takes it. The city
    is emptied of stacks between, so the cap never shows. CONTROL: War's takes
    defence and adds none."""
    sim = simulation(quest_relocates=False)
    a, b = outposts(sim)[:2]
    d = hollow(sim, a)
    war = made_for(sim, "War", DungeonType.QUEST, b)
    before = a.defense, a.population, b.defense
    got = []
    for _ in range(4):
        a.void_stacks = 0
        sim._resolve(d)
        got.append(a.void_stacks)
    sim._resolve(war)
    assert got == [1, 2, 3, 3]
    assert (a.defense, a.population) == before[:2]
    assert b.void_stacks == 0 and b.defense < before[2]


def test_one_hit_does_not_erase_a_city_below_eight_stacks() -> None:
    """The third hit adds 3: from 7 stacks that would be 10, and it stops at
    9. CONTROL: from 8 it reaches 11, the city is erased and the Hollow moves."""
    sim = simulation()
    a = outposts(sim)[0]
    d = hollow(sim, a, hits=3)
    a.void_stacks = 7
    sim._quest_hit(d, a)
    assert a.void_stacks == 9 and not a.fallen

    sim = simulation()
    a = outposts(sim)[0]
    d = hollow(sim, a, hits=3)
    a.void_stacks = 8
    sim._quest_hit(d, a)
    assert a.void_stacks == 11 and a.fallen and a.erased
    assert d.city_id != a.cid, "a Quest dungeon moves on when its city falls"


def test_the_policies_see_the_hit_that_would_erase_the_city() -> None:
    """Two hits taken, the next adds 3. CONTROLS: from 7 it cannot erase the
    city, and a first hit from 8 only reaches 9."""
    sim = simulation()
    a = outposts(sim)[0]
    d = hollow(sim, a, hits=2)
    a.void_stacks = 8
    assert policies._quest_hit_fells(sim, d, a)
    a.void_stacks = 7
    assert not policies._quest_hit_fells(sim, d, a)
    a.void_stacks, d.times_resolved = 8, 0
    assert not policies._quest_hit_fells(sim, d, a)


def test_with_the_stacks_off_a_hollow_hits_as_any_quest_dungeon() -> None:
    sim = simulation(void_dungeons_add_stacks=False)
    a = outposts(sim)[0]
    d = hollow(sim, a)
    before = a.defense
    sim._quest_hit(d, a)
    assert a.defense < before and a.void_stacks == 0


def test_it_never_draws_a_row_that_keeps_the_player_from_a_seal() -> None:
    """Every row of the pool drawn at once. CONTROLS: the Void's ordinary
    dungeon draws the chasms' row, and above tier 1 the Guide is drawn."""
    from cataclysm_sim.modifiers import MODIFIERS

    pool = [row for name in ("Demonic", "Void", "Celestial", "War", "Death") for row in MODIFIERS[name]]
    for tier, guide in ((1, False), (2, True)):
        sim = simulation(tier=tier, modifiers_per_tier=len(pool))
        sim.modifier_pool = pool
        names = set(hollow(sim, outposts(sim)[0]).modifier_names)
        assert len(names) >= len(pool) - 5
        assert not names & set(HOLLOW_NEVER_DRAWS)
        assert (DEMONIC_GUIDE in names) is guide
        sim._roll_subtype = lambda *_: "Elite"  # a Horde draws none of these either
        ordinary = made_for(sim, "Void", DungeonType.BASIC, outposts(sim)[1])
        assert set(HOLLOW_NEVER_DRAWS) <= set(ordinary.modifier_names)
