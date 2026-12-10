"""Clearing the Cataclysm boss dungeon wins the run. Issue #1324 slice 6e.

Ruled by the coordinating session on 2026-11-02 under the project owner's
delegation: clearing the Cataclysm-type dungeon, through
`UCataclysmEmpireRun::ClearDungeon` as every dungeon is cleared, is the win (R5's
half that is this slice's); a win at tier T pays the first-kill 10 passive points
for the boss of the T-th Cataclysm in the character's draw (R4); the walk's owed
days are not run after a win (R6); the next run begins at once, the same
character, tier+1, facing its draw plus one, with a win line (R7). And the
coordinating session's comment of 2026-11-01: the tier rises "before the
character record is written".

WHY THIS IS CHECKED FROM PYTHON AS WELL. Continuous integration compiles no C++,
so `Cataclysm.WinningTheRun.` and `Cataclysm.BossClearedWins.` never run on a
pull request. This file checks the order of the steps and the save fixtures from
the text, which is what can be checked without the engine; the automation tests
check what the steps do.

EVERY CHECK READS CODE WITH ITS COMMENTS REMOVED, so a comment naming a call
cannot pass for the call.
"""

from __future__ import annotations

import pathlib
import re
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]

# Where beginning a run does its work since 2026-12-05, and the check that the public names only forward to it.
sys.path.insert(0, str(REPO_ROOT / "tools" / "tests"))
import the_doors_into_a_run  # noqa: E402
SOURCE = REPO_ROOT / "game" / "Source"
FIXTURES = REPO_ROOT / "game" / "Tests" / "SaveFixtures"
EMPIRE_RUN = SOURCE / "CataclysmEmpire" / "Empire" / "CataclysmEmpireRun.cpp"
GAME_INSTANCE = SOURCE / "Cataclysm" / "Player" / "CataclysmGameInstance.cpp"
DUNGEON_MODE = SOURCE / "Cataclysm" / "Dungeon" / "CataclysmDungeonGameMode.cpp"
TRIGGERS = SOURCE / "Cataclysm" / "Save" / "CataclysmSaveTriggers.cpp"
SAVE_RECORDS_CPP = SOURCE / "Cataclysm" / "Save" / "CataclysmSaveRecords.cpp"

