"""The quest counts shrink with the Cataclysms a run faces, in the model and in the game, as one table.

WHAT THE RULE IS. The project owner ruled on 2026-12-06, with the per-Cataclysm bosses (`docs/DECISIONS.md`, the
entries of #3186 and #3189), that each Cataclysm's quest count is its design count divided by the square root of the
number of Cataclysms the run faces, rounded up. "Faced" is the number the run began facing; the coordinating session
confirmed that reading on 2026-12-07.

THE TABLE BELOW IS WRITTEN OUT AND NOT RECOMPUTED, because a test that recomputes it with the code's own formula would
pass on the code's own mistake. It is the table the ruling's entry states for counts of 10, 8 and 5.

WHAT IT READS. `TuningConfig.quest_objectives_needed` in the model, and `UCataclysmRoster::QuestObjectivesNeededFor`
in the game, whose body is translated to Python and run, the way `test_quest_counts_and_dungeon_senders.py` ran
`CataclysmsRequiredFor` until that function was retired on 2026-12-09. That the game BEHAVES -- that a Cataclysm is finished at the shrunk count -- is the
Unreal test `Cataclysm.Roster.ARunFacingThreeFinishesACataclysmAtItsShrunkCount`.
"""
from __future__ import annotations

import math
import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
ROSTER_SOURCE = REPO_ROOT / "game" / "Source" / "CataclysmEmpire" / "Empire" / "CataclysmRoster.cpp"

#: The ruling's table: a design count, then what it asks for facing one to eight.
RULED = {
    10: (10, 8, 6, 5, 5, 5, 4, 4),
    8: (8, 6, 5, 4, 4, 4, 4, 3),
    5: (5, 4, 3, 3, 3, 3, 2, 2),
}

#: The game's enum order, `ECataclysmType` in `CataclysmRoster.h`, which the design counts are keyed by there.
ROSTER = ("Demonic", "Death", "War", "Pestilence", "Famine", "Celestial", "Chaos", "Void")


def config(faced: int):
    from cataclysm_sim.config import TuningConfig
    return TuningConfig(active_cataclysms=faced)


def cpp_needed_formula():
    """`QuestObjectivesNeededFor`'s body as a Python function of (design count, faced, roster size).

    The body is read with its comments removed, each statement translated, and anything the translation does not
    know refused rather than guessed at.
    """
    source = ROSTER_SOURCE.read_text(encoding="utf-8")
    found = re.search(
        r"int32 UCataclysmRoster::QuestObjectivesNeededFor\([^)]*\)\s*\{(.*?)\n\}", source, re.DOTALL)
    assert found, "CataclysmRoster.cpp no longer defines QuestObjectivesNeededFor."
    body = "\n".join(line.split("//", 1)[0] for line in found.group(1).splitlines())
    python = []
    for statement in (s.strip() for s in body.split(";")):
        if not statement:
            continue
        statement = re.sub(r"\bconst (int32|double) ", "", statement)
        statement = statement.replace("static_cast<double>", "float")
        statement = statement.replace("FMath::", "")
        statement = statement.replace("QuestObjectivesFor(Cataclysm)", "full")
        statement = re.sub(r"^return ", "answer = ", statement)
        if not re.fullmatch(r"[\w\s=()+\-*/,.]+", statement):
            pytest.fail(f"QuestObjectivesNeededFor holds a statement this test cannot read: {statement!r}")
        python.append(statement)
    assert python and python[-1].startswith("answer = "), (
        f"QuestObjectivesNeededFor does not end in a return this test can read: {python!r}")
    code = "\n".join(python)

    def run(full: int, faced: int, count: int = 8) -> int:
        names = {"full": full, "Faced": faced, "Count": count, "float": float,
                 "Sqrt": math.sqrt, "Clamp": lambda v, lo, hi: max(lo, min(hi, v)),
                 "CeilToInt32": math.ceil}
        exec(code, {"__builtins__": {}}, names)  # noqa: S102 - the game's own arithmetic, read from the repository
        return names["answer"]

    return run


@pytest.mark.parametrize("design", sorted(RULED))
def test_the_model_asks_for_the_ruled_count_at_every_faced_count(design):
    name = {10: "Demonic", 8: "Chaos", 5: "Death"}[design]
    got = tuple(config(faced).quest_objectives_needed(name) for faced in range(1, 9))
    assert config(1).quest_objectives_for(name) == design
    assert got == RULED[design], f"{name} ({design}) asks for {got}; the ruling says {RULED[design]}"


def test_control_facing_one_the_model_asks_for_every_design_count():
    cfg = config(1)
    for name in ROSTER:
        assert cfg.quest_objectives_needed(name) == cfg.quest_objectives_for(name), name


def test_tier_eight_asks_for_twenty_three_against_fifty_eight():
    cfg = config(8)
    assert sum(cfg.quest_objectives_needed(n) for n in ROSTER) == 23
    assert sum(cfg.quest_objectives_for(n) for n in ROSTER) == 58


def test_the_faced_count_is_the_configs_and_not_a_live_list():
    """`active_cataclysm_count` reads the tier or the override, so the count cannot move during a run."""
    from cataclysm_sim.engine import Simulation
    sim = Simulation(config(3), seed=1)
    before = {t: sim.cfg.quest_objectives_needed(t) for t in sim.active_types}
    sim.active_types = sim.active_types[:1]
    after = {t: sim.cfg.quest_objectives_needed(t) for t in before}
    assert before == after


@pytest.mark.parametrize("design", sorted(RULED))
def test_the_game_asks_for_the_ruled_count_at_every_faced_count(design):
    needed = cpp_needed_formula()
    got = tuple(needed(design, faced) for faced in range(1, 9))
    assert got == RULED[design], f"the game's {design} asks for {got}; the ruling says {RULED[design]}"


def test_the_game_clamps_the_faced_count_to_one_and_the_roster():
    needed = cpp_needed_formula()
    assert needed(10, 0) == 10
    assert needed(10, 9) == 4


def test_the_game_and_the_model_agree_for_every_cataclysm_at_every_faced_count():
    needed = cpp_needed_formula()
    for faced in range(1, 9):
        cfg = config(faced)
        for name in ROSTER:
            assert needed(cfg.quest_objectives_for(name), faced) == cfg.quest_objectives_needed(name), (name, faced)
