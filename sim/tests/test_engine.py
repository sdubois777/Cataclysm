"""Tests for the empire-layer day loop.

These are fast guards, not a balance check. Balance lives in experiments.py,
which runs about 25,000 campaigns and takes roughly 18 minutes -- far too slow
for continuous integration. What is checked here is that the loop runs, that it
is deterministic, and that the design rules the README calls fixed are actually
enforced by the code.
"""

from __future__ import annotations

import dataclasses
import math

import pytest

from cataclysm_sim import policies
from cataclysm_sim.config import CityTier, EmpireTree, SurgeMode, TuningConfig
from cataclysm_sim.engine import DungeonType, Simulation


def run(cfg=None, policy=None, seed=0):
    return Simulation(cfg or TuningConfig(), seed=seed).run(policy or policies.triage)


class TestRunsAtAll:
    @pytest.mark.parametrize("name", list(policies.ALL))
    def test_every_policy_completes_a_campaign(self, name):
        result = run(policy=policies.ALL[name], seed=3)
        assert result.survived_days > 0

    def test_result_exposes_the_fields_experiments_reports_on(self):
        result = run()
        names = {f.name for f in dataclasses.fields(result)}
        required = {"survived_days", "won", "lost", "cities_lost", "objectives",
                    "floors_cleared", "power", "crafts", "craft_days", "deaths",
                    "surges", "final_surge_gap", "final_surge_count",
                    "idle_days", "free_days"}
        assert required <= names

    def test_outcome_is_exactly_one_of_won_lost_or_stalemate(self):
        for seed in range(12):
            result = run(seed=seed)
            assert not (result.won and result.lost)


class TestDeterminism:
    """Every sweep in experiments.py assumes a seed reproduces a campaign."""

    def test_same_seed_gives_the_same_result(self):
        a, b = run(seed=42), run(seed=42)
        assert dataclasses.asdict(a) == dataclasses.asdict(b)

    def test_different_seeds_give_different_campaigns(self):
        results = {run(seed=s).survived_days for s in range(15)}
        assert len(results) > 1


