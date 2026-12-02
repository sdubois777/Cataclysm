"""A city's fall brings a surge of 4 dungeons, not the scheduled 8. Issue #3018.

THE RULING, 2026-12-02, by the coordinating session under the owner's delegation
of numbers: "a fall's surge is 4, keeping the owner's 2026-11-24 rule that every
fall brings one". Until then a fall's surge was the scheduled size, 8.
`docs/Proposal_Playtest_2026-12-02.md`, section 1, has the measurement.

ONLY THE STARTING SIZE CHANGES. A swelling run's growth, `surge_count_max` and
the lethality multiplier apply to a fall's 4 as to any wave, as they apply to an
empty board's +4; that order is the implementing session's judgement.

EVERY CASE HAS A CONTROL: the clock's surge, or the empty board's, at the same
index keeps its own size, so a change that shrank every wave would fail here.

THE GAME'S HALF is `UCataclysmSurgeScheduler::DungeonsPerCityFallSurge`, held
equal to `city_fall_surge_count` by `tools/tests/test_surge_port.py`.
"""
from __future__ import annotations

import dataclasses

from cataclysm_sim.config import TREE_NONE, SurgeMode, TuningConfig
from cataclysm_sim.engine import Simulation


def simulation(**overrides) -> Simulation:
    cfg = dataclasses.replace(TuningConfig(), tier=1, **overrides).with_tree(TREE_NONE)
    return Simulation(cfg, seed=0)


def test_the_ruling_ships() -> None:
    cfg = TuningConfig()
    assert cfg.city_fall_surge_count == 4, (
        "a city's fall no longer brings a surge of 4. Ruled 2026-12-02, issue #3018")
    assert cfg.surge_dungeon_count == 8, "CONTROL: the scheduled surge is still 8"
    assert cfg.surge_on_city_fall is True, (
        "every fall still brings a surge: the owner's ruling of 2026-11-24, issue #2865")


def test_a_falls_wave_is_four_and_the_clocks_is_eight() -> None:
    sim = simulation()
    sim.surge_index = 1
    assert sim.surge_count(from_city_fall=True) == 4
    assert sim.surge_count() == 8, "CONTROL: the clock's surge keeps the scheduled size"
    assert sim.surge_count(from_empty_board=True) == 12, (
        "CONTROL: the empty board's surge keeps the scheduled size plus 4")


def test_a_fall_at_the_opening_index_is_still_four() -> None:
    """The opening size is the clock's first wave and not a fall's. No fall can
    come before the opening wave in a campaign, so this is the rule read
    directly: a fall's size replaces whichever starting size the index picks."""
    sim = simulation()
    assert sim.surge_index == 0
    assert sim.surge_count(from_city_fall=True) == 4
    assert sim.surge_count() == 12, "CONTROL: the opening wave keeps its 12"


def test_the_multiplier_and_the_growth_reach_a_falls_wave() -> None:
    heretic = simulation(surge_dungeon_multiplier=1.25)
    heretic.surge_index = 1
    assert heretic.surge_count(from_city_fall=True) == 5, "4 x 1.25, rounded down"
    assert heretic.surge_count() == 10, "CONTROL: 8 x 1.25"

    swelling = simulation(surge_mode=SurgeMode.SWELLING, surge_count_growth=1.0)
    swelling.surge_index = 3
    assert swelling.surge_count(from_city_fall=True) == 7, "4 + 3 steps of growth"
    assert swelling.surge_count() == 11, "CONTROL: 8 + 3 steps of growth"


def test_the_setting_is_what_the_fall_reads() -> None:
    sim = simulation(city_fall_surge_count=6)
    sim.surge_index = 2
    assert sim.surge_count(from_city_fall=True) == 6
    assert sim.surge_count() == 8, "CONTROL: the clock's surge does not read it"


def _fall_with_the_clock_out_of_the_way(**overrides) -> Simulation:
    """A simulation on day 1000 whose scheduled clock is pushed out, and one
    standing city felled by hand, so the only surge logged is the fall's.
    `cataclysm_volume_exponent` is 0 so a wave's logged count is its size."""
    sim = simulation(cataclysm_volume_exponent=0.0, **overrides)
    sim.day = 1000
    sim.next_surge_day = 1e9
    sim.surge_index = 1
    sim.surge_log = [(999, sim.cfg.surge_interval_days, 8)]
    city = next(c for c in sim.empire.cities.values()
                if not c.fallen and c.cid != sim.empire.pillar_id)
    sim._fall(city)
    return sim


def test_a_fall_in_the_day_loop_logs_a_wave_of_four() -> None:
    sim = _fall_with_the_clock_out_of_the_way()
    assert len(sim.surge_log) == 2, "the fall fired no surge"
    day, _gap, count = sim.surge_log[-1]
    assert day == 1000
    assert count == 4, f"a city's fall logged a wave of {count}, not 4. Issue #3018"


def test_control_the_earlier_rule_logs_a_wave_of_eight() -> None:
    sim = _fall_with_the_clock_out_of_the_way(city_fall_surge_count=8)
    assert sim.surge_log[-1][2] == 8
