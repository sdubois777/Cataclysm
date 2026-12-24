"""The Cataclysm dungeon is fought as boss arenas -- issue #3037, slice S1.

THE FIGHT. One arena per active Cataclysm, fought in `active_types` order: the
oldest Cataclysm's first, the newest's last. The last holds a Cataclysm Boss at
`final_arena_risk`, every other a Boss at `earlier_arena_risk`. Each ordinary
dungeon defeated is a contribution that makes the arena of the Cataclysm that
sent it 2% more dangerous; one with no sender, or a sender with no arena, is
spread evenly over every arena. The Last Stand takes its count once, when it
opens -- the old floor terms at the same counts, limited by tier -- spread
evenly. How many days the arenas take is not ruled: the owner, 2026-12-04, said
the day count of a Cataclysm dungeon does not matter, so no test here pins it.

WHAT IS KEPT. `floors` still grows with every ordinary dungeon defeated,
because depth is what the dungeon is worth; the fight does not read it, and
since slice S3 the game walks one floor per arena and not these floors. The proposal is `docs/Proposal_Cataclysm_Boss_Room.md`.

SINCE 2026-12-09 THIS IS THE HALF RULE'S BOSS, `boss_rule` "half", kept beside
the default for the comparison. Under the default each Cataclysm's boss is one
arena of its own: `test_each_cataclysm_has_its_own_boss.py`.
"""

from __future__ import annotations

from dataclasses import replace

import pytest

from cataclysm_sim import combat
from cataclysm_sim.config import TREE_NONE, CityTier, DungeonType, TuningConfig
from cataclysm_sim.engine import Simulation


def campaign(active: int = 3, tier: int = 1, safe: bool = True,
             seed: int = 0) -> Simulation:
    """A run facing `active` Cataclysms. SAFE turns the death roll off, for
    the reason `test_engine.py` gives: `_finish_current` rolls before it counts
    anything, so a test counting clears would otherwise choose seeds that
    happen to survive."""
    cfg = replace(TuningConfig(), tier=tier, active_cataclysms=active, boss_rule="half")
    if safe:
        cfg = replace(cfg, per_floor_risk=0.0, boss_risk_multiplier=0.0)
    return Simulation(cfg.with_tree(TREE_NONE), seed=seed)


def outpost(sim: Simulation):
    return next(c for c in sim.empire.cities.values()
                if c.tier is CityTier.OUTPOST)


def pillar(sim: Simulation):
    return sim.empire.cities[sim.empire.pillar_id]


def clear(sim: Simulation, sender: str) -> None:
    """Defeat one ordinary dungeon sent by `sender`, through `_finish_current`,
    the path a campaign takes."""
    d = sim._make_dungeon(DungeonType.BASIC, outpost(sim))
    d.source = sender
    sim.current = d
    sim._finish_current()


class TestTheArenas:
    @pytest.mark.parametrize("active", [1, 2, 3])
    def test_one_arena_per_active_cataclysm(self, active):
        sim = campaign(active=active)
        assert len(sim.active_types) == active
        assert sim.arena_count() == active

    def test_the_final_arena_is_the_newest_cataclysms(self):
        sim = campaign()
        boss = sim._make_dungeon(DungeonType.CATACLYSM, pillar(sim))
        clear(sim, sim.active_types[-1])
        assert sim.arena_contributions(boss) == [0.0, 0.0, 1.0]

    def test_an_ordinary_dungeon_defeated_joins_its_senders_arena(self):
        sim = campaign()
        boss = sim._make_dungeon(DungeonType.CATACLYSM, pillar(sim))
        first, second, _ = sim.active_types
        clear(sim, first)
        clear(sim, first)
        clear(sim, second)
        assert sim.arena_contributions(boss) == [2.0, 1.0, 0.0]
        assert sim.contributions == [(first, sim.contributions[0][1]),
                                     (first, sim.contributions[1][1]),
                                     (second, sim.contributions[2][1])]

    def test_one_with_no_sender_or_no_arena_is_spread_evenly(self):
        """The session's judgement, approved by the coordinating session on
        2026-12-04: a defeat that cannot be placed still counts, everywhere."""
        sim = campaign()
        boss = sim._make_dungeon(DungeonType.CATACLYSM, pillar(sim))
        clear(sim, "")
        clear(sim, "Not A Cataclysm")
        clear(sim, sim.active_types[0])
        assert sim.arena_contributions(boss) == pytest.approx(
            [1.0 + 2 / 3, 2 / 3, 2 / 3])
        # CONTROL: nothing is lost in the spreading.
        assert sum(sim.arena_contributions(boss)) == pytest.approx(3.0)

    def test_only_an_ordinary_dungeon_contributes(self):
        sim = campaign()
        d = sim._make_dungeon(DungeonType.QUEST, outpost(sim))
        d.source = sim.active_types[0]
        sim.current = d
        sim._finish_current()
        assert sim.contributions == []
        # CONTROL: an ordinary one on the same run does. Of another Cataclysm, because a Quest dungeon cleared first takes
        # the next ordinary one of its own, the owner, 2026-12-23.
        clear(sim, sim.active_types[1])
        assert len(sim.contributions) == 1 == sim.basic_cleared
        clear(sim, sim.active_types[0])
        assert len(sim.contributions) == 1 and sim.basic_cleared == 2, "the first Cataclysm's next one is taken"