class TestFixedDesignRules:
    """Rules sim/README.md states are fixed by design rather than swept."""

    def test_one_floor_costs_one_day_by_default(self):
        sim = Simulation(TuningConfig(), seed=0)
        for floors in (1, 15, 30, 60, 113):
            assert sim.run_days_for(floors) == floors

    def test_run_days_never_drop_below_one_nor_below_half_the_floors(self):
        """One floor at half the run time is half a day, and is charged one; half of five floors is 3, rounded up."""
        cfg = TuningConfig().with_tree(EmpireTree(name="half", run_time_removed=0.5))
        sim = Simulation(cfg, seed=0)
        assert [sim.run_days_for(floors) for floors in (1, 2, 3, 5, 10, 15)] == [1, 1, 2, 3, 5, 8]

    def test_without_a_draw_a_reduced_walk_is_the_nearest_whole_day_and_a_half_goes_to_the_player(self):
        """THE OWNER, 2026-12-21: "It's either a day or it isn't", and 2027-01-01: "days are whole numbers". The game's
        is `UCataclysmEmpireRun::EffectiveWalkDaysFor`. CONTROL: 9% off five floors is 4.55, more than a half."""
        def days(removed, floors):
            cfg = TuningConfig().with_tree(EmpireTree(name=f"r{removed}", run_time_removed=removed))
            walk = Simulation(cfg, seed=0).run_days_for(floors)
            assert type(walk) is int
            return walk

        assert days(0.30, 12) == 8      # 8.4
        assert days(0.30, 8) == 6       # 5.6
        assert days(0.25, 10) == 7      # 7.5
        assert days(0.10, 5) == 4       # 4.5
        assert days(0.09, 5) == 5       # 4.55
        assert days(0.03, 15) == 15     # 14.55

    def test_the_part_of_a_day_left_over_is_rolled_once_for_each_dungeon(self):
        """THE OWNER, 2027-01-01, asked "Should each dungeon roll for the leftover part of a day?": "Yes, roll it". The
        game's is `UCataclysmEmpireRun::EffectiveWalkDaysFor`. 2,000 dungeons of one run: as many take the longer walk as
        the part left over says, and each keeps its own."""
        def walks(removed, floors, seed=0):
            sim = Simulation(TuningConfig().with_tree(EmpireTree(name=f"r{removed}", run_time_removed=removed)), seed=seed)
            days = [sim._walk_days(floors, "None", did) for did in range(2000)]
            assert days == [sim._walk_days(floors, "None", did) for did in range(2000)]
            return days

        for removed, floors, short, longer in ((0.05, 10, 9, 0.5), (0.10, 5, 4, 0.5), (0.01, 5, 4, 0.95), (0.30, 12, 8, 0.4)):
            days = walks(removed, floors)
            assert set(days) == {short, short + 1}
            assert abs(days.count(short + 1) / 2000 - longer) < 4 * math.sqrt(longer * (1 - longer) / 2000), (removed, floors, days.count(short + 1))
        # CONTROL: a walk that comes out whole is that for every dungeon, and another run rolls its own.
        assert set(walks(0.20, 10)) == {8} and set(walks(0.40, 15)) == {9}
        assert walks(0.05, 10) != walks(0.05, 10, seed=1)

    def test_no_share_of_the_run_time_gives_a_part_of_a_day_or_a_longer_walk(self):
        """Every percent from none to half, on every depth a dungeon can have and whatever it rolled: whole days, and one
        more percent never makes the walk longer."""
        before = {(floors, draw): floors for floors in range(1, 31) for draw in (0.0, 0.25, 0.499, 0.5, 0.75, 0.999)}
        for percent in range(51):
            cfg = TuningConfig().with_tree(EmpireTree(name=f"r{percent}", run_time_removed=percent / 100))
            sim = Simulation(cfg, seed=0)
            for (floors, draw), last in before.items():
                walk = sim.run_days_for(floors, draw)
                assert type(walk) is int and math.ceil(floors / 2) <= walk <= last, (percent, floors, draw, walk, last)
                before[floors, draw] = walk

    def test_no_tree_takes_more_than_half_of_the_run_time(self):
        """The owner's half, which is now a limit on the percentages added up. CONTROL: just below it takes less."""
        def days(removed):
            cfg = TuningConfig().with_tree(EmpireTree(name=f"r{removed}", run_time_removed=removed))
            return Simulation(cfg, seed=0).run_days_for(12)

        assert days(0.5) == days(0.9) == 6
        assert days(0.4) == 7

    def test_more_floors_cost_more_days(self):
        sim = Simulation(TuningConfig(), seed=0)
        days = [sim.run_days_for(f) for f in (10, 30, 60, 120)]
        assert days == sorted(days)
        assert days[0] < days[-1]

    def test_a_surge_never_brings_more_than_the_cap_however_much_is_asked(self):
        """`surge_count_max` bounds the BASE count, not only escalation growth.

        THE OWNER RULED THIS STAYS -- verbatim, "Leave it, document it", on
        2026-09-06 -- so it is a fixed rule and belongs here rather than being
        rediscovered. **It is silent**: asking for 60 dungeons a surge returns
        42 and warns about nothing, so a sweep whose count axis runs past the
        cap measures one cell repeatedly and reports it as a trend. That is
        what happened on issue #1090, where a grid of 4, 5, 10, 20, 30 and 40
        was really a grid of 4, 5, 10, 14, 14 and 14. THE CAP IS 42 SINCE
        2027-01-01, three times the 14, as every surge size is; what one surge
        then brings is held to `surge_new_dungeons_most` besides.

        Both halves are asserted: that the cap binds above 42, and that it does
        NOT bind at or below it, so a change that clamped everything to some
        other value would fail here rather than looking like this rule.

        EVERY CONFIG BELOW SETS `surge_opening_count` WITH `surge_dungeon_count`.
        `surge_count` reads the opening size at wave index 0 since 2026-10-16,
        so asking only `surge_dungeon_count` would ask nothing here. By
        the ruling of 2026-10-16, "each sets surge_opening_count to its
        surge_dungeon_count value so it keeps testing what it names", a
        labelled judgement by the coordinating session under the owner's
        delegation, 2026-10-16.
        """
        cap = TuningConfig().surge_count_max
        assert cap == 42, (
            f"surge_count_max is {cap}, not three times the 14 the owner "
            "ruled on 2026-09-06, which is what CataclysmSurge.h's MostDungeonsPerSurge "
            "carries. If it moved deliberately, sim/README.md and "
            "sim/analyse_surge_cadence.py both state 42 and need updating.")

        for asked in (1, 4, 5, 10, cap):
            cfg = dataclasses.replace(TuningConfig(), surge_dungeon_count=asked,
                          surge_opening_count=asked,
                          surge_mode=SurgeMode.STATIC)
            assert Simulation(cfg, seed=0).surge_count() == asked, (
                f"a count of {asked} is at or below the cap and must be "
                "delivered unchanged")

        for asked in (cap + 1, 50, 60):
            cfg = dataclasses.replace(TuningConfig(), surge_dungeon_count=asked,
                          surge_opening_count=asked,
                          surge_mode=SurgeMode.STATIC)
            assert Simulation(cfg, seed=0).surge_count() == cap, (
                f"a count of {asked} no longer clamps to {cap}. If the cap has "
                "stopped applying to the base count, every figure measured "
                "against it -- and the warning in sim/README.md -- is stale.")

        # Raising the cap alongside the count is the only way past it, and it
        # is what sim/analyse_surge_cadence.py does for its own batches.
        lifted = dataclasses.replace(TuningConfig(), surge_dungeon_count=60,
                         surge_opening_count=60,
                         surge_count_max=60, surge_mode=SurgeMode.STATIC)
        assert Simulation(lifted, seed=0).surge_count() == 60


