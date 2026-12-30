"""What each killed Cursed Abomination making the next one stronger costs the player: campaigns won, Death alone and all four Cataclysms.

    python -u analyse_abomination_kills.py
    CATACLYSM_ABOMINATION_TRIALS=400 python -u analyse_abomination_kills.py

THE RULE, the owner's of 2026-12-24, is `TuningConfig.abomination_step_per_kill`. A row plays the same seeds with one step: 1.00
(the rule switched off), 1.10, 1.07 and 1.05, at tier 1 against Death alone and at tier 4 against Demonic, Death, War and the Void
together, once by a player who clears the most urgent dungeon first and once by one who goes for the Quest dungeons first. The
other rules are the model's own. It also prints how strong the Abominations are when their lairs are entered.

THE MODEL IS NO FIGHT. It reads a stronger boss as a larger chance to die on a dungeon's last floor, and nothing else.
"""
from __future__ import annotations

import os
from dataclasses import replace

from cataclysm_sim import engine, policies
from cataclysm_sim.config import TuningConfig

# RUN BY `sim/tests/test_analysis_scripts.py` THROUGH `runpy.run_path`, which names the module "<run_path>": then a small sample.
SAMPLE = __name__ == "<run_path>"
TRIALS = int(os.environ.get("CATACLYSM_ABOMINATION_TRIALS", "4" if SAMPLE else "4000"))
STEPS = (1.00, 1.10, 1.07, 1.05)
FACED = ((("Death",), 1), (("Demonic", "Death", "War", "Void"), 4))
PLAYS = ("triage", "chase_quests")
ROWS: dict[tuple, tuple[float, tuple[float, ...]]] = {}  # the share won and every Abomination's strength, by row


class Watched(engine.Simulation):
    """The simulation, noting how strong the Abomination of every lair is when the player comes out of it, or dies in it."""

    def __init__(self, cfg, seed, facing):
        super().__init__(cfg, seed=seed)
        self.met: list[float] = []
        assert tuple(self.active_types) == facing

    def _finish_current(self) -> None:
        if self.current is not None and self.is_lair(self.current):
            self.met.append(self.abomination_multiplier(self.current))
        super()._finish_current()


def main() -> None:
    drawn = engine.active_cataclysms_for
    print(f"{TRIALS} campaigns a row, the same seeds in every row; two standard errors of a share are at most "
          f"{100.0 / TRIALS ** 0.5:.1f} points")
    try:
        for facing, tier in FACED:
            engine.active_cataclysms_for = lambda *_, now=facing: now
            for play in PLAYS:
                print(f"\n{' and '.join(facing)}, tier {tier}, {play}", flush=True)
                before = None
                for step in STEPS:
                    cfg = replace(TuningConfig(), tier=tier, abomination_step_per_kill=step)
                    won, lost, met = 0, 0, []
                    for seed in range(TRIALS):
                        sim = Watched(cfg, seed, facing)
                        result = sim.run(policies.ALL[play])
                        won += result.won
                        lost += result.cities_lost
                        met += sim.met
                    share = 100.0 * won / TRIALS
                    before = share if before is None else before
                    met.sort()
                    ROWS[facing, play, step] = (share, tuple(met))
                    print(f"  step {step:.2f}: won {share:5.2f}% ({share - before:+.2f}), "
                          f"cities lost {lost / TRIALS:5.2f}, lairs fought {len(met) / TRIALS:4.2f}, their Abomination x"
                          f"{met[len(met) // 2] if met else 1.0:.2f} in the middle, x{met[len(met) * 9 // 10] if met else 1.0:.2f} "
                          "in the strongest tenth", flush=True)
    finally:
        engine.active_cataclysms_for = drawn


main()
