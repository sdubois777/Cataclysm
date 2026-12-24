"""Section 9 of `experiments.py`: the boss rules, and the wins the Last Stand decides.

The coordinating session asked on 2026-12-09 that the report show, per tier and
under both boss rules, how often a run is won by the Last Stand against by the
bosses. `RunResult.won_by_last_stand` is what tells the two apart, so these
tests run the engine and check the field against the dungeon that won, and run
the section itself small enough to be fast.
"""

from __future__ import annotations

from dataclasses import replace

import experiments
import pytest
from cataclysm_sim import policies
from cataclysm_sim.config import TuningConfig
from cataclysm_sim.engine import DungeonType, Simulation


class Recording(Simulation):
    """The engine, remembering the Cataclysm-type dungeon whose clear won the run."""

    def __init__(self, cfg, seed):
        super().__init__(cfg, seed=seed)
        self.winner = None

    def _finish_current(self) -> None:
        d = self.current
        was_won = self.won
        super()._finish_current()
        if self.won and not was_won and d is not None and d.dtype is DungeonType.CATACLYSM:
            self.winner = d


def runs(cfg, seeds):
    for seed in seeds:
        sim = Recording(cfg, seed)
        yield sim, sim.run(policies.triage)


def test_the_field_names_the_last_stand_exactly_when_it_won_the_run():
    """Under both rules, every win's field matches the dungeon that won it.

    THE SEEDS ARE SEARCHED AND NOT NAMED, since 2026-12-24: a rule that moves a
    draw moves the seeds, and the same commit can draw another campaign on
    another machine. The search stops when both kinds of win were seen.
    """
    for tier, boss_rule in ((3, "half"), (4, "per_cataclysm")):
        cfg = replace(TuningConfig(), tier=tier, boss_rule=boss_rule)
        won_by_boss, won_by_last_stand = [], []
        for seed, (sim, result) in enumerate(runs(cfg, range(300))):
            if not result.won:
                assert not result.won_by_last_stand
                continue
            assert sim.winner is not None
            assert result.won_by_last_stand == sim.winner.is_last_stand
            (won_by_last_stand if result.won_by_last_stand else won_by_boss).append(seed)
            # A CONTROL: both kinds of win, so the check compared a True and a False.
            if won_by_boss and won_by_last_stand:
                break
        else:
            pytest.fail(f"seeds 0 to 299 at tier {tier} under {boss_rule} do not show both kinds of win: by a boss "
                        f"{won_by_boss}, by the Last Stand {won_by_last_stand}")


def test_a_win_by_the_bosses_is_never_counted_as_the_last_stand():
    cfg = replace(TuningConfig(), tier=2)
    for sim, result in runs(cfg, range(10)):
        if result.won and not sim.winner.is_last_stand:
            assert not result.won_by_last_stand


def test_section_nine_prints_one_row_per_tier_and_rule(capsys):
    before = experiments.campaigns_run
    experiments.exp_boss_rules(TuningConfig(), tiers=(1, 2), trials=2)
    out = capsys.readouterr().out
    assert experiments.campaigns_run == before + 2 * len(experiments.BOSS_RULES) * 2
    for label, _ in experiments.BOSS_RULES:
        # Rows only: the section's heading names the first rule too.
        rows = [line for line in out.splitlines() if line[:4].strip() in ("1", "2")]
        assert sum(1 for line in rows if label in line) == 2, label
    assert "byLS%" in out and "byBoss%" in out


def test_main_runs_section_nine():
    import inspect
    assert "exp_boss_rules(base)" in inspect.getsource(experiments.main)