def code(path: pathlib.Path) -> str:
    """A source file with its comments removed."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def body(path: pathlib.Path, signature: str) -> str:
    """The body of the function whose definition starts with `signature`, braces matched, comments removed."""
    text = code(path)
    start = text.find(signature)
    assert start != -1, f"{path.name} no longer defines {signature!r}"
    opening = text.index("{", start)
    depth = 0
    for index in range(opening, len(text)):
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0:
                return text[opening:index + 1]
    raise AssertionError(f"{signature!r} in {path.name} is not closed")


def position(text: str, needle: str, where: str) -> int:
    """Where `needle` occurs in `text`, which it must, once."""
    count = text.count(needle)
    assert count == 1, f"{where} holds {needle!r} {count} times, not once"
    return text.index(needle)


def test_a_won_run_raises_the_tier_before_it_writes_the_records() -> None:
    """Points, tier, next run, write: the order of the 2026-11-01 comment and R7."""
    won = body(GAME_INSTANCE, "UCataclysmEmpireRun* UCataclysmGameInstance::BeginTheRunAfterAWin(")
    where = "UCataclysmGameInstance::BeginTheRunAfterAWin"

    paid = position(won, "RecordCataclysmBossDefeat(", where)
    raised = position(won, "RaiseDifficultyTierForAWin()", where)
    the_doors_into_a_run.assert_the_doors_are_as_listed()
    begun = position(won, "BeginACharactersEmpireRunFacing(", where)
    written = position(won, "ECataclysmSaveTrigger::RunWon", where)

    assert paid < raised, "the tier is raised before the first-kill points are paid"
    assert raised < written, (
        "the records are written before the tier is raised, so the character record holds the tier the run was won "
        "at; the comment of 2026-11-01 on #1324 says the tier rises before the record is written")
    assert begun < written, "the records are written before the next run begins, so the run record is the won run's"
    assert raised < begun, "the next run is begun before the tier is raised, so it is begun at the won run's tier"


def test_the_win_pays_for_the_boss_of_the_cataclysm_the_won_run_faced() -> None:
    """The last of the won run's own list, and the next run keeps that list and adds one. Ruled 2026-12-05.

    THIS CHECK PINNED R4's DRAW until then: `OrderFor(the character's seed)[T-1]`, T the won run's tier. The draw reads
    today's built list, so a run begun while War was not built and won after it was paid for War, a boss it never
    fought. The won run's list holds T Cataclysms and its boss dungeon was sent by the last, so the last is the T-th as
    the run drew it, and R4's eighty points over eight wins still hold. `docs/DECISIONS.md`, 2026-12-05.
    """
    won = body(GAME_INSTANCE, "UCataclysmEmpireRun* UCataclysmGameInstance::BeginTheRunAfterAWin(")

    # SINCE 2026-12-09 EVERY BOSS THE WON RUN KILLED IS RECORDED and the win is against the last of them, the boss whose
    # death won it; a run saved before then lists none stopped and credits the last of its own list, as before.
    assert re.search(r"const TArray<ECataclysmType> Killed = Won->StoppedCataclysms\.IsEmpty\(\)\s*\?\s*"
                     r"\(Won->ActiveCataclysms\.IsEmpty\(\)\s*\?\s*TArray<ECataclysmType>\(\)\s*:\s*"
                     r"TArray<ECataclysmType>\(\{Won->ActiveCataclysms\.Last\(\)\}\)\)\s*:\s*Won->StoppedCataclysms;",
                     won), "the bosses credited are not the won run's killed ones, or an old run's last Cataclysm"
    assert re.search(r"const ECataclysmType Against = Killed\.IsEmpty\(\)\s*\?\s*ECataclysmType::None\s*:\s*"
                     r"Killed\.Last\(\);", won), "the win is not against the boss whose death won it"
    assert re.search(r"for \(const ECataclysmType Boss : Killed\)\s*\{\s*if \(Winner\.RecordCataclysmBossDefeat\("
                     r"UCataclysmRoster::NameFor\(Boss\)\)\)\s*\{\s*PassivePoints \+= "
                     r"UCataclysmPassivePoints::PerFirstBossKill;", won), "each boss killed does not pay its first kill"
    assert "OrderFor(" not in won, (
        "the win reads the character's draw again, which follows today's built list and not what the run faced")
    assert "int32 PassivePoints = 0;" in won, "a boss defeated before does not pay nothing"

    the_doors_into_a_run.assert_the_doors_are_as_listed()
    assert "const TArray<ECataclysmType> WonCataclysms = Won->ActiveCataclysms;" in won, (
        "the won run's Cataclysms are not kept for the next run")
    assert re.search(r"UCataclysmRoster::ActiveAfterAWin\(WonCataclysms, OrderSeed, TierNow\)", won), (
        "the next run's Cataclysms are not the won run's plus the first of the character's draw it did not face")
    assert re.search(r"BeginACharactersEmpireRunFacing\(Seed, OrderSeed, Mode, LethalityRung, TierNow,\s*"
                     r"NextCataclysms\)", won), (
        "the next run is not begun from the character's seed at the new tier, facing the Cataclysms kept for it")


def test_clearing_the_cataclysm_kind_wins_last_and_drops_the_owed_days() -> None:
    """The clear is the win, set after everything else the clear does, as `Simulation._finish_current` sets `won`."""
    cleared = body(EMPIRE_RUN, "bool UCataclysmEmpireRun::ClearDungeon(")
    where = "UCataclysmEmpireRun::ClearDungeon"

    # SINCE 2026-12-09 ONLY THE CLEAR THAT STOPS THE LAST CATACLYSM WINS: each Cataclysm has its own boss (the owner's
    # ruling of 2026-12-06), and `Simulation._finish_current` sets `won = not self.active_types`.
    win = re.search(
        r"if \(Kind == ECataclysmDungeonType::Cataclysm\)\s*\{\s*StopCataclysms\(StoppedByTheClear\);\s*"
        r"if \(LivingCataclysms\(\)\.IsEmpty\(\)\)\s*\{\s*bWon = true;\s*WonDay = Day\(\) \+ OwedDays;\s*"
        r"OwedDays = 0;[^}]*\}\s*\}", cleared)
    assert win, ("clearing a Cataclysm dungeon no longer stops its Cataclysms and then, when none is left, sets the win, "
                 "its day and drops the owed days, in that order")
    assert position(cleared, "OpenCataclysmDungeonIfEarned();", where) < win.start(), (
        "the win is set before the quest branch, not last")
    assert position(cleared, "Map->Retake(CityId);", where) < win.start(), "the win is set before the retake"


def test_the_game_mode_hands_a_win_on_after_leaving_the_walk() -> None:
    """Cleared first, left second -- which runs no owed day after a win -- and then the character's half."""
    cleared = body(DUNGEON_MODE, "bool ACataclysmDungeonGameMode::ClearEmpireDungeon(")
    where = "ACataclysmDungeonGameMode::ClearEmpireDungeon"

    clear = position(cleared, "Run->ClearDungeon(EmpireDungeonId)", where)
    leave = position(cleared, "LeaveEmpireDungeon();", where)
    hand = position(cleared, "BeginTheRunAfterAWin(", where)
    assert clear < leave < hand, "the win is not handed on after the clear and the leaving"
    assert re.search(r"if \(bCleared && Run->bWon\)", cleared), "the character's half does not wait for a win"


def test_the_win_trigger_writes_the_character_record_whatever_wrote_this_frame() -> None:
    """`RunWon` writes the character record, and the run record even after another write this frame."""
    character = body(TRIGGERS, "bool UCataclysmSaveTriggers::WritesTheCharacterRecord(")
    assert "case ECataclysmSaveTrigger::RunWon:" in character, "a won run does not write the character record"

    again = body(TRIGGERS, "bool UCataclysmSaveTriggers::WritesEvenIfTheRunWasWrittenThisFrame(")
    assert "ECataclysmSaveTrigger::RunWon" in again, (
        "a won run's write can be skipped by a write earlier in the frame, leaving the won run on disk")

    listed = body(TRIGGERS, "TArray<ECataclysmSaveTrigger> UCataclysmSaveTriggers::Every(")
    assert "ECataclysmSaveTrigger::RunWon" in listed, "the trigger is not in the list its tests walk"


def test_a_new_characters_write_records_its_run_whatever_wrote_this_frame() -> None:
    """`CharacterCreated` writes the run record even after another write this frame, for `RunWon`'s reason. #2733.

    `ACataclysmGameMode::MakeThePendingCharacter` gives the new character its chosen weapon before it begins the run;
    the weapon it wore goes into the bag, `InventoryChanged` writes a run record with no run, and `CharacterCreated`
    in the same frame was skipped by the once-a-frame rule, so a Continue found no empire. The Unreal tests
    `Cataclysm.FirstSurge.ANewCharactersRun...` and `...ARunSavedOnDayZero...` show it in play.
    """
    again = body(TRIGGERS, "bool UCataclysmSaveTriggers::WritesEvenIfTheRunWasWrittenThisFrame(")
    assert "ECataclysmSaveTrigger::CharacterCreated" in again, (
        "a new character's write can be skipped by the run record its weapon swap wrote earlier in the frame, before "
        "its run began, leaving a run record with no empire on disk. Issue #2733")

    begun = body(SOURCE / "Cataclysm" / "Player" / "CataclysmGameMode.cpp",
                 "ACataclysmGameMode::EPendingLoad ACataclysmGameMode::MakeThePendingCharacter(")
    chosen = begun.find("Character.ApplyCreationChoice();")
    run = begun.find("Instance.BeginACharactersEmpireRun(")
    written = begun.find("Writer.NoteTrigger(ECataclysmSaveTrigger::CharacterCreated);")
    assert -1 not in (chosen, run, written) and chosen < run < written, (
        "MakeThePendingCharacter no longer gives the weapon, then begins the run, then writes CharacterCreated, in that "
        "order. The order is the reason CharacterCreated must write whatever wrote this frame; read it again")


