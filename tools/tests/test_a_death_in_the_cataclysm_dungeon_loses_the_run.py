"""A death in an arena of the Cataclysm boss dungeon loses the run. Issue #3034.

Slice S5 of `docs/Proposal_Cataclysm_Boss_Room.md`. The owner, 2026-12-04:
"Either you beat it and move to the next tier, or you lose and have to restart
that tier". The rulings R1 to R7 are the coordinating session's of 2026-12-04,
in `docs/DECISIONS.md`.

WHAT THE UNREAL TESTS CANNOT HOLD, AND THIS DOES. `Cataclysm.LosingTheRun.` and
the Travel and SaveLoad tests measure what a loss does. The four facts below are
about where a line of code sits, or what a function never calls, which no
measurement in a test world separates; they are read from the source here:

1. THE PLAYTEST SWITCH IS READ BEFORE THE LOST-RUN BRANCH, so setting it still
   keeps the player inside an arena with nothing lost (ruling R5).
2. THE LOST-RUN BRANCH COMES BEFORE THE RESOLVE, AND RETURNS, so a loss neither
   resolves anything nor charges a death's days (ruling R6).
3. THE NEXT RUN IS BEGUN AT THE LOST RUN'S TIER: `BeginTheRunAfterALoss` never
   raises the tier, never records a boss defeat, and raises no save trigger of
   its own (ruling R3).
4. THE MODEL AGREES: the simulation's death branch ends the run on a death in a
   Cataclysm dungeon too, so the two halves no longer differ there.

A LINE THAT IS A COMMENT DOES NOT COUNT, in either language.
"""

from __future__ import annotations

import inspect
import pathlib
import re
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]

# Where beginning a run does its work since 2026-12-05, and the check that the public names only forward to it.
sys.path.insert(0, str(REPO_ROOT / "tools" / "tests"))
import the_doors_into_a_run  # noqa: E402
SOURCE = REPO_ROOT / "game" / "Source"
GAME_MODE = SOURCE / "Cataclysm" / "Dungeon" / "CataclysmDungeonGameMode.cpp"
GAME_INSTANCE = SOURCE / "Cataclysm" / "Player" / "CataclysmGameInstance.cpp"

SWITCH_READ = "CVarDeathKeepsThePlayerInTheDungeon.GetValueOnAnyThread()"


def code_of(path: pathlib.Path, signature: str) -> str:
    """One C++ function's lines of code, with every comment line left out."""
    text = path.read_text(encoding="utf-8")
    start = text.find(signature)
    assert start != -1, f"{path.name} has no {signature!r}"
    end = text.find("\n}\n", start)
    assert end != -1, f"{signature!r} is not closed"
    return "\n".join(
        line for line in text[start:end].splitlines()
        if not line.strip().startswith("//")
    )


def position_of(code: str, call: str, where: str) -> int:
    """Where one call sits in a function's code. It must be there exactly once."""
    count = code.count(call)
    assert count == 1, (
        f"{where} holds {call!r} {count} times; this check expects one")
    return code.index(call)


def the_death_handler() -> str:
    """What a death runs: its own function, which ends in the one it shares with a lost supply wagon since 2026-12-23."""
    own = code_of(GAME_MODE, "bool ACataclysmDungeonGameMode::EndTheDungeonForADeath()")
    assert own.rstrip().endswith("return EndTheWalkAsLost(*Run, /*bADeath=*/true);"), (
        "a death no longer ends in EndTheWalkAsLost, which this check reads after it")
    return own + "\n" + code_of(GAME_MODE, "bool ACataclysmDungeonGameMode::EndTheWalkAsLost(")


def test_the_playtest_switch_is_read_before_the_lost_run_branch() -> None:
    code = the_death_handler()
    where = "ACataclysmDungeonGameMode::EndTheDungeonForADeath"

    switch = position_of(code, SWITCH_READ, where)
    lose = position_of(code, "LoseTheRunForADeath(", where)

    assert switch < lose, (
        "The lost-run branch is reached before the playtest switch is read, so "
        "setting the switch would no longer keep the player inside an arena. "
        "Ruling R5 of 2026-12-04 keeps it.")


