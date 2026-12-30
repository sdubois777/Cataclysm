"""Which tier is open: one helper, one saved value, and who sets it.

WHY THIS EXISTS. The owner, 2026-12-30: "On a fresh start such as ssf, the game is pretty difficult. ... However, if I
play on a character with my gold and full empire tree... it's way too easy." So what a player owns from earlier runs
opens with the tier of the run: the empire upgrade tree's circles, the gold of earlier runs and the levels of the city
upgrades. All of them ask ONE helper, `UCataclysmEmpireRun::OpenTier`: the run's tier, at most 4, when the run opens with
its tier (`bOpensWithTheTier`), and 4 when it does not.

The value is false in every run saved before the rule, so the character being played keeps everything until it finishes
its present tier; true in every run the game begins; and the run after a loss keeps the lost run's value, because it
replays a tier the character has not finished.

Continuous integration compiles no C++, so the automation tests in `CataclysmOpenTierTests.cpp` never run on a pull
request; these checks read the source, where a slip would compile and change the game.
"""

from __future__ import annotations

import json
import pathlib
import re
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools" / "tests"))
import the_doors_into_a_run as doors  # noqa: E402

SOURCE = REPO_ROOT / "game" / "Source"
RUN_H = SOURCE / "CataclysmEmpire" / "Empire" / "CataclysmEmpireRun.h"
RUN_CPP = SOURCE / "CataclysmEmpire" / "Empire" / "CataclysmEmpireRun.cpp"
INSTANCE_H = SOURCE / "Cataclysm" / "Player" / "CataclysmGameInstance.h"
INSTANCE_CPP = SOURCE / "Cataclysm" / "Player" / "CataclysmGameInstance.cpp"
RECORDS_H = SOURCE / "Cataclysm" / "Save" / "CataclysmSaveRecords.h"
GATHER_CPP = SOURCE / "Cataclysm" / "Save" / "CataclysmSaveGather.cpp"
APPLY_CPP = SOURCE / "Cataclysm" / "Save" / "CataclysmSaveApply.cpp"
TESTS_CPP = SOURCE / "Cataclysm" / "Tests" / "CataclysmOpenTierTests.cpp"
RUN_FIXTURE = REPO_ROOT / "game" / "Tests" / "SaveFixtures" / "Run_v23.json"


def body(path: pathlib.Path, signature: str) -> str:
    return doors.flat(doors.braced_body(doors.code(path), signature, path.name))


def run_record() -> str:
    """The run record's class, comments removed: from its declaration to the end of the header."""
    text = doors.code(RECORDS_H)
    start = text.index("class CATACLYSM_API UCataclysmRunSave")
    return doors.flat(text[start:])


# --------------------------------------------------------------------------
# 1. The helper
# --------------------------------------------------------------------------

def test_the_open_tier_is_the_runs_tier_at_most_four_and_four_for_a_run_that_does_not_open_with_it() -> None:
    header = doors.flat(doors.code(RUN_H))
    assert "static constexpr int32 EverythingOpenTier = 4;" in header
    assert "static constexpr int32 OpenTierWithoutARun = 1;" in header
    assert "bool bOpensWithTheTier = false;" in header, (
        "a run built bare must not open with its tier: every run before the rule had everything open")

    rule = body(RUN_CPP, "int32 UCataclysmEmpireRun::OpenTierFor(")
    assert rule == ("{ return bInOpensWithTheTier ? FMath::Clamp(InDifficultyTier, 1, EverythingOpenTier) : "
                    "EverythingOpenTier; }"), f"the rule is no longer the one the owner agreed to: {rule}"
    # A PRACTICE FIGHT'S RUN ANSWERS WHAT ITS CAMPAIGN'S RUN ANSWERED (ruled 2026-12-30); every other run, the rule.
    assert body(RUN_CPP, "int32 UCataclysmEmpireRun::OpenTier(") == (
        "{ return OpenTierOfTheCampaign > 0 ? FMath::Min(OpenTierOfTheCampaign, EverythingOpenTier) : "
        "OpenTierFor(DifficultyTier, bOpensWithTheTier); }")
    assert "int32 OpenTierOfTheCampaign = 0;" in header, "a run built bare must answer for itself"
    assert body(RUN_CPP, "int32 UCataclysmEmpireRun::OpenTierOf(") == (
        "{ return Run != nullptr ? Run->OpenTier() : OpenTierWithoutARun; }")


def test_the_worlds_answer_is_the_runs_and_asking_begins_no_run() -> None:
    answer = body(INSTANCE_CPP, "int32 UCataclysmGameInstance::OpenTierFor(")
    assert answer == "{ return UCataclysmEmpireRun::OpenTierOf(EmpireRunFor(WorldContext, false)); }", (
        f"the game instance's helper must ask the run's, and must not begin a run to answer: {answer}")


def test_nothing_else_works_out_which_tier_is_open() -> None:
    """ONE helper. Whoever needs the open tier asks it; nobody else reads the saved value to decide for themselves."""
    allowed = {
        RUN_H: None, RUN_CPP: None,  # the value and the rule
        INSTANCE_H: None, INSTANCE_CPP: None,  # who sets it for a new run
        RECORDS_H: None, GATHER_CPP: None, APPLY_CPP: None,  # saved and put back
    }
    readers = []
    for path in sorted([*SOURCE.rglob("*.cpp"), *SOURCE.rglob("*.h")]):
        if "/Tests/" in path.as_posix() or path in allowed:
            continue
        if "bOpensWithTheTier" in doors.code(path):
            readers.append(path.relative_to(REPO_ROOT).as_posix())
    assert not readers, (
        f"{readers} read bOpensWithTheTier themselves. Ask UCataclysmEmpireRun::OpenTier or "
        "UCataclysmGameInstance::OpenTierFor, so the tree, the gold and the city upgrades open together")


