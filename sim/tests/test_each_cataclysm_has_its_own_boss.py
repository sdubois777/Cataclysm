"""Each Cataclysm opens its own boss, and its boss's death stops it -- the model's default since 2026-12-09.

THE RULING. The project owner ruled on 2026-12-06 (`docs/DECISIONS.md`, #3186 and #3189) that each Cataclysm's quest
objectives open only that Cataclysm's boss; that a Cataclysm stops when its boss dies -- it sends no more dungeons,
every standing dungeon it sent is removed, and its modifiers leave the pool -- and that the run is won when the last
active Cataclysm's boss dies. It replaces the half rule, which the model keeps as `boss_rule` "half" for the
comparison (`test_the_model_opens_the_boss_at_half_the_cataclysms.py` holds that one).

THE COORDINATING SESSION'S RULINGS OF 2026-12-09 for slice S2:
  * A boss dungeon is walked as one arena, one floor's walk.
  * Its depth is the 125 floors the game scores and pays its arena as (`arena_reference_floors`, the game's
    `FCataclysmDungeon::ArenaScoredAsFloors`), with no growth, so the model's pay at its clear matches the game's.

THE DEATH ROLL IS TURNED OFF, as the other boss files turn it off: `_finish_current` rolls before it counts anything.
"""

from __future__ import annotations

from dataclasses import replace

import pytest

from cataclysm_sim import combat, policies
from cataclysm_sim.config import TREE_NONE, CityTier, DungeonType, TuningConfig
from cataclysm_sim.engine import Simulation
from cataclysm_sim.modifiers import pool_for


def campaign(active: int, seed: int = 0, **overrides) -> Simulation:
    """A run facing `active` Cataclysms, with no surge on its own and no death roll."""
    cfg = replace(TuningConfig(), active_cataclysms=active, per_floor_risk=0.0,
                  boss_risk_multiplier=0.0, **overrides).with_tree(TREE_NONE)
    sim = Simulation(cfg, seed=seed)
    sim.next_surge_day = float("inf")
    return sim


def outpost(sim: Simulation):
    return next(c for c in sim.empire.cities.values() if c.tier is CityTier.OUTPOST and not c.fallen)


def standing(sim: Simulation, dtype: DungeonType, sender: str):
    """A dungeon of this kind on a standing Outpost, sent by `sender`, left on the board."""
    d = sim._make_dungeon(dtype, outpost(sim))
    d.source = sender
    return d


def clear(sim: Simulation, d) -> None:
    """Clear `d` through `_finish_current`, the path a campaign takes."""
    sim.current = d
    sim._finish_current()


def finish_by_quests(sim: Simulation, name: str) -> None:
    """Clear that Cataclysm's quest dungeons, one at a time, until its own count is met."""
    for _ in range(sim.cfg.quest_objectives_needed(name)):
        clear(sim, standing(sim, DungeonType.QUEST, name))


def bosses_on_the_board(sim: Simulation) -> list:
    return [d for d in sim.dungeons.values() if sim.is_per_cataclysm_boss(d)]


class TestEachFinishedCataclysmOpensItsOwnBoss:

    def test_the_clear_that_finishes_a_cataclysm_opens_its_boss_and_no_other(self):
        sim = campaign(3)
        first, second, third = sim.active_types
        finish_by_quests(sim, first)
        assert [d.source for d in bosses_on_the_board(sim)] == [first]
        assert set(sim.bosses) == {first}
        # CONTROL: the clear before it opened nothing.
        sim2 = campaign(3)
        for _ in range(sim2.cfg.quest_objectives_needed(first) - 1):
            clear(sim2, standing(sim2, DungeonType.QUEST, first))
        assert bosses_on_the_board(sim2) == []

    def test_two_finished_cataclysms_stand_two_bosses(self):
        sim = campaign(3)
        first, second, _ = sim.active_types
        finish_by_quests(sim, first)
        finish_by_quests(sim, second)
        assert sorted(d.source for d in bosses_on_the_board(sim)) == sorted([first, second])

    def test_it_opens_once(self):
        sim = campaign(2)
        first = sim.active_types[0]
        finish_by_quests(sim, first)
        clear(sim, standing(sim, DungeonType.QUEST, first))
        assert len(bosses_on_the_board(sim)) == 1

    def test_it_stands_on_no_city_and_is_sent_by_its_own_cataclysm(self):
        sim = campaign(3)
        last = sim.active_types[0]  # NOT the newest, which the half rule's boss is sent by
        finish_by_quests(sim, last)
        boss, = bosses_on_the_board(sim)
        assert boss.city_id is None
        assert boss.source == last != sim.active_types[-1]


