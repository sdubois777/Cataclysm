"""The first wave of a run has its own size; every later wave is the ordinary one.

BOTH ARE 24 SINCE 2027-01-01, when dungeons became short (three times the eight of every later wave, and twice the
opening twelve); the two settings stay apart. AND NO WAVE BRINGS MORE THAN THIRTY, the same day's rule.

THE RULE, 2026-10-16. The owner asked for bigger waves ("I want surges to summon a
lot more dungeons. Or maybe the initial surge spawns more and then the first real
surge is 6 to 10?") and the coordinating session chose, under the owner's
delegation of numbers, an opening wave of 12 and then 8 every 90 days, with every
ordinary row's damage times 0.7.

EVERY CASE HAS A CONTROL: the second wave of the same run, and the same opening
with the setting moved.
"""
from __future__ import annotations

import dataclasses

from cataclysm_sim.config import TREE_NONE, CityTier, DungeonType, SurgeMode, TuningConfig
from cataclysm_sim.engine import Simulation


def simulation(**overrides) -> Simulation:
    cfg = dataclasses.replace(TuningConfig(), tier=1, **overrides).with_tree(TREE_NONE)
    return Simulation(cfg, seed=0)


def test_the_opening_wave_and_the_next_are_twenty_four() -> None:
    sim = simulation()
    assert sim.surge_index == 0
    assert sim.surge_count() == 24
    sim.surge_index = 1
    assert sim.surge_count() == 24, "CONTROL: the second wave is the ordinary one"


def test_the_opening_wave_follows_its_own_setting_and_no_other() -> None:
    sim = simulation(surge_opening_count=9, surge_dungeon_count=4)
    assert sim.surge_count() == 9
    sim.surge_index = 3
    assert sim.surge_count() == 4


def test_the_ceiling_and_the_lethality_multiplier_reach_the_opening_wave() -> None:
    capped = simulation(surge_opening_count=60)
    assert capped.surge_count() == capped.cfg.surge_count_max == 42

    heretic = simulation(surge_dungeon_multiplier=1.25)
    assert heretic.surge_count() == 30, "24 x 1.25"


def test_swelling_growth_counts_from_the_opening_wave() -> None:
    """Under SWELLING the growth is added per wave index; the opening wave has
    index 0 and so takes none, and the second wave is the ordinary size plus one
    step."""
    sim = simulation(surge_mode=SurgeMode.SWELLING, surge_count_growth=1.0, surge_opening_count=30)
    assert sim.surge_count() == 30
    sim.surge_index = 1
    assert sim.surge_count() == 25


def test_the_run_actually_opens_with_twenty_four() -> None:
    """The first wave the day loop fires asks for 24. The count it logs is
    then scaled by the active Cataclysms' volume, which is not this rule."""
    sim = simulation()
    asked = []
    original = sim.surge_count

    # WHATEVER THE DAY LOOP PASSES IS PASSED ON: since issue #2865 it says
    # whether an empty board fired the wave.
    def recording(*args, **kwargs):
        asked.append(original(*args, **kwargs))
        return asked[-1]

    sim.surge_count = recording
    sim.step(lambda s, ds: None)
    assert sim.surge_log, "no wave fired on the first day"
    assert asked[0] == 24, asked


def test_an_ordinary_hit_is_seven_tenths_of_what_it_was() -> None:
    """The four ordinary rows, against the figures of 2026-10-13: seven tenths of them since 2026-10-16, and seven
    tenths of that since 2027-01-01, when three times as many dungeons began to arrive."""
    cfg = TuningConfig()
    before = {CityTier.OUTPOST: (100.0, 250.0), CityTier.BULWARK: (270.0, 1000.0),
              CityTier.SANCTUARY: (640.0, 2400.0), CityTier.PILLAR: (1200.0, 4500.0)}
    for tier, (defence, people) in before.items():
        spec = cfg.spec(DungeonType.BASIC, tier)
        assert spec.defense_damage == round(defence * 0.49, 6), tier
        assert spec.population_damage == round(people * 0.49, 6), tier


def test_no_wave_brings_more_than_thirty() -> None:
    """THE RULE OF 2027-01-01: at most 30 new dungeons in one surge, after the lethality mode and the number of
    Cataclysms have made it larger. CONTROL: with the limit moved out of the way the same wave is larger."""
    waves = {}
    for most in (TuningConfig().surge_new_dungeons_most, 1000):
        sim = simulation(surge_dungeon_multiplier=1.25, surge_opening_count=42, surge_new_dungeons_most=most)
        sim.step(lambda s, ds: None)
        waves[most] = sim.surge_log[0][2]
    assert waves[30] == 30, waves
    assert waves[1000] > 30, waves
