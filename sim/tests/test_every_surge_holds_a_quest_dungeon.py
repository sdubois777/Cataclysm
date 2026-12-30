"""Every surge holds at least one Quest dungeon that still counts.

THE OWNER, 2026-12-27, VERBATIM: "Instead of making a guaranteed quest dungeon every
30 days, make it so at least one comes with every surge."
`TuningConfig.surge_always_holds_a_quest`, read by `Simulation.trigger_surge`; the
game's is `UCataclysmSurgeScheduler::RollWave`, and the last test here holds the two
to one shape.
"""
from __future__ import annotations

import pathlib
from dataclasses import replace

import pytest
from cataclysm_sim import policies
from cataclysm_sim.config import TREE_NONE, DungeonType, TuningConfig
from cataclysm_sim.engine import Simulation

SEEDS = range(60)
EMPIRE = pathlib.Path(__file__).resolve().parents[2] / "game" / "Source" / "CataclysmEmpire" / "Empire"


def simulation(faced: tuple[str, ...], seed: int, **over) -> Simulation:
    cfg = replace(TuningConfig(), tier=len(faced), **over).with_tree(TREE_NONE)
    sim = Simulation(cfg, seed=seed)
    sim.active_types = faced
    sim.dungeons.clear()
    sim.next_surge_day = float("inf")
    return sim


def finish(sim: Simulation, cataclysm: str) -> None:
    sim.objectives_by_type[cataclysm] = sim.cfg.quest_objectives_needed(cataclysm)


def senders(sim: Simulation) -> list[str]:
    """Who sent each Quest dungeon standing."""
    return [d.source for d in sim.dungeons.values() if d.dtype is DungeonType.QUEST]


@pytest.mark.parametrize("flags", [{}, {"from_empty_board": True}, {"from_city_fall": True}])
def test_every_surge_brings_one(flags) -> None:
    """The first surge and the second, for each way a surge comes. CONTROL: with the
    rule off some bring none, on the same seeds."""
    without = 0
    for seed in SEEDS:
        for on in (True, False):
            sim = simulation(("Death", "Void"), seed, surge_always_holds_a_quest=on)
            for surge in range(2):
                sim.dungeons.clear()
                sim.trigger_surge(**flags)
                if on:
                    assert senders(sim), (seed, surge)
                else:
                    without += not senders(sim)
    assert without > 0, "CONTROL: the rolls alone never missed, so this proves nothing"


def test_it_is_of_a_cataclysm_that_still_needs_it() -> None:
    """Death complete, the Void not: every surge holds one of the Void's. CONTROL: with
    both complete nobody needs one, and some surges hold none."""
    none_at_all = 0
    for seed in SEEDS:
        sim = simulation(("Death", "Void"), seed)
        finish(sim, "Death")
        sim.trigger_surge()
        assert "Void" in senders(sim), seed

        sim = simulation(("Death", "Void"), seed)
        finish(sim, "Death")
        finish(sim, "Void")
        sim.trigger_surge()
        none_at_all += not senders(sim)
    assert none_at_all > 0


def test_the_one_furthest_behind_is_asked_first() -> None:
    sim = simulation(("Death", "Void"), 0)
    assert sim.still_needing_quests() == ["Death", "Void"], "a tie keeps the run's order"
    sim.objectives_by_type["Death"] = 1
    assert sim.still_needing_quests() == ["Void", "Death"]
    finish(sim, "Void")
    assert sim.still_needing_quests() == ["Death"]


def test_the_surge_is_no_larger_and_brings_only_one_when_nothing_is_rolled() -> None:
    """With the chance at nought: one Quest dungeon, the last made, and as many dungeons
    as without the rule."""
    for seed in SEEDS:
        sim = simulation(("Death",), seed, quest_dungeon_chance=0.0)
        sim.trigger_surge()
        off = simulation(("Death",), seed, quest_dungeon_chance=0.0, surge_always_holds_a_quest=False)
        off.trigger_surge()
        assert len(sim.dungeons) == len(off.dungeons)
        made = list(sim.dungeons.values())
        assert [d.dtype for d in made[:-1]] == [DungeonType.BASIC] * (len(made) - 1)
        assert made[-1].dtype is DungeonType.QUEST


def test_a_second_war_surge_on_a_day_brings_one_past_the_two() -> None:
    """War's Quest Sieges are two a day, and the one every surge owes comes past them."""
    sim = simulation(("War",), 0, quest_dungeon_chance=1.0, surge_opening_count=4, surge_dungeon_count=4)
    sim.trigger_surge()
    assert len(senders(sim)) == 2
    sim.trigger_surge()
    assert len(senders(sim)) == 3


def test_a_campaign_runs_to_its_end_with_the_rule() -> None:
    for seed in range(3):
        assert Simulation(TuningConfig().with_tree(TREE_NONE), seed=seed).run(policies.triage).objectives >= 0


def test_the_game_makes_it_the_same_way() -> None:
    """The game's wave owes one until a dungeon counts, makes it the last, keeps the last
    one's sender when it needs it, and hands in who needs one."""
    wave = (EMPIRE / "CataclysmSurge.cpp").read_text(encoding="utf-8")
    wave = wave[wave.index("UCataclysmSurgeScheduler::RollWave("):]
    marks = ["bool bHoldsAQuest = StillNeedingQuests.IsEmpty();",
             "const bool bOwed = !bHoldsAQuest && Index == Targets.Num() - 1;",
             "Kind = ECataclysmDungeonType::Quest;",
             "if (!StillNeedingQuests.Contains(Sender))",
             "Sender = StillNeedingQuests[0];",
             "FCataclysmDungeon Dungeon = MakeDungeon(",
             "bHoldsAQuest = bHoldsAQuest ||"]
    places = [wave.index(mark) for mark in marks]
    assert places == sorted(places), "the game no longer decides it in this order"
    run = (EMPIRE / "CataclysmEmpireRun.cpp").read_text(encoding="utf-8")
    fired = run[run.index("void UCataclysmEmpireRun::FireSurge("):]
    assert "CataclysmsStillNeedingQuests());" in fired[:fired.index("Surges->RecordSurge(")]
