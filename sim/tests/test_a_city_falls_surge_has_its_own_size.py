"""A city's fall brings a surge of 12 dungeons where the clock's brings 24. Issue #3018.

THREE TIMES THE FIGURES BELOW SINCE 2027-01-01, when dungeons became short (the owner: "we'd spawn more dungeons per
surge to counter that").

RULED 2026-12-03 by the coordinating session under the owner's delegation of numbers, after the owner's playtest
report of 2026-12-02, "the amount of dungeons standing seems to have gotten out of hand": every fall still brings a
surge (the owner's ruling of 2026-11-24, "surges from cities falling should happen regardless"), but it starts from
`city_fall_surge_count`, 4, in place of the scheduled `surge_dungeon_count`, 8. Growth, `surge_count_max` and the
lethality multiplier then apply to it as to any wave, so Heretic makes it 5: judgements of the same day, measured only
under STATIC surges at Standard. `docs/DECISIONS.md`, 2026-12-03, has the measurement.

THE WAVE IS READ FROM `surge_log`, which records each surge's count, and not from the dungeons on the map: a fall also
adds its Fallen City dungeon and may move Quest dungeons, so the map's total is not the wave.
"""

from __future__ import annotations

import dataclasses

from cataclysm_sim.config import SurgeMode, TuningConfig
from cataclysm_sim.engine import Simulation


def a_simulation(**overrides) -> Simulation:
    """A simulation past its opening wave, with the clock pushed out of the way so only a fall can fire a surge, and
    with no volume weighting, so a wave is exactly `surge_count` (the game has no `count_mult`, issue #53)."""
    cfg = dataclasses.replace(TuningConfig(), **{"cataclysm_volume_exponent": 0.0, **overrides})
    sim = Simulation(cfg, seed=1)
    sim.day = 1000
    sim.surge_index = 1
    sim.next_surge_day = 1e9
    sim.surge_log = [(sim.day - 30, cfg.surge_interval_days, 24)]
    return sim


def a_standing_city(sim: Simulation):
    return next(city for city in sim.empire.cities.values()
                if not city.fallen and city.cid != sim.empire.pillar_id)


def test_the_ruling_ships():
    assert TuningConfig().city_fall_surge_count == 12, "a city's fall brings a surge of 12. Issue #3018"


def test_a_falls_surge_is_twelve_where_the_clocks_is_twenty_four():
    sim = a_simulation()
    assert sim.surge_count() == 24, "CONTROL: the clock's surge after the opening one is 24"
    assert sim.surge_count(from_city_fall=True) == 12, "a city's fall brings a surge of 12, not 24. Issue #3018"


def test_a_fall_lands_a_wave_of_twelve():
    sim = a_simulation()
    sim._fall(a_standing_city(sim))
    assert len(sim.surge_log) == 2, "CONTROL: every fall still brings a surge (the owner, 2026-11-24)"
    assert sim.surge_log[-1][2] == 12, "the fall's surge brought a wave other than 12. Issue #3018"


def test_two_falls_on_one_day_land_two_waves_of_twelve():
    sim = a_simulation()
    first = a_standing_city(sim)
    sim._fall(first)
    sim._fall(a_standing_city(sim))
    assert [count for _, _, count in sim.surge_log[1:]] == [12, 12]


def test_the_lethality_multiplier_applies_to_a_falls_surge():
    # Heretic: "Surges spawn 25% more dungeons", unqualified. trunc(12 x 1.25) = 15, and the clock's trunc(24 x 1.25) = 30.
    sim = a_simulation(surge_dungeon_multiplier=1.25)
    assert (sim.surge_count(from_city_fall=True), sim.surge_count()) == (15, 30)


def test_growth_applies_to_a_falls_surge_as_to_any_wave():
    # Not shipped (the default is STATIC): under SWELLING a wave grows by `surge_count_growth` a surge, a fall's too.
    sim = a_simulation(surge_mode=SurgeMode.SWELLING)
    sim.surge_index = 4
    growth = TuningConfig().surge_count_growth * 4
    assert sim.surge_count(from_city_fall=True) == int(12 + growth)
    assert sim.surge_count() == int(24 + growth), "CONTROL: the clock's wave grows the same"