class TestItsDepthAndWalk:

    def test_it_is_as_deep_as_the_floors_its_arena_is_paid_as(self):
        sim = campaign(3)
        finish_by_quests(sim, sim.active_types[0])
        boss, = bosses_on_the_board(sim)
        assert boss.floors == sim.cfg.arena_reference_floors == 125

    def test_its_walk_is_one_floor(self):
        sim = campaign(3)
        finish_by_quests(sim, sim.active_types[0])
        boss, = bosses_on_the_board(sim)
        assert boss.run_days == sim._walk_days(1, boss.subtype, boss.did)
        # CONTROL: its depth walked would be far longer.
        assert boss.run_days < sim._walk_days(boss.floors, boss.subtype, boss.did)

    def test_ordinary_clears_do_not_deepen_it(self):
        sim = campaign(3)
        first = sim.active_types[0]
        finish_by_quests(sim, first)
        boss, = bosses_on_the_board(sim)
        for _ in range(7):
            clear(sim, standing(sim, DungeonType.BASIC, first))
        assert boss.floors == 125
        # CONTROL: the half rule's boss grows by the same clears.
        half = campaign(1, boss_rule="half")
        finish_by_quests(half, half.active_types[0])
        before = half.cataclysm.floors
        for _ in range(7):
            clear(half, standing(half, DungeonType.BASIC, half.active_types[0]))
        assert half.cataclysm.floors == before + 7 * half.cfg.cataclysm_floors_per_dungeon_cleared


class TestWhatItsClearPays:
    """`boss_pay` "split": one boss dungeon's pay divided by the Cataclysms faced. The coordinating session's ruling
    of 2026-12-07 for slices S3 and S4, confirmed 2026-12-09."""

    @staticmethod
    def pays(active: int, **overrides) -> list[tuple[int, float]]:
        """Kill every boss in turn; each clear's (floors paid, flat empire points)."""
        sim = campaign(active, **overrides)
        out = []
        for name in list(sim.active_types):
            finish_by_quests(sim, name)
            boss, = bosses_on_the_board(sim)
            floors, points = sim.floors_cleared, sim.empire_points_flat
            clear(sim, boss)
            out.append((sim.floors_cleared - floors, sim.empire_points_flat - points))
        assert sim.won
        return out

    @pytest.mark.parametrize("active, floors", [(1, [125]), (2, [62, 63]), (3, [41, 41, 43]),
                                                (8, [15] * 7 + [20])])
    def test_the_floors_are_whole_shares_and_the_run_winning_boss_takes_the_remainder(self, active, floors):
        paid = self.pays(active)
        assert [f for f, _ in paid] == floors
        assert sum(f for f, _ in paid) == 125

    @pytest.mark.parametrize("active", [1, 2, 3, 8])
    def test_the_points_are_divided_exactly(self, active):
        paid = self.pays(active)
        assert [p for _, p in paid] == pytest.approx([25.0 / active] * active)
        assert sum(p for _, p in paid) == pytest.approx(25.0)

    def test_power_and_materials_follow_the_floors_paid(self):
        sim = campaign(2)
        finish_by_quests(sim, sim.active_types[0])
        boss, = bosses_on_the_board(sim)
        power, materials = sim.power, sim.materials
        clear(sim, boss)
        assert sim.materials - materials == pytest.approx(62 * sim.cfg.material_per_floor)
        assert sim.power - power == pytest.approx(62 * sim.tier_width * sim.cfg.power_gain_per_floor_frac)

    def test_the_depth_setting_pays_the_floors_and_the_whole_points(self):
        # CONTROL: the 2026-12-06 measurement's pay.
        paid = self.pays(2, boss_depth="one_floor", boss_pay="depth")
        assert paid == [(1, 25.0), (1, 25.0)]

    def test_an_ordinary_dungeon_still_pays_its_floors(self):
        sim = campaign(2)
        d = standing(sim, DungeonType.BASIC, sim.active_types[0])
        before = sim.floors_cleared
        clear(sim, d)
        assert sim.floors_cleared - before == d.floors

    def test_an_unknown_pay_is_refused(self):
        sim = campaign(1, boss_pay="double")
        finish_by_quests(sim, sim.active_types[0])
        with pytest.raises(ValueError):
            clear(sim, bosses_on_the_board(sim)[0])

    def test_the_one_floor_setting_is_one_floor(self):
        sim = campaign(2, boss_depth="one_floor")
        finish_by_quests(sim, sim.active_types[0])
        boss, = bosses_on_the_board(sim)
        assert boss.floors == 1

    def test_an_unknown_depth_or_rule_is_refused(self):
        sim = campaign(1, boss_depth="deep")
        with pytest.raises(ValueError):
            finish_by_quests(sim, sim.active_types[0])
        sim = campaign(1, boss_rule="quarter")
        with pytest.raises(ValueError):
            finish_by_quests(sim, sim.active_types[0])


