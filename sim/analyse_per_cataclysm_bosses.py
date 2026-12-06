"""Per-Cataclysm bosses and how many quest dungeons each Cataclysm asks for -- the owner's ruling of 2026-12-06.

    python -u analyse_per_cataclysm_bosses.py
    CATACLYSM_PER_BOSS_TRIALS=20 CATACLYSM_PER_BOSS_SECOND_TRIALS=10 python -u analyse_per_cataclysm_bosses.py

WHAT IT MEASURES. The project owner ruled on 2026-12-06 that each Cataclysm's quest objectives open only that
Cataclysm's boss, that a Cataclysm stops when its boss dies (it sends no more dungeons, every standing dungeon it sent
is removed, and its modifiers leave the pool), and that the run is won when every active Cataclysm's boss is dead. They
chose "Measure first (Recommended)" for the quest counts. Three rules are compared, on the same seeds, at tiers 1 to 8:

    A  today's shipped model: the boss dungeon opens at half the active Cataclysms finished, rounded up, and is one
       sequence of arenas, one per active Cataclysm.
    B  per-Cataclysm bosses, each Cataclysm asking for its full count (`TuningConfig.QUEST_OBJECTIVES`).
    C  per-Cataclysm bosses, each count divided by the square root of the number of Cataclysms faced, rounded up.

THE BOSSES' DIFFICULTY IS HELD TO TODAY'S TOTAL, the coordinating session's judgement of 2026-12-06 and not the
owner's: every boss killed before the last is at the Boss rung with `earlier_arena_risk`, and the boss whose death wins
the run is at the Cataclysm Boss rung with `final_arena_risk`. That is today's sequence, fought one arena at a time, so
the comparison is about the quest counts.

WHAT THE MODEL DOES WHEN A CATACLYSM STOPS. It leaves `active_types`, so surges draw no more of its dungeons, its share
of the surge volume and its own quest-dungeon chance (`quest_chance_per_cataclysm_held`) leave with it, and the Death
lair rule stops when Death stops. Every standing dungeon it sent is removed, with no reward and no contribution, and
counted. The dungeon modifier pool is rebuilt from the Cataclysms still active.

JUDGEMENTS OF THE SESSION THAT WROTE THIS, which the ruling does not settle:
  - A boss dungeon is one arena: 1 floor, its walk `_walk_days(1, ...)`, so killing a boss early does not pay the
    100 to 150 floors of power today's single boss dungeon pays at the end of a run.
  - A defeated ordinary dungeon is a contribution to its sender's boss. One with no sender, or whose sender has
    stopped, is spread evenly over the bosses still alive, as today's arenas spread one with no arena.
  - The Last Stand is today's: one arena sequence at the Pillar, sized by the Cataclysms still active.
  - The policy is unchanged. `_endgame` takes the first boss dungeon on the board at any odds, as it takes today's;
    `chase_quests` and `triage` read the rule through `cataclysms_required` and `quest_objectives_for`, which the
    config below answers per Cataclysm.

IT CHANGES NOTHING IN `cataclysm_sim/`. Everything here is a subclass, and one wrapper around
`combat.arena_death_chance` that answers for a single arena with a stated rung and passes every other call through.
"""

from __future__ import annotations

import math
import os
import statistics
import sys
import time
from concurrent.futures import ProcessPoolExecutor
from dataclasses import dataclass, fields, replace

from cataclysm_sim import combat, policies
from cataclysm_sim.config import TREE_EXPLORER_AS_DESIGNED, DungeonType, SurgeMode, TuningConfig
from cataclysm_sim.engine import Simulation
from cataclysm_sim.modifiers import pool_for