class TestTheLastStand:
    def stand(self, tier: int, standing: int) -> Simulation:
        sim = campaign(tier=tier)
        for _ in range(standing):
            sim._make_dungeon(DungeonType.BASIC, outpost(sim))
        sim._open_last_stand()
        return sim

    def test_it_takes_the_old_floor_terms_as_contributions_spread_evenly(self):
        sim = self.stand(tier=6, standing=2)
        stand = sim.last_stand
        assert stand.contributions == 25 + 5 * 2
        assert sim.arena_contributions(stand) == pytest.approx([35 / 3] * 3)

    def test_they_are_limited_by_tier(self):
        sim = self.stand(tier=6, standing=12)
        assert sim.last_stand.contributions == 44
        # CONTROL: tier 1 has no limit.
        assert self.stand(tier=1, standing=12).last_stand.contributions == 85

    def test_they_are_set_once_when_it_opens(self):
        """The 2026-12-02 measurement script set them again on every call while
        the Pillar was exposed; that was a defect in the script and not a rule,
        and the change says so."""
        sim = self.stand(tier=6, standing=2)
        for _ in range(10):
            sim._make_dungeon(DungeonType.BASIC, outpost(sim))
        sim._open_last_stand()
        assert sim.last_stand.contributions == 35

    def test_its_contributions_do_not_read_the_runs_record(self):
        sim = self.stand(tier=6, standing=2)
        clear(sim, sim.active_types[0])
        assert sim.arena_contributions(sim.last_stand) == pytest.approx(
            [35 / 3] * 3)


class TestTheFight:
    def test_it_reads_contributions_and_not_floors(self):
        sim = campaign(safe=False)
        boss = sim._make_dungeon(DungeonType.CATACLYSM, pillar(sim))
        before = sim.death_chance(boss)
        assert 0.0 < before < 0.95

        boss.floors *= 8
        assert sim.death_chance(boss) == before

        sim.contributions += [("", "")] * 30
        assert sim.death_chance(boss) > before

    def test_control_an_ordinary_dungeon_still_reads_its_floors(self):
        sim = campaign(safe=False)
        d = sim._make_dungeon(DungeonType.BASIC, outpost(sim))
        before = sim.death_chance(d)
        d.floors *= 8
        assert sim.death_chance(d) > before

    def test_one_arena_is_the_final_arena_alone(self):
        args = dict(player_power=600.0, tier=1, per_floor_risk=0.01,
                    reference_floors=125, growth=1.02)
        one = combat.arena_death_chance(contributions_by_arena=[4.0],
                                        final_risk=30.0, earlier_risk=99.0, **args)
        alone = combat.arena_risk(rarity="Cataclysm Boss", contributions=4.0,
                                  risk=30.0, **args)
        assert one == pytest.approx(alone)
        assert one > 0.0

    def test_arenas_are_fought_in_order_and_each_can_kill(self):
        args = dict(player_power=2600.0, tier=4, per_floor_risk=0.01,
                    reference_floors=125, growth=1.02)
        earlier = combat.arena_risk(rarity="Boss", contributions=2.0, risk=15.0,
                                    **args)
        final = combat.arena_risk(rarity="Cataclysm Boss", contributions=3.0,
                                  risk=30.0, **args)
        both = combat.arena_death_chance(contributions_by_arena=[2.0, 3.0],
                                         final_risk=30.0, earlier_risk=15.0,
                                         **args)
        assert 0.0 < earlier < final
        assert both == pytest.approx(1.0 - (1.0 - earlier) * (1.0 - final))

    def test_tier_one_has_no_earlier_arena_risk(self):
        cfg = TuningConfig()
        assert cfg.earlier_arena_risk(1) == 0.0
        assert cfg.earlier_arena_risk(2) == 25.0
        assert [cfg.earlier_arena_risk(t) for t in range(3, 9)] == [15.0] * 6