class TestABossDeathStopsItsCataclysm:

    def test_its_cataclysm_stops_and_its_standing_dungeons_are_removed(self):
        sim = campaign(3)
        first, second, third = sim.active_types
        finish_by_quests(sim, first)
        boss, = bosses_on_the_board(sim)
        mine = standing(sim, DungeonType.BASIC, first)
        theirs = standing(sim, DungeonType.BASIC, second)
        clear(sim, boss)
        assert sim.active_types == [second, third]
        assert sim.stopped == [first]
        assert mine.did not in sim.dungeons
        assert sim.removed_by_stops == 1
        # CONTROL: another Cataclysm's dungeon stays.
        assert theirs.did in sim.dungeons
        assert not sim.won

    def test_its_modifiers_leave_the_pool(self):
        sim = campaign(3)
        first = sim.active_types[0]
        finish_by_quests(sim, first)
        boss, = bosses_on_the_board(sim)
        assert sim.modifier_pool == pool_for(sim.faced_types)
        clear(sim, boss)
        assert sim.modifier_pool == pool_for(sim.active_types)
        assert sim.modifier_pool != pool_for(sim.faced_types)

    def test_surges_after_a_stop_never_send_it(self):
        sim = campaign(3)
        first = sim.active_types[0]
        # CONTROL: before the stop, the surges do send it.
        sent_before = set()
        for _ in range(20):
            sim.trigger_surge()
            sent_before |= {d.source for d in sim.dungeons.values()}
        assert first in sent_before
        for d in list(sim.dungeons.values()):
            sim.dungeons.pop(d.did)
        finish_by_quests(sim, first)
        boss, = bosses_on_the_board(sim)
        clear(sim, boss)
        assert not any(d.source == first for d in sim.dungeons.values())
        for _ in range(40):
            sim.trigger_surge()
        assert sim.dungeons, "the surges landed nothing, so they show nothing about who sent them"
        assert all(d.source != first for d in sim.dungeons.values())

    def test_the_faced_cataclysms_do_not_change(self):
        sim = campaign(3)
        faced = sim.faced_types
        finish_by_quests(sim, faced[0])
        clear(sim, bosses_on_the_board(sim)[0])
        assert sim.faced_types == faced
        # THE QUEST COUNTS ARE THE FACED COUNT'S: a stop does not shrink them less.
        assert sim.cfg.active_cataclysm_count() == 3


class TestTheRunIsWonWhenTheLastBossDies:

    def test_only_the_last_boss_wins_it(self):
        sim = campaign(3)
        for name in list(sim.active_types):
            assert not sim.won
            finish_by_quests(sim, name)
            boss, = bosses_on_the_board(sim)
            clear(sim, boss)
        assert sim.won
        assert sim.stopped == list(sim.faced_types)
        assert sim.active_types == []

    def test_a_run_facing_one_cataclysm_is_won_by_its_one_boss(self):
        sim = campaign(1)
        finish_by_quests(sim, sim.active_types[0])
        boss, = bosses_on_the_board(sim)
        clear(sim, boss)
        assert sim.won

    def test_no_surge_comes_once_every_cataclysm_has_stopped(self):
        sim = campaign(1)
        finish_by_quests(sim, sim.active_types[0])
        clear(sim, bosses_on_the_board(sim)[0])
        sim.trigger_surge()
        assert sim.dungeons == {}

    def test_a_death_in_a_boss_arena_still_loses_the_run(self):
        sim = campaign(2)
        finish_by_quests(sim, sim.active_types[0])
        boss, = bosses_on_the_board(sim)
        sim.death_chance = lambda d: 1.0
        clear(sim, boss)
        assert sim.lost and not sim.won
        assert sim.stopped == []


