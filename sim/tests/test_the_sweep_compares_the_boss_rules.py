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
    out = []
    for seed in seeds:
        sim = Recording(cfg, seed)
        out.append((sim, sim.run(policies.triage)))
    return out


def test_the_field_names_the_last_stand_exactly_when_it_won_the_run():
    """Under both rules, every win's field matches the dungeon that won it.

    THE SEEDS. Under pytest the model draws only Demonic and Death (the root
    `conftest.py`), and under that pin, searched 2026-12-09: the half rule at
    tier 3 wins seeds 0, 2, 3, 8, 9, 24 and 29 by its boss and 22 by the Last
    Stand; one boss per Cataclysm at tier 4 wins 0, 1 and 15 by the bosses and
    7 and 29 by the Last Stand.
    """
    for tier, boss_rule in ((3, "half"), (4, "per_cataclysm")):
        cfg = replace(TuningConfig(), tier=tier, boss_rule=boss_rule)
        seen_boss = seen_last_stand = False
        for sim, result in runs(cfg, range(30)):
            if not result.won:
                assert not result.won_by_last_stand
                continue
            assert sim.winner is not None
            assert result.won_by_last_stand == sim.winner.is_last_stand
            seen_boss |= not result.won_by_last_stand
            seen_last_stand |= result.won_by_last_stand
        # Controls: both kinds of win, so the check compared a True and a False.
        assert seen_boss, f"no {boss_rule} seed was won by the boss"
        assert seen_last_stand, f"no {boss_rule} seed was won by the Last Stand"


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