def test_the_lost_run_branch_returns_before_anything_resolves() -> None:
    code = the_death_handler()
    where = "ACataclysmDungeonGameMode::EndTheDungeonForADeath"

    lose = position_of(code, "return LoseTheRunForADeath(", where)
    resolve = position_of(code, "->ResolveDungeonOnDeath(", where)
    charge = position_of(code, "->AdvanceDays(", where)

    assert lose < resolve < charge, (
        "A death in the Cataclysm dungeon reaches the resolve or the death's "
        "days before the run is lost. Ruling R6 of 2026-12-04: nothing resolves "
        "and no day is charged.")
    assert "ECataclysmDungeonType::Cataclysm" in code[:lose], (
        "The lost-run branch is no longer guarded by the dungeon's kind.")


def test_the_loss_drops_the_owed_days_before_it_leaves() -> None:
    code = code_of(
        GAME_MODE,
        "bool ACataclysmDungeonGameMode::LoseTheRunForADeath(")
    where = "ACataclysmDungeonGameMode::LoseTheRunForADeath"

    lose = position_of(code, ".LoseTheRun();", where)
    leave = position_of(code, "LeaveEmpireDungeon();", where)
    begin = position_of(code, "->BeginTheRunAfterALoss(", where)

    assert lose < leave < begin, (
        "The lost run's owed days would run on leaving, or the next run would "
        "be begun while the walk is still bound. The order is: mark it lost "
        "(which drops the owed days), leave, then begin the next run.")


def test_the_next_run_is_begun_at_the_lost_runs_tier() -> None:
    code = code_of(
        GAME_INSTANCE,
        "UCataclysmEmpireRun* UCataclysmGameInstance::BeginTheRunAfterALoss(")

    for forbidden in ("RaiseDifficultyTierForAWin", "RecordCataclysmBossDefeat",
                      "NoteTrigger("):
        assert forbidden not in code, (
            f"BeginTheRunAfterALoss calls {forbidden}. A loss replays the same "
            "tier, records no boss defeat, and raises no save trigger of its "
            "own (rulings R3 of 2026-12-04 and the design's Ending a Run).")

    tier = re.search(r"const int32 Tier = FMath::Clamp\(Lost->DifficultyTier,",
                     code)
    assert tier, "The next run's tier is no longer read from the lost run."
    # AND THE LOST RUN'S CATACLYSMS, by name, since 2026-12-05: the seed alone
    # redraws under today's built list. See docs/DECISIONS.md of that day.
    the_doors_into_a_run.assert_the_doors_are_as_listed()
    kept = re.search(
        r"const TArray<ECataclysmType> LostCataclysms = Lost->ActiveCataclysms;",
        code)
    begin = re.search(
        r"BeginACharactersEmpireRunFacing\(Seed, OrderSeed, Mode, LethalityRung, "
        r"Tier,\s*LostCataclysms,\s*bOpensWithTheTier\)", code)  # and what was open, since 2026-12-30
    assert kept and begin, (
        "The next run is no longer begun with the lost run's tier, the "
        "character's order seed and the lost run's Cataclysms, which is what "
        "makes it face the same Cataclysms by name.")


def test_the_model_also_ends_the_run_on_that_death() -> None:
    from cataclysm_sim.engine import Simulation

    source = inspect.getsource(Simulation._finish_current)
    code = "\n".join(line.split("#", 1)[0] for line in source.splitlines())
    branch = re.search(
        r"if d\.dtype is DungeonType\.CATACLYSM:\s*\n\s*self\.lost = True", code)
    assert branch, (
        "The model's death branch no longer ends the run on a death in the "
        "Cataclysm dungeon, which the game now does (issue #3034).")