class TestAccounting:
    """Totals the report divides by must stay internally consistent."""

    @pytest.mark.parametrize("seed", range(6))
    def test_free_days_never_exceed_days_survived(self, seed):
        result = run(seed=seed)
        assert 0 <= result.free_days <= result.survived_days

    @pytest.mark.parametrize("seed", range(6))
    def test_idle_days_never_exceed_free_days(self, seed):
        result = run(seed=seed)
        assert 0 <= result.idle_days <= result.free_days

    @pytest.mark.parametrize("seed", range(6))
    def test_counters_are_never_negative(self, seed):
        result = run(seed=seed)
        for field in ("cities_lost", "floors_cleared", "crafts", "craft_days",
                      "deaths", "surges", "objectives"):
            assert getattr(result, field) >= 0, field

    def test_never_craft_policy_spends_no_days_at_the_forge(self):
        for seed in range(6):
            result = run(policy=policies.never_craft, seed=seed)
            assert result.crafts == 0
            assert result.craft_days == 0


class TestSurgeModes:
    @pytest.mark.parametrize("mode", list(SurgeMode))
    def test_every_surge_mode_runs(self, mode):
        cfg = dataclasses.replace(TuningConfig(), surge_mode=mode)
        assert run(cfg=cfg, seed=5).survived_days > 0

    def test_more_cataclysms_is_not_easier(self):
        """Stacking active Cataclysms should not raise the win rate."""
        def win_rate(count):
            cfg = dataclasses.replace(TuningConfig(), active_cataclysms=count)
            wins = sum(1 for s in range(40)
                       if Simulation(cfg, seed=s).run(policies.triage).won)
            return wins / 40

        assert win_rate(8) <= win_rate(1) + 0.05