class TestTheRung:

    def rungs(self, sim, monkeypatch) -> list[bool]:
        seen = []
        shipped = combat.arena_death_chance

        def spy(*args, **kwargs):
            seen.append(kwargs["last_is_final"])
            return shipped(*args, **kwargs)
        monkeypatch.setattr(combat, "arena_death_chance", spy)
        for boss in bosses_on_the_board(sim):
            sim.death_chance(boss)
        return seen

    def test_a_boss_is_the_cataclysm_boss_only_when_its_cataclysm_is_the_last_active(self, monkeypatch):
        sim = campaign(2)
        first, second = sim.active_types
        finish_by_quests(sim, first)
        assert self.rungs(sim, monkeypatch) == [False]
        clear(sim, bosses_on_the_board(sim)[0])
        finish_by_quests(sim, second)
        assert self.rungs(sim, monkeypatch) == [True]

    def test_one_arena_at_the_boss_rung_is_safer_than_at_the_cataclysm_boss_rung(self):
        args = dict(player_power=500.0, tier=3, contributions_by_arena=[4.0], final_risk=30.0,
                    earlier_risk=15.0, per_floor_risk=0.02, reference_floors=125, growth=1.02)
        assert (combat.arena_death_chance(**args, last_is_final=False)
                < combat.arena_death_chance(**args, last_is_final=True))


class TestItsContributions:

    def test_its_arena_holds_its_own_senders_and_a_share_of_the_unplaced(self):
        sim = campaign(2)
        first, second = sim.active_types
        finish_by_quests(sim, first)
        sim.contributions = [(first, ""), (first, ""), (second, ""), ("", "")]  # After the quests, which take some off.
        boss, = bosses_on_the_board(sim)
        assert sim.arena_contributions(boss) == [2.0 + 1.0 / 2]


class TestAQuestClearWeakensTheBoss:
    """The project owner's rule of 2026-12-23, `quest_clear_weakens_boss`."""

    def quest(self, sim, sender):
        d = sim._make_dungeon(DungeonType.QUEST, outpost(sim))
        d.source = sender
        clear(sim, d)

    def ordinary(self, sim, sender):
        d = sim._make_dungeon(DungeonType.BASIC, outpost(sim))
        d.source, d.subtype = sender, "Siege"
        clear(sim, d)

    def test_the_order_of_clearing_does_not_matter(self):
        sim = campaign(2)
        first, second = sim.active_types
        self.quest(sim, first)
        self.quest(sim, first)
        self.ordinary(sim, second)
        assert sim.contributions == [(second, "Siege")]
        self.ordinary(sim, first)
        self.ordinary(sim, first)
        assert sim.contributions == [(second, "Siege")]
        self.ordinary(sim, first)
        assert sim.contributions == [(second, "Siege"), (first, "Siege")]

    def test_it_takes_the_newest_of_its_own_and_never_below_none(self):
        sim = campaign(2)
        first, second = sim.active_types
        sim.contributions = [(first, "Siege"), (first, "Elite"), (second, "Horde"), ("", "Timed")]
        self.quest(sim, first)
        assert sim.contributions == [(first, "Siege"), (second, "Horde"), ("", "Timed")]
        self.quest(sim, first)
        self.quest(sim, first)
        assert sim.contributions == [(second, "Horde"), ("", "Timed")]

    def test_without_the_rule_it_takes_none(self):
        sim = campaign(2)
        sim.cfg.quest_clear_weakens_boss = False
        first = sim.active_types[0]
        sim.contributions = [(first, "Siege")]
        self.quest(sim, first)
        assert sim.contributions == [(first, "Siege")]


class TestThePolicies:

    def test_an_unfinished_cataclysms_quest_dungeon_still_counts_after_another_has_its_boss(self):
        """Under the half rule, two of four finished opens the boss and no quest dungeon counts afterwards
        (`test_policies_value_a_quest_dungeon_by_its_own_cataclysm.py`). Here every unfinished one still opens a
        boss of its own."""
        sim = campaign(4)
        for name in sim.active_types[:2]:
            finish_by_quests(sim, name)
        later = sim.active_types[2]
        d = standing(sim, DungeonType.QUEST, later)
        assert policies.quest_dungeons_to_finish(sim, d) == sim.cfg.quest_objectives_needed(later)
        # CONTROL: a finished Cataclysm's quest dungeon counts towards nothing.
        done = standing(sim, DungeonType.QUEST, sim.active_types[0])
        assert policies.quest_dungeons_to_finish(sim, done) is None

    def test_a_campaign_reports_its_bosses_and_its_finished_cataclysms(self):
        sim = campaign(2, seed=3)
        sim.next_surge_day = 0.0
        r = sim.run(policies.ALL["chase_quests"])
        assert r.bosses_killed == len(sim.stopped)
        assert r.cataclysms_finished >= r.bosses_killed
        if r.won and not r.last_stand:
            assert r.bosses_killed == 2