# --------------------------------------------------------------------------
# 2. Who sets it
# --------------------------------------------------------------------------

def test_beginning_a_run_in_the_empire_layer_does_not_touch_the_value() -> None:
    begin = doors.empire_run_begin()
    assert "bOpensWithTheTier" not in begin, (
        "`Begin` is also how a saved run is rebuilt and how most tests build a run; it must leave the value alone")


def test_every_run_the_game_begins_opens_with_its_tier_before_the_tree_is_read() -> None:
    begin = doors.flat(doors.game_instance_begin())
    sets = "EmpireRun->bOpensWithTheTier = bOpensWithTheTier;"
    tier = "EmpireRun->DifficultyTier = Tier;"
    tree = "EmpireRun->SetTreeBonuses("
    for needed in (sets, tier, tree):
        assert begin.count(needed) == 1, f"BeginACharactersEmpireRunFacing holds {needed!r} {begin.count(needed)} times"
    assert begin.index(sets) < begin.index(tree) and begin.index(tier) < begin.index(tree), (
        "the run must know its tier and whether it opens with it BEFORE the tree's bonuses are read, or its cities are "
        "built at the maxima of the whole tree")

    declaration = doors.flat(doors.code(INSTANCE_H))
    assert re.search(r"BeginACharactersEmpireRunFacing\([^;]*bool bOpensWithTheTier = true, "
                     r"int32 OpenTierOfTheCampaign = 0\);", declaration), (
        "a new run opens with its tier, and answers for itself, unless its caller says otherwise")

    win = body(INSTANCE_CPP, doors.WIN)
    call = win[win.index("BeginACharactersEmpireRunFacing("):]
    call = call[:call.index(";")]
    assert "bOpensWithTheTier" not in call and call.count(",") == 5, (
        f"the run after a win enters the next tier and must open with it (the default): {call}")


def test_the_run_after_a_loss_keeps_what_the_lost_run_had() -> None:
    loss = body(INSTANCE_CPP, doors.LOSS)
    read = "const bool bOpensWithTheTier = Lost->bOpensWithTheTier;"
    assert read in loss, "the lost run's value is not read before the next run replaces it"
    call = "BeginACharactersEmpireRunFacing(Seed, OrderSeed, Mode, LethalityRung, Tier, LostCataclysms, bOpensWithTheTier);"
    assert call in loss, "the replay of a tier must be handed the lost run's value"
    assert loss.index(read) < loss.index(call)


# --------------------------------------------------------------------------
# 3. Saved, with a default, and no new version
# --------------------------------------------------------------------------

def test_the_run_record_holds_the_value_false_by_default_at_version_23() -> None:
    record = run_record()
    assert "static constexpr int32 SchemaVersionNow = 23;" in record, "the run record's version must stay 23"
    assert ('UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save") bool bOpensWithTheTier = false;'
            in record), "a file written before the value existed must read false, which keeps everything open"


def test_a_save_writes_the_value_and_a_load_puts_it_back_after_begin() -> None:
    gather = body(GATHER_CPP, "bool FCataclysmSaveGather::IdentityFrom(")
    assert "Record.bOpensWithTheTier = Run.bOpensWithTheTier;" in gather

    apply = body(APPLY_CPP, "bool FCataclysmSaveApply::RunInto(")
    begin = "Run.Begin(0, Record.SurgeMode, Record.SurgeLethalityRung, Record.DifficultyTier);"
    put_back = "Run.bOpensWithTheTier = Record.bOpensWithTheTier;"
    assert begin in apply and put_back in apply
    assert apply.index(begin) < apply.index(put_back)


def test_the_example_run_file_holds_the_value() -> None:
    fixture = json.loads(RUN_FIXTURE.read_text(encoding="utf-8"))
    assert fixture.get("bOpensWithTheTier") is True, (
        "Run_v23.json must hold every field its record writes "
        "(Cataclysm.SaveRecords.EveryFixtureHoldsEveryFieldItsRecordWrites), and true is what a run begun now writes")
    assert fixture["SchemaVersion"] == 23
    # The line the automation test takes out to make a file of before the rule.
    text = RUN_FIXTURE.read_text(encoding="utf-8")
    assert text.count('\t"bOpensWithTheTier": true,\n') == 1


def test_the_automation_tests_named_for_the_rule_exist() -> None:
    tests = TESTS_CPP.read_text(encoding="utf-8")
    for name in (
        "Cataclysm.OpenTier.ItIsTheRunsTierAndAtMostFour",
        "Cataclysm.OpenTier.ARunThatDoesNotOpenWithItsTierHasEverythingOpen",
        "Cataclysm.OpenTier.ARunTheGameBeginsOpensWithItsTier",
        "Cataclysm.OpenTier.ARunSavedBeforeTheRuleLoadsWithEverythingOpen",
        "Cataclysm.OpenTier.WhetherTheRunOpensWithItsTierIsSaved",
        "Cataclysm.OpenTier.AWinOpensWithTheNextTierAndALossKeepsWhatWasOpen",
    ):
        assert tests.count(f'"{name}"') == 1, f"{name} is not declared once in {TESTS_CPP.name}"