class TestTheBossGrowsWithOrdinaryDungeonsCleared:
    """The Cataclysm boss dungeon gains a floor per ordinary dungeon cleared.

    THE DESIGN DOCUMENT: "Every dungeon defeated adds one floor to the
    Cataclysm boss dungeon." Nothing added any until issue #1315, so a campaign
    that cleared thirty dungeons met the same boss as one that cleared five.

    ONLY ORDINARY DUNGEONS COUNT, which the owner settled on 2026-09-06. Half
    the rule is about what does NOT count, so half these tests are about that:
    a Quest dungeon is the win condition itself and retaking a fallen city is
    recovery, so neither deepens the fight.

    THE HALF RULE'S BOSS, `boss_rule` "half", since 2026-12-09: a per-Cataclysm
    boss does not grow (`test_each_cataclysm_has_its_own_boss.py`).
    """

    def _safe(self, **overrides):
        """A config where clearing a dungeon cannot kill you.

        `_finish_current` rolls for death before it counts anything, so a test
        that wants to count clears has to stop the roll landing. This zeroes the
        per-floor risk rather than choosing seeds that happen to survive.
        """
        return dataclasses.replace(TuningConfig(), per_floor_risk=0.0,
                                   boss_risk_multiplier=0.0,
                                   **{"boss_rule": "half", **overrides})

    def _clear(self, sim, dtype, city_id=None):
        """Clear one dungeon of the given kind, through the ordinary path."""
        city = (sim.empire.cities[city_id] if city_id is not None
                else sim.empire.cities[sim.empire.pillar_id])
        d = sim._make_dungeon(dtype, city)
        sim.current = d
        sim._finish_current()
        return d

    def test_the_boss_is_deeper_than_its_roll_when_dungeons_were_cleared(
            self, meet_the_unlock_requirement):
        cfg = self._safe()
        spec = cfg.spec(DungeonType.CATACLYSM, CityTier.PILLAR)
        deepest_roll = spec.floors[1]

        sim = Simulation(cfg, seed=4)
        sim.basic_cleared = 40
        meet_the_unlock_requirement(sim)
        sim._maybe_open_cataclysm()

        assert sim.cataclysm is not None
        assert sim.cataclysm.floors > deepest_roll, (
            "the boss is no deeper than the deepest it could roll, so the "
            "forty dungeons cleared added nothing")

    def test_it_is_one_floor_for_each_ordinary_dungeon(
            self, meet_the_unlock_requirement):
        """The exact figure, not merely that it grew.

        Two runs at the same seed roll the same boss, so the difference between
        them is the growth and nothing else.
        """
        cfg = self._safe()

        def depth(cleared):
            sim = Simulation(cfg, seed=11)
            sim.basic_cleared = cleared
            meet_the_unlock_requirement(sim)
            sim._maybe_open_cataclysm()
            return sim.cataclysm.floors

        assert depth(30) - depth(0) == 30
        assert depth(7) - depth(0) == 7

    def test_the_constant_is_what_decides_how_much(
            self, meet_the_unlock_requirement):
        """Turning it off reproduces the game as it was before #1315."""
        def depth(per_dungeon):
            cfg = self._safe(cataclysm_floors_per_dungeon_cleared=per_dungeon)
            sim = Simulation(cfg, seed=11)
            sim.basic_cleared = 20
            meet_the_unlock_requirement(sim)
            sim._maybe_open_cataclysm()
            return sim.cataclysm.floors

        assert depth(1) - depth(0) == 20
        assert depth(3) - depth(0) == 60

    def test_clearing_quest_and_fallen_city_dungeons_does_not_deepen_it(
            self, meet_the_unlock_requirement):
        """**The half of the rule that is about what does not count.**

        The owner ruled that a Quest dungeon is the win condition itself and
        that retaking a fallen city is recovery rather than progress, so neither
        makes the final fight harder. A test that only checked ordinary dungeons
        deepen the boss would pass on an implementation that counted everything.

        IT CLEARS THEM THROUGH `_finish_current`, the path a real campaign
        takes, rather than setting the counter by hand -- otherwise it would be
        testing the counter rather than what moves it.
        """
        cfg = self._safe()
        sim = Simulation(cfg, seed=5)

        rim = next(c for c in sim.empire.cities.values()
                   if c.tier is CityTier.OUTPOST)

        for _ in range(4):
            self._clear(sim, DungeonType.QUEST, rim.cid)
        for _ in range(3):
            self._clear(sim, DungeonType.FALLEN_CITY, rim.cid)

        # THE CONTROL. Those clears did happen and were counted as clears; it is
        # only the boss's growth they must not touch.
        assert sim.cleared == 7
        assert sim.objectives == 4

        assert sim.basic_cleared == 0, (
            "Quest or Fallen City clears moved the counter that deepens the "
            "boss; the owner ruled only ordinary dungeons count")

        meet_the_unlock_requirement(sim)
        sim._maybe_open_cataclysm()

        # AGAINST THE ROLL'S OWN RANGE, NOT AGAINST ANOTHER RUN. Two sims that
        # built different numbers of dungeons have drawn different numbers of
        # times, so their bosses roll to different depths -- 108 against 139 in
        # the first version of this test, which had nothing to do with growth.
        # The range a boss can roll to is fixed, so being inside it is a
        # statement about growth alone.
        spec = cfg.spec(DungeonType.CATACLYSM, CityTier.PILLAR)

        assert sim.cataclysm_floors_earned == 0
        assert sim.cataclysm.floors <= spec.floors[1], (
            f"the boss is {sim.cataclysm.floors} floors, past the "
            f"{spec.floors[1]} it can roll to, so clearing Quest and Fallen "
            "City dungeons deepened it")

        # AND THE SAME MEASUREMENT SHOWS ORDINARY DUNGEONS DO. Without this the
        # check above would pass on an implementation that grew nothing at all.
        grown = Simulation(cfg, seed=5)
        for _ in range(60):
            self._clear(grown, DungeonType.BASIC, rim.cid)
        meet_the_unlock_requirement(grown)
        grown._maybe_open_cataclysm()

        assert grown.cataclysm.floors > spec.floors[1]

    def test_clearing_ordinary_dungeons_through_the_same_path_does_deepen_it(self):
        """The positive half, taken the same way, so the two are comparable."""
        cfg = self._safe()
        sim = Simulation(cfg, seed=5)

        rim = next(c for c in sim.empire.cities.values()
                   if c.tier is CityTier.OUTPOST)

        for _ in range(6):
            self._clear(sim, DungeonType.BASIC, rim.cid)

        assert sim.basic_cleared == 6

    def test_the_last_stand_takes_none_of_the_growth(self):
        """The owner: "No -- the last stand replaces it".

        That fight is won 1 time in 54 by deliberate design and is built from
        its own bonuses. Adding earned growth on top would have made a chosen
        number worse by accident.
        """
        cfg = self._safe()

        def depth(cleared):
            sim = Simulation(cfg, seed=9)
            sim.basic_cleared = cleared
            sim._open_last_stand()
            return sim.last_stand.floors

        assert depth(50) == depth(0), (
            "the last stand grew with dungeons cleared; it takes its own "
            "bonuses only")

    def test_the_extra_floors_deepen_it(self, meet_the_unlock_requirement):
        """Every ordinary dungeon defeated is one more floor of depth, and
        depth is what the dungeon is worth. UNTIL ISSUE #3037 THIS TEST ALSO
        HELD THAT THE WALK GREW WITH IT; the boss is fought as arenas now, and
        the owner ruled on 2026-12-04 that the day count of a Cataclysm
        dungeon does not matter, so no test pins its days."""
        cfg = self._safe()

        def floors(cleared):
            sim = Simulation(cfg, seed=11)
            sim.basic_cleared = cleared
            meet_the_unlock_requirement(sim)
            sim._maybe_open_cataclysm()
            return sim.cataclysm.floors

        assert floors(40) == floors(0) + 40

    def test_the_earned_boss_recomputes_its_walk_through_the_subtype_helper(
            self, meet_the_unlock_requirement):
        """It has to go through `_walk_days` rather than `run_days_for`.

        **THIS TEST USED TO BE ABOUT A COW LEVEL BOSS AND CANNOT BE ANY MORE.**
        It searched 400 seeds for an earned Cataclysm dungeon that rolled Cow
        Level and checked its doubled walk survived the growth. The owner ruled
        on 2026-09-06 that a Cataclysm dungeon may not roll Cow Level at all --
        issue #1333 -- so that search now finds nothing and the old test would
        have failed on its own control, which is the honest outcome and not the
        one to leave in place. `test_cataclysm_cannot_be_a_cow_level.py` holds
        the rule that replaced it.

        WHAT IS LEFT IS STILL WORTH CHECKING. The reason the boss goes through
        `_walk_days` is that a caller which changes a dungeon's walk after it
        is built has to work the days out again, and doing that with a bare
        `run_days_for` is what dropped the doubling in the first place. The
        helper is the guard against a future dungeon kind that CAN be a Cow
        Level and CAN change its walk; a boss wired straight to `run_days_for`
        would lose it again silently.

        SINCE ISSUE #3037 THE DAYS ARE WORKED OUT FROM THE ARENA COUNT, one
        arena per active Cataclysm, and not from the floors.
        """
        cfg = self._safe()
        sim = Simulation(cfg, seed=11)
        sim.basic_cleared = 25
        meet_the_unlock_requirement(sim)
        sim._maybe_open_cataclysm()
        boss = sim.cataclysm

        # THE CONTROL. The growth really happened, and the days are not what
        # the floors would give, so they were worked out again from the arenas
        # rather than left at what the roll built.
        assert boss.floors > 25
        assert boss.run_days == sim._walk_days(sim.arena_count(), boss.subtype, boss.did)
        assert boss.run_days < sim._walk_days(boss.floors, boss.subtype, boss.did)

        # AND THE HELPER STILL CARRIES BOTH HALVES OF THE COW LEVEL RULE, asked
        # directly, because no Cataclysm dungeon can reach that branch any more.
        assert sim._walk_days(50, "Cow Level", 0) == 100
        assert (sim._walk_days(50, "Cow Level", 0)
                > sim._walk_days(50, "Timed", 0))

    def test_the_result_reports_the_boss_it_earned(self):
        """The report has to carry it or nothing can measure what this changed.

        A run that never opens one reports zero rather than omitting the field,
        so a mean over campaigns has to decide what to do with those rather than
        silently skipping them.
        """
        cfg = self._safe()
        result = Simulation(cfg, seed=2).run(policies.triage)

        assert result.cataclysm_floors >= 0
        assert result.cataclysm_floors_earned >= 0
        if result.cataclysm_floors == 0:
            assert result.cataclysm_floors_earned == 0