TRIALS = int(os.environ.get("CATACLYSM_PER_BOSS_TRIALS", "1000"))
SECOND_TRIALS = int(os.environ.get("CATACLYSM_PER_BOSS_SECOND_TRIALS", "500"))
TIERS = tuple(int(t) for t in os.environ.get("CATACLYSM_PER_BOSS_TIERS", "1,2,3,4,5,6,7,8").split(","))
WORKERS = int(os.environ.get("CATACLYSM_PER_BOSS_WORKERS", str(max(1, (os.cpu_count() or 2) // 2))))
RULES = ("A", "B", "C")


# -- one arena with a stated rung ------------------------------------------------------------------------------------

class OneArena(list):
    """The contributions of one boss arena, carrying whether its boss is the one that ends the run."""

    def __init__(self, contributions: float, final: bool):
        super().__init__([contributions])
        self.final = final


_SHIPPED_ARENA_DEATH_CHANCE = combat.arena_death_chance


def _arena_death_chance(player_power, tier, contributions_by_arena, final_risk, earlier_risk, per_floor_risk,
                        reference_floors, growth, rate=0.25, cap=0.50):
    """One per-Cataclysm boss at its stated rung; every other call goes to the shipped function unchanged."""
    if isinstance(contributions_by_arena, OneArena):
        final = contributions_by_arena.final
        return combat.arena_risk(player_power, tier, "Cataclysm Boss" if final else "Boss",
                                 contributions_by_arena[0], final_risk if final else earlier_risk,
                                 per_floor_risk, reference_floors, growth, rate, cap)
    return _SHIPPED_ARENA_DEATH_CHANCE(player_power, tier, contributions_by_arena, final_risk, earlier_risk,
                                       per_floor_risk, reference_floors, growth, rate, cap)


combat.arena_death_chance = _arena_death_chance


# -- the rule's config -----------------------------------------------------------------------------------------------

@dataclass
class PerBossConfig(TuningConfig):
    """`TuningConfig` with each Cataclysm opening its own boss.

    `count_rule` is "full" (rule B) or "sqrt" (rule C). `living` is how many Cataclysms are still active, set by the
    simulation that owns this copy; every one of them must be finished, so it is what `cataclysms_required` answers.
    """

    count_rule: str = "full"
    living: int = 0

    def quest_objectives_for(self, cataclysm: str) -> int:
        full = super().quest_objectives_for(cataclysm)
        if self.count_rule == "sqrt":
            return math.ceil(full / math.sqrt(self.active_cataclysm_count()))
        return full

    def cataclysms_required(self) -> int:
        return self.living


def per_boss_config(base: TuningConfig, count_rule: str) -> PerBossConfig:
    values = {f.name: getattr(base, f.name) for f in fields(TuningConfig) if f.init}
    return PerBossConfig(**values, count_rule=count_rule)


# -- the simulations -------------------------------------------------------------------------------------------------

class Observed(Simulation):
    """The shipped simulation, recording how a lost run was lost. Rule A."""

    def __init__(self, cfg, seed):
        super().__init__(cfg, seed=seed)
        self.loss = ""
        self.won_by = ""

    def _finish_current(self) -> None:
        d = self.current
        super()._finish_current()
        if self.lost and not self.loss and d is not None and d.dtype is DungeonType.CATACLYSM:
            self.loss = "last stand" if d is self.last_stand else "boss arena"
        if self.won and not self.won_by and d is not None:
            self.won_by = "last stand" if d is self.last_stand else "bosses"


class PerBoss(Observed):
    """Rules B and C: each Cataclysm's objectives open its own boss, and its boss's death stops it."""

    def __init__(self, cfg: PerBossConfig, seed):
        cfg = replace(cfg)  # this simulation's own copy, since `living` changes
        super().__init__(cfg, seed)
        self.cfg.living = len(self.active_types)
        self.opened: set[str] = set()
        self.dead: set[str] = set()
        self.removed = 0
        self.violations = 0

    def _maybe_open_cataclysm(self) -> None:
        for t in self.cataclysms_complete():
            if t in self.opened or t in self.dead:
                continue
            d = self._make_dungeon(DungeonType.CATACLYSM, self.empire.cities[self.empire.pillar_id])
            d.city_id = None
            d.source = t
            d.floors = 1
            d.run_days = self._walk_days(1, d.subtype)
            self.opened.add(t)
            if self.cataclysm is None:
                self.cataclysm = d
                self.cataclysm_base_floors = d.floors

    def _deepen_cataclysm(self) -> None:
        """A boss arena's walk and depth do not grow; its contributions are counted where it is fought."""

    def _is_boss(self, d) -> bool:
        return d.dtype is DungeonType.CATACLYSM and d is not self.last_stand and d.contributions is None

    def death_chance(self, d) -> float:
        if self._is_boss(d):
            self._fighting = d
        try:
            return super().death_chance(d)
        finally:
            self._fighting = None

    def arena_contributions(self, d):
        if getattr(self, "_fighting", None) is d:
            living = list(self.active_types) or [d.source]
            own = sum(1.0 for sender, _ in self.contributions if sender == d.source)
            unplaced = sum(1.0 for sender, _ in self.contributions if not sender or sender not in living)
            return OneArena(own + unplaced / len(living), final=len(living) == 1)
        return super().arena_contributions(d)

    def _finish_current(self) -> None:
        d = self.current
        boss = d is not None and self._is_boss(d)
        super()._finish_current()
        if not (boss and self.won):
            return
        # THE BOSS IS DEAD, NOT THE RUN WON: its Cataclysm stops.
        self.won = False
        self.won_by = ""  # `Observed` labelled this boss's death a win; the run is not won yet
        t = d.source
        self.dead.add(t)
        self.active_types = [x for x in self.active_types if x != t]
        self.cfg.living = len(self.active_types)
        if not self.active_types:
            # THE LAST BOSS: the run is won, and nothing is left standing to remove.
            self.won = True
            return
        for x in list(self.dungeons.values()):
            if x.source == t:
                self.dungeons.pop(x.did, None)
                self.removed += 1
        self.modifier_pool = pool_for(self.active_types)

    def trigger_surge(self, from_city_fall: bool = False, from_empty_board: bool = False) -> None:
        """No surge once every Cataclysm has stopped: the run is won, and the day that won it is finishing."""
        if self.active_types:
            super().trigger_surge(from_city_fall=from_city_fall, from_empty_board=from_empty_board)

    def step(self, policy) -> None:
        super().step(policy)
        if self.won:
            # The day the last boss died ends the run, and its own dungeons are left standing on purpose: see
            # `_finish_current`. Only a run still going can break the rule.
            return
        self.violations += sum(1 for x in self.dungeons.values() if x.source in self.dead)


# -- the settings ----------------------------------------------------------------------------------------------------

def main_setting(tier: int) -> TuningConfig:
    """The boss-room ladder's setting in `analyse_boss_room.py`: a fully invested Explorer, static surges."""
    t = TuningConfig()
    return replace(t, tier=tier, surge_mode=SurgeMode.STATIC, resolve_floor_ratio=2.0,
                   surge_interval_days=float(t.surge_interval_days),
                   surge_dungeon_count=t.surge_dungeon_count,
                   surge_count_max=t.surge_count_max,
                   surge_opening_count=t.surge_opening_count,
                   dungeon_power_escalation_per_100_days=0.10,
                   craft_days=12, craft_power_gain_frac=0.04,
                   power_start_frac=0.0).with_tree(TREE_EXPLORER_AS_DESIGNED)


def second_setting(tier: int) -> TuningConfig:
    """Where the owner's "Keep today's win rate" was shown: no empire tree, simulation defaults."""
    return replace(TuningConfig(), tier=tier)


SETTINGS = {
    "main": (main_setting, "chase_quests", TRIALS),
    "second": (second_setting, "triage", SECOND_TRIALS),
}


def one(job):
    """One campaign: (setting, tier, rule, seed) -> its record."""
    setting, tier, rule, seed = job
    make, policy_name, _ = SETTINGS[setting]
    base = make(tier)
    if rule == "A":
        sim = Observed(base, seed)
    else:
        sim = PerBoss(per_boss_config(base, "full" if rule == "B" else "sqrt"), seed)
    r = sim.run(policies.ALL[policy_name])
    return {
        "setting": setting, "tier": tier, "rule": rule, "seed": seed,
        "won": bool(r.won), "lost": bool(r.lost), "days": r.survived_days,
        "loss": sim.loss if r.lost else ("" if r.won else "out of days"),
        "won_by": sim.won_by,
        "objectives": r.objectives,
        "removed": getattr(sim, "removed", 0), "violations": getattr(sim, "violations", 0),
        "bosses_killed": len(getattr(sim, "dead", ())),
    }


# -- the report ------------------------------------------------------------------------------------------------------

def pct(xs) -> str:
    return f"{100.0 * sum(xs) / len(xs):5.1f}%"


def days_text(records) -> str:
    days = sorted(r["days"] for r in records if r["won"])
    if not days:
        return "      none won"
    q = statistics.quantiles(days, n=4) if len(days) >= 2 else [days[0]] * 3
    return f"{statistics.median(days):5.0f} [{q[0]:.0f}-{q[2]:.0f}]"


def paired(a, b) -> str:
    """b minus a, won share, with its paired standard error, over seeds both ran."""
    diffs = [float(y["won"]) - float(x["won"]) for x, y in zip(a, b, strict=True)]
    mean = statistics.fmean(diffs)
    se = statistics.stdev(diffs) / math.sqrt(len(diffs)) if len(diffs) > 1 else float("nan")
    return f"{100 * mean:+5.1f} +/- {100 * se:3.1f}"


def report(records) -> None:
    by = {}
    for r in records:
        by.setdefault((r["setting"], r["tier"], r["rule"]), []).append(r)
    for key in by:
        by[key].sort(key=lambda r: r["seed"])
    for setting, (_, policy_name, trials) in SETTINGS.items():
        print(f"\n== {setting}: {policy_name}, {trials} campaigns a cell, the same seeds for A, B and C ==")
        print(" tier rule   won  (by LS)  days to win, median [p25-p75]  lost: arena / last stand / other / out of days"
              "   quests  removed  bosses")
        for tier in TIERS:
            for rule in RULES:
                rs = by.get((setting, tier, rule))
                if not rs:
                    continue
                n = len(rs)
                split = " / ".join(f"{sum(1 for r in rs if r['loss'] == k) / n:5.1%}"
                                   for k in ("boss arena", "last stand"))
                other = sum(1 for r in rs if r["lost"] and r["loss"] not in ("boss arena", "last stand")) / n
                out = sum(1 for r in rs if r["loss"] == "out of days") / n
                print(f" {tier:4} {rule:4} {pct([r['won'] for r in rs])} ({pct([r['won_by'] == 'last stand' for r in rs])})"
                      f"  {days_text(rs):>26}  "
                      f"{split} / {other:5.1%} / {out:5.1%}   {statistics.fmean(r['objectives'] for r in rs):6.1f}"
                      f"  {statistics.fmean(r['removed'] for r in rs):7.2f}  "
                      f"{statistics.fmean(r['bosses_killed'] for r in rs):6.2f}")
            a, b, c = (by.get((setting, tier, x)) for x in RULES)
            if a and b and c:
                print(f"      paired won-share differences, points: B-A {paired(a, b)}   C-A {paired(a, c)}"
                      f"   C-B {paired(b, c)}")


def check_predictions(records) -> bool:
    """The registered predictions. 1 and 5 are asserted; 2 to 4 are printed as held or not held."""
    by = {}
    for r in records:
        by.setdefault((r["setting"], r["tier"], r["rule"]), []).append(r)
    ok = True
    print("\n== registered predictions ==")
    # 1. At tier 1, B and C are the same rule, so the same seed gives the same campaign.
    for setting in SETTINGS:
        b, c = by.get((setting, 1, "B"), []), by.get((setting, 1, "C"), [])
        same = sorted((r["seed"], r["won"], r["days"], r["objectives"]) for r in b) == \
            sorted((r["seed"], r["won"], r["days"], r["objectives"]) for r in c)
        print(f"  1. {setting}: tier 1, B and C identical seed for seed: {'HELD' if same else 'NOT HELD'}")
        ok &= same
    # 5. No dungeon a stopped Cataclysm sent stands on any later day.
    v = sum(r["violations"] for r in records)
    print(f"  5. dungeons of a stopped Cataclysm standing on a later day, every campaign: {v}"
          f" -> {'HELD' if v == 0 else 'NOT HELD'}")
    ok &= v == 0

    def share(setting, tier, rule):
        rs = by.get((setting, tier, rule), [])
        return 100.0 * sum(r["won"] for r in rs) / len(rs) if rs else float("nan")

    def median_days(setting, tier, rule):
        d = [r["days"] for r in by.get((setting, tier, rule), []) if r["won"]]
        return statistics.median(d) if d else float("nan")

    for setting in SETTINGS:
        gap = abs(share(setting, 1, "B") - share(setting, 1, "A"))
        print(f"  2. {setting}: tier 1, |B - A| won = {gap:.1f} points, within 4: {'HELD' if gap <= 4 else 'NOT HELD'}")
        for tier in (t for t in TIERS if t >= 3):
            low = share(setting, tier, "B") < min(share(setting, tier, "A"), share(setting, tier, "C"))
            slow = median_days(setting, tier, "B") > max(median_days(setting, tier, "A"),
                                                         median_days(setting, tier, "C"))
            print(f"  3. {setting}: tier {tier}, B lowest won share: {'HELD' if low else 'NOT HELD'};"
                  f" B most days to win: {'HELD' if slow else 'NOT HELD'}")
        gap8 = abs(share(setting, 8, "C") - share(setting, 8, "A"))
        print(f"  4. {setting}: tier 8, |C - A| won = {gap8:.1f} points, within 5: {'HELD' if gap8 <= 5 else 'NOT HELD'}")
    return ok


def main() -> int:
    jobs = [(setting, tier, rule, seed)
            for setting, (_, _, trials) in SETTINGS.items()
            for tier in TIERS for rule in RULES for seed in range(trials)]
    print(f"{len(jobs)} campaigns, {WORKERS} workers, tiers {TIERS}", flush=True)
    start = time.time()
    records = []
    with ProcessPoolExecutor(max_workers=WORKERS) as pool:
        for i, rec in enumerate(pool.map(one, jobs, chunksize=8), 1):
            records.append(rec)
            if i % 1000 == 0 or i == len(jobs):
                print(f"  {i} done, {time.time() - start:.0f} s", flush=True)
    print(f"elapsed {time.time() - start:.0f} s", flush=True)
    report(records)
    ok = check_predictions(records)
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
